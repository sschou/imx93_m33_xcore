/**
 * @file can_drv.c
 * @brief Classic CAN driver on top of the Zephyr CAN API, with a receive queue and recovery after bus faults.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/can.h>
#include <zephyr/logging/log.h>

#include "can_drv.h"

/* Verify using classic CAN not CAN FD */
BUILD_ASSERT(CAN_DRV_MAX_DLEN <= CAN_MAX_DLEN);

LOG_MODULE_REGISTER(can_drv, LOG_LEVEL_DBG);

#define CAN_DRV_SAMPLE_POINT    875     /* 87.5% */
#define CAN_DRV_SJW             10      /* increased tolerance */
#define CAN_DRV_TX_TIMEOUT_MS   50
#define CAN_DRV_RX_QUEUE_DEPTH  16

CAN_MSGQ_DEFINE(can_drv_msgq, CAN_DRV_RX_QUEUE_DEPTH);

static const struct device *can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));
static atomic_t send_fault;
static atomic_t state_fault;

static void can_drv_state_cb(const struct device *dev, enum can_state state,
                             struct can_bus_err_cnt err_cnt, void *user_data)
{
    ARG_UNUSED(dev);
    ARG_UNUSED(err_cnt);
    ARG_UNUSED(user_data);

    if (state == CAN_STATE_BUS_OFF) {
        atomic_set(&state_fault, 1);      /* record only, no printing */
    }
}

static void can_drv_tx_cb(const struct device *dev, int error, void *user_data)
{
    ARG_UNUSED(dev);
    ARG_UNUSED(user_data);

    if (error != 0) {
        atomic_set(&send_fault, error);
    }
}

static void can_drv_recover(void)
{
    can_stop(can_dev);    /* aborts frames stuck in the TX buffers */
    atomic_set(&send_fault, 0);
    atomic_set(&state_fault, 0);
    int ret = can_start(can_dev);
    if (ret != 0) {
        LOG_ERR("can bus cannot restart due to %d", ret);
    }
}

int can_drv_init(uint32_t bitrate, uint32_t rx_id)
{
    struct can_timing timing = { 0 };
    int ret;

    if (!device_is_ready(can_dev)) {
        LOG_ERR("CAN device not ready");
        return -ENODEV;
    }

    ret = can_stop(can_dev);
    if (ret != 0 && ret != -EALREADY) {
        LOG_ERR("can_stop failed %d", ret);
        return ret;
    }

    ret = can_set_mode(can_dev, CAN_MODE_NORMAL);
    if (ret != 0) {
        LOG_ERR("can_set_mode failed %d", ret);
        return ret;
    }

    ret = can_calc_timing(can_dev, &timing, bitrate, CAN_DRV_SAMPLE_POINT);
    if (ret < 0) {
        LOG_ERR("can_calc_timing failed %d", ret);
        return ret;
    }

    /* gives more tolerance to clock drift and phase errors */
    timing.sjw = CAN_DRV_SJW;

    ret = can_set_timing(can_dev, &timing);
    if (ret != 0) {
        LOG_ERR("can_set_timing failed %d", ret);
        return ret;
    }

    atomic_set(&send_fault, 0);
    atomic_set(&state_fault, 0);

    can_set_state_change_callback(can_dev, can_drv_state_cb, NULL);
  
    const struct can_filter filter = {
        .id = rx_id,
        .mask = CAN_STD_ID_MASK,
        .flags = 0,
    };

    ret = can_add_rx_filter_msgq(can_dev, &can_drv_msgq, &filter);
    if (ret < 0) {
        LOG_ERR("can_add_rx_filter_msgq failed %d", ret);
        return ret;
    }
    
    ret = can_start(can_dev);
    if (ret != 0) {
        LOG_ERR("can_start failed %d", ret);
        return ret;
    }

    return 0;
}

int can_drv_send(uint32_t id, const uint8_t *data, uint8_t len)
{
    if (data == NULL || len > CAN_DRV_MAX_DLEN) {
        LOG_ERR("Invalid input parameters");
        return -EINVAL;
    }

    struct can_frame frame = { 0 };
    
    frame.id = id,
    frame.dlc = can_bytes_to_dlc(len),
    frame.flags = 0,

    memcpy(frame.data, data, len);

    if ((atomic_get(&send_fault) != 0) || (atomic_get(&state_fault) != 0)) {
        LOG_WRN("previous send %ld, or state %ld, restarting controller", atomic_get(&send_fault), atomic_get(&state_fault));
        can_drv_recover();
    }

    return can_send(can_dev, &frame, K_MSEC(CAN_DRV_TX_TIMEOUT_MS), can_drv_tx_cb, NULL);
}

int can_drv_recv(uint8_t *data, uint8_t *len, k_timeout_t timeout)
{
    struct can_frame frame;

    int ret = k_msgq_get(&can_drv_msgq, &frame, timeout);
    if (ret != 0) {
        //LOG_ERR("can driver queue error %d", ret);
        return ret;
    }

    uint8_t n = can_dlc_to_bytes(frame.dlc);
    if (n > CAN_DRV_MAX_DLEN) {
        LOG_ERR("invalid can frame size. it should be %d, but got %d", CAN_DRV_MAX_DLEN, n);
        return -EMSGSIZE;   /* not a classic frame, discard */
    }

    memcpy(data, frame.data, n);
    *len = n;

    return 0;
}
