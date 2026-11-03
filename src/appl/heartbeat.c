/**
 * @file heartbeat.c
 * @brief Heartbeat monitor for the A55 (Linux) core. Saves a crash record and resets the board when the heartbeat is lost.
 */

#include <stdint.h>
#include <string.h>
#include "xcore.h"
#include "heartbeat.h"
#include "xcore_sys.h"
#include "zephyr/kernel.h"
#include "zephyr/logging/log.h"
#include "zephyr/logging/log_ctrl.h"

LOG_MODULE_REGISTER(heartbeat, LOG_LEVEL_WRN);

static void heartbeat_timer_expire(struct k_timer *timer);

#define XCORE_HEARTBEAT_THRESHOLD       1200 /* 1000 ms is limit, 1200 for tolerance */
#define XCORE_HEARTBEAT_MISS_LIMIT      5
#define HB_RECOVERY_START_DELAY         K_NO_WAIT
#define XCORE_HEARTBEAT_GRACE_PERIOD    K_MINUTES(2)

static struct k_spinlock hb_lock;
static struct k_thread xcore_hb_recovery_thread;
K_THREAD_STACK_DEFINE(xcore_hb_recovery_stack, 512);
K_TIMER_DEFINE(hb_timer, heartbeat_timer_expire, NULL);
K_SEM_DEFINE(hb_recovery_sem, 0, 1);

static bool hb_has_started = false;
static uint64_t prev_time = 0;
static uint64_t cur_time = 0;
static uint8_t miss_count = 0;
static uint8_t payload[XCORE_MAX_PAYLOAD_SIZE];

static void heartbeat(const struct xcore_message *msg) {
    if(msg == NULL){
        LOG_ERR("%s: Invalid msg pointer", __func__);
        return;
    }

    if (msg->header.type == XCORE_MSG_TYPE_HEARTBEAT) {
        LOG_DBG("%s: Got heartbeat callback", __func__);
    }

    k_spinlock_key_t key = k_spin_lock(&hb_lock);
    cur_time = msg->header.timestamp_ms;
    memcpy(payload, msg->payload, XCORE_MAX_PAYLOAD_SIZE);
    hb_has_started = true;
    k_spin_unlock(&hb_lock, key);

}

/* This runs in timer interrupt context */
static void heartbeat_timer_expire(struct k_timer *timer)
{
    k_spinlock_key_t key = k_spin_lock(&hb_lock);
    if ((cur_time == 0) && (prev_time == 0) && (hb_has_started)) {
        prev_time = cur_time;
    } else {
        /* time up, either no heartbeat ever received or it exceed limit or does not advance */
        uint64_t diff = cur_time - prev_time;
        if ((!hb_has_started) ||
            (diff > XCORE_HEARTBEAT_THRESHOLD) ||
            (diff == 0)) {
            miss_count++;
            if (miss_count >= XCORE_HEARTBEAT_MISS_LIMIT) {
                /* do recovery */
                k_timer_stop(&hb_timer);
                k_sem_give(&hb_recovery_sem);
            }
        } else {
            miss_count = 0; /* reset count when everything is normal */
        }

        prev_time = cur_time;
    }
    k_spin_unlock(&hb_lock, key);

    k_timer_start(&hb_timer, K_SECONDS(1), K_NO_WAIT);
}

static void xcore_hb_recovery_handler(void *arg1, void *arg2, void *arg3) {

    ARG_UNUSED(arg1);
    ARG_UNUSED(arg2);
    ARG_UNUSED(arg3);

    k_sem_take(&hb_recovery_sem, K_FOREVER);

    log_panic();

    LOG_ERR("Missing heartbeat over threshold %d, reset now!!!", XCORE_HEARTBEAT_MISS_LIMIT);
    /* do write message to spi flash */
    xcore_crash_record(payload, XCORE_MAX_PAYLOAD_SIZE);

    LOG_ERR("Prepare to reset!!!");
    /* do reset via watchdog, it blocks until reset */
    xcore_system_reset();

    /* to be safe, block entire system, loop endlessly  */
    while(1) {
        k_cpu_idle();
    }
}

int xcore_heartbeat_init(void) {
    int ret = xcore_register_recv_callback(XCORE_MSG_TYPE_HEARTBEAT, heartbeat);

    if (ret != XCORE_OK) {
        LOG_ERR("Unable to register heartbeat callback!!!");
        return -1;
    }

    memset(payload, 0, XCORE_MAX_PAYLOAD_SIZE);

    k_thread_create(&xcore_hb_recovery_thread,
                    xcore_hb_recovery_stack,
                    K_THREAD_STACK_SIZEOF(xcore_hb_recovery_stack),
                    xcore_hb_recovery_handler,
                    NULL, NULL, NULL,
                    K_PRIO_COOP(0),
                    0,
                    HB_RECOVERY_START_DELAY);

    /* Initially wait for grace period for A55 (Linux) to boot and start the heartbeat process */
    k_timer_start(&hb_timer, XCORE_HEARTBEAT_GRACE_PERIOD, K_NO_WAIT);

    return 0;
}
