/**
 * @file isotp_link.c
 * @brief ISO-TP link on top of the CAN driver, based on the isotp-c library.
 */

#include <errno.h>
#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <isotp.h>

#include "can_drv.h"
#include "isotp_link.h"

LOG_MODULE_REGISTER(isotp_link, LOG_LEVEL_DBG);

#define ISOTP_LINK_BITRATE      125000
#define ISOTP_LINK_BUF_SIZE     128
#define ISOTP_LINK_POLL_MS      10
#define ISOTP_LINK_STACKSIZE    1024
#define ISOTP_LINK_PRIORITY     K_PRIO_COOP(7)

static IsoTpLink link;
static uint8_t tx_buf[ISOTP_LINK_BUF_SIZE];
static uint8_t rx_buf[ISOTP_LINK_BUF_SIZE];
static uint8_t rx_payload[ISOTP_LINK_BUF_SIZE];
static isotp_link_rx_cb_t rx_cb;

static struct k_thread link_thread;
K_THREAD_STACK_DEFINE(link_thread_stack, ISOTP_LINK_STACKSIZE);

/* isotp-c hooks */
int isotp_user_send_can(uint32_t arbitration_id, const uint8_t *data, uint8_t size)
{
    int ret = can_drv_send(arbitration_id, data, size);
    if (ret != 0) {
        LOG_ERR("can send failed %d", ret);
        return ISOTP_RET_ERROR;
    }

    return ISOTP_RET_OK;
}

uint32_t isotp_user_get_us(void)
{
    return k_ticks_to_us_near32(k_uptime_ticks());
}

void isotp_user_debug(const char *message, ...)
{
    LOG_DBG("%s", message);
}

static void link_handler(void *p1, void *p2, void *p3)
{
    ARG_UNUSED(p1);
    ARG_UNUSED(p2);
    ARG_UNUSED(p3);

    uint8_t frame[CAN_DRV_MAX_DLEN];
    uint8_t frame_len;
    uint32_t size;

    while (1) {
        /* wakes immediately on a frame, otherwise times out so isotp_poll still runs */
        if (can_drv_recv(frame, &frame_len, K_MSEC(ISOTP_LINK_POLL_MS)) == 0) {
            isotp_on_can_message(&link, frame, frame_len);
        }

        isotp_poll(&link);

        if (isotp_receive(&link, rx_payload, sizeof(rx_payload), &size) == ISOTP_RET_OK) {
            rx_cb(rx_payload, size);
        }
    }
}

int isotp_link_init(uint32_t tx_id, uint32_t rx_id, isotp_link_rx_cb_t cb)
{
    int ret;

    if (cb == NULL) {
        LOG_ERR("Invalid input parameter for callback");
        return -EINVAL;
    }

    ret = can_drv_init(ISOTP_LINK_BITRATE, rx_id);
    if (ret != 0) {
        return ret;
    }

    rx_cb = cb;

    isotp_init_link(&link, tx_id, tx_buf, sizeof(tx_buf), rx_buf, sizeof(rx_buf));

    k_thread_create(&link_thread, link_thread_stack,
                    K_THREAD_STACK_SIZEOF(link_thread_stack),
                    link_handler, NULL, NULL, NULL,
                    ISOTP_LINK_PRIORITY, 0, K_NO_WAIT);

    return 0;
}
