/**
 * @file telemetry.c
 * @brief CAN telemetry path. Forwards messages received over ISO-TP to the A55 (Linux) core through XCORE.
 */

#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/logging/log.h>

#include "isotp_link.h"
#include "xcore.h"

LOG_MODULE_REGISTER(can_telemetry, LOG_LEVEL_INF);

#define CAN_TELEMETRY_TX_ID     0x001   /* IMX93 TX */
#define CAN_TELEMETRY_RX_ID     0x123   /* set to the STM32 TX ID */

static void on_payload(const uint8_t *payload, uint32_t len)
{
    if (len == 0 || len > XCORE_MAX_PAYLOAD_SIZE) {
        LOG_WRN("telemetry frame drop due to bad length (%d)", len);
        return;
    }

    /* non-blocking; fails when the data endpoint is not ready or busy */
    int ret = xcore_send(XCORE_MSG_TYPE_TELEMETRY, payload, len);
    if (ret != 0) {
        LOG_WRN("telemetry frame drop due to xcore send failed %d", ret);
    }
}

int telemetry_init(void)
{
    return isotp_link_init(CAN_TELEMETRY_TX_ID, CAN_TELEMETRY_RX_ID, on_payload);
}
