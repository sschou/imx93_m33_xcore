/**
 * @file xcore.c
 * @brief XCORE message layer on top of the RPMsg driver. Handles the callback registry, receive queues and worker threads.
 */

#include "xcore_priv.h"

LOG_MODULE_REGISTER(xcore, LOG_LEVEL_WRN);

K_THREAD_STACK_DEFINE(xcore_heartbeat_thread_stack,
                      XCORE_HEARTBEAT_TASK_STACK_SIZE);

K_THREAD_STACK_DEFINE(xcore_service_thread_stack,
                      XCORE_SERVICE_TASK_STACK_SIZE);

K_MUTEX_DEFINE(xcore_send_mutex);

/* Queue entries contain a complete header and maximum-size payload. */
K_MSGQ_DEFINE(xcore_heartbeat_queue,
              sizeof(struct xcore_message),
              XCORE_HEARTBEAT_QUEUE_DEPTH,
              8);

K_MSGQ_DEFINE(xcore_service_queue,
              sizeof(struct xcore_message),
              XCORE_SERVICE_QUEUE_DEPTH,
              8);

static struct k_thread xcore_heartbeat_thread;
static struct k_thread xcore_service_thread;
static bool xcore_initialized = false;
static bool xcore_started = false;

/* One callback per supported message type. */
struct xcore_callback_entry {
    uint32_t type;
    xcore_callback_t callback;
};

#define XCORE_CALLBACK_COUNT 4U

static struct xcore_callback_entry
    xcore_callbacks[XCORE_CALLBACK_COUNT] = {
        { XCORE_MSG_TYPE_HEARTBEAT, NULL },
        { XCORE_MSG_TYPE_SERVICE_READY, NULL},
        { XCORE_MSG_TYPE_TELEMETRY, NULL },
        { XCORE_MSG_TYPE_REPORT_CRASH, NULL },
    };

static bool xcore_type_valid(uint32_t type)
{
    return type == XCORE_MSG_TYPE_HEARTBEAT ||
           type == XCORE_MSG_TYPE_SERVICE_READY ||
           type == XCORE_MSG_TYPE_TELEMETRY ||
           type == XCORE_MSG_TYPE_REPORT_CRASH;
}

static int xcore_callback_index(uint32_t type)
{
    for (size_t i = 0; i < XCORE_CALLBACK_COUNT; i++) {
        if (xcore_callbacks[i].type == type) {
            return (int)i;
        }
    }

    return -1;
}

/*
 * Application dispatch:
 * - Invoke a registered callback when available.
 * - Otherwise, log an error and return XCORE_ERR_INVALID.
 *
 * The callback runs in the worker thread.
 */
static int xcore_msg_handler(const struct xcore_message *msg)
{
    xcore_callback_t callback = NULL;
    int index;

    if ((msg == NULL) ||
        (!xcore_type_valid(msg->header.type)) ||
        (msg->header.length > XCORE_MAX_PAYLOAD_SIZE)) {
        return XCORE_ERR_INVALID;
    }

    index = xcore_callback_index(msg->header.type);

    if (index >= 0) {
        callback = xcore_callbacks[index].callback;
    }

    if (callback != NULL) {
        callback(msg);
        return XCORE_OK;
    }

    LOG_ERR("%s: There is no suitable callback for message type %d", __func__, msg->header.type);
    return XCORE_ERR_INVALID;
}

/*
 * Enqueue a message, dropping the oldest entry if the queue is full.
 * This helper assumes a single producer for the queue.
 */
static int enqueue_new_mesg(struct k_msgq *queue, const struct xcore_message *msg)
{
    int ret = k_msgq_put(queue, msg, K_NO_WAIT);

    if (ret == 0) {
        return 0;
    }

    struct xcore_message discarded;

    if (k_msgq_get(queue, &discarded, K_NO_WAIT) == 0) {
        LOG_WRN("Recv queue full; dropped oldest message");
    }

    ret = k_msgq_put(queue, msg, K_NO_WAIT);

    if (ret != 0) {
        LOG_ERR("Recv queue enqueue failed");
        return -1;
    }

    return 0;
}

/* Runs in the rpmsg receive context, only stage the message for the worker. */
static int xcore_rx_heartbeat(const void *data, size_t len)
{
    if (len > sizeof(struct xcore_message)) {
        LOG_ERR("%s: invalid rpmsg packet length %d > %d", __func__, len, sizeof(struct xcore_message));
        return XCORE_ERR_INVALID;
    }

    /* early check */
    if (((const struct xcore_message*)data)->header.type == XCORE_MSG_TYPE_HEARTBEAT) {
        /* enqueue new message and let worker/consumer to deal with it in thread */
        enqueue_new_mesg(&xcore_heartbeat_queue, (const struct xcore_message*) data);
    }

    return XCORE_OK;
}

static int xcore_rx_service(const void *data, size_t len)
{
    if (len > sizeof(struct xcore_message)) {
        LOG_ERR("%s: invalid rpmsg packet length %d > %d", __func__, len, sizeof(struct xcore_message));
        return XCORE_ERR_INVALID;
    }

    /* early check */
    if (((const struct xcore_message*)data)->header.type != XCORE_MSG_TYPE_HEARTBEAT) {
        /* enqueue new message and let worker/consumer to deal with it in thread */
        enqueue_new_mesg(&xcore_service_queue, (const struct xcore_message*) data);
    }

    return XCORE_OK;
}

/*
 * Dedicated worker: process staged messages outside the RPMsg
 * receive callback context.
 */
static void xcore_worker(void *arg1, void *arg2, void *arg3)
{
    struct xcore_message msg;
    int ret;
    struct k_msgq *msg_queue = arg1;

    (void)arg2;
    (void)arg3;

    while (1) {
        if (k_msgq_get(msg_queue, &msg, K_FOREVER) != 0) {
            continue;
        }

        if (!xcore_type_valid(msg.header.type) ||
            msg.header.length > XCORE_MAX_PAYLOAD_SIZE) {
            LOG_WRN("Discarding invalid staged message");
            continue;
        }

        ret = xcore_msg_handler(&msg);
        if (ret != XCORE_OK) {
            LOG_ERR("Handler Error %d", ret);
            continue;
        }
    }
}

int xcore_init(void)
{
    if (xcore_initialized) {
        return XCORE_OK;
    }

    k_msgq_purge(&xcore_heartbeat_queue);
    k_msgq_purge(&xcore_service_queue);

    for (size_t i = 0; i < XCORE_CALLBACK_COUNT; i++) {
        xcore_callbacks[i].callback = NULL;
    }

    xcore_initialized = true;

    return XCORE_OK;
}

int xcore_start(void)
{
    int ret;

    if (!xcore_initialized) {
        return XCORE_ERR_IO;
    }

    if (xcore_started) {
        return XCORE_OK;
    }

    ret = rpmsg_drv_register_rx_callback(RPMSG_DRV_CH_HEARTBEAT, xcore_rx_heartbeat);
    if (ret != 0) {
        return XCORE_ERR_IO;
    }

    ret = rpmsg_drv_register_rx_callback(RPMSG_DRV_CH_SERVICE, xcore_rx_service);
    if (ret != 0) {
        return XCORE_ERR_IO;
    }

    ret = rpmsg_drv_init();
    if (ret != 0) {
        return XCORE_ERR_IO;
    }

    k_thread_create(&xcore_heartbeat_thread,
                    xcore_heartbeat_thread_stack,
                    K_THREAD_STACK_SIZEOF(xcore_heartbeat_thread_stack),
                    xcore_worker,
                    (void*) (&xcore_heartbeat_queue), NULL, NULL,
                    XCORE_HEARTBEAT_TASK_PRIORITY,
                    0,
                    XCORE_TASK_START_DELAY);

    k_thread_create(&xcore_service_thread,
                    xcore_service_thread_stack,
                    K_THREAD_STACK_SIZEOF(xcore_service_thread_stack),
                    xcore_worker,
                    (void*) (&xcore_service_queue), NULL, NULL,
                    XCORE_SERVICE_TASK_PRIORITY,
                    0,
                    XCORE_TASK_START_DELAY);

    xcore_started = true;

    return XCORE_OK;
}

int xcore_send(uint32_t type, const void *data, size_t len)
{
    struct xcore_message msg = { 0 };
    size_t wire_len;
    int ret;

    if (!xcore_started) {
        return XCORE_ERR_IO;
    }

    if ((!xcore_type_valid(type)) ||
        (len > XCORE_MAX_PAYLOAD_SIZE) ||
        (data == NULL)) {
        return XCORE_ERR_INVALID;
    }

    k_mutex_lock(&xcore_send_mutex, K_FOREVER);

    msg.header.type = type;
    msg.header.length = (uint32_t)len;
    msg.header.timestamp_ms = (uint64_t)k_uptime_get();

    if (len > 0U) {
        memcpy(msg.payload, data, len);
    }

    wire_len = sizeof(msg.header) + len;

    /* only service (data) channel goes from M33 core to A55 core */
    ret = rpmsg_drv_send(RPMSG_DRV_CH_SERVICE, &msg, wire_len);

    k_mutex_unlock(&xcore_send_mutex);

    /* rpmsg_drv_send returns bytes sent on success, negative on error */
    if (ret > 0) {
        return XCORE_OK;
    }

    return XCORE_ERR_BUSY;
}

void xcore_close(void)
{
    LOG_ERR("%s should not be used!!!", __func__);
    return;
}

/*
 * Register or replace the callback for one message type.
 */
int xcore_register_recv_callback(uint32_t type, xcore_callback_t callback)
{
    int index;

    /* Registration is allowed only between xcore_init() and xcore_start() */
    if ((!xcore_initialized) || xcore_started) {
        return XCORE_ERR_IO;
    }

    if (!xcore_type_valid(type) || callback == NULL) {
        return XCORE_ERR_INVALID;
    }

    index = xcore_callback_index(type);

    if (index < 0) {
        return XCORE_ERR_INVALID;
    }

    xcore_callbacks[index].callback = callback;

    return XCORE_OK;
}
