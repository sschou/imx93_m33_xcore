/**
 * @file isotp_link.h
 * @brief ISO-TP link API.
 */

#ifndef ISOTP_LINK_H
#define ISOTP_LINK_H

#include <stdint.h>

/**
 * @brief Receive callback type.
 *
 * Called from the isotp thread with each complete reassembled message.
 * The payload buffer is reused for the next message, so copy the data if
 * it is needed after the callback returns.
 *
 * @param payload  Reassembled message data.
 * @param len      Message length in bytes.
 */
typedef void (*isotp_link_rx_cb_t)(const uint8_t *payload, uint32_t len);

/**
 * @brief Start the ISO-TP link.
 *
 * Brings up the CAN driver with the bitrate set in isotp_link.c and
 * creates the isotp thread.
 *
 * @param tx_id  CAN ID used to send.
 * @param rx_id  CAN ID to receive.
 * @param cb     Called for each complete received message. Must not be NULL.
 *
 * @retval 0        Link is running.
 * @retval -EINVAL  @p cb is NULL.
 * @retval <0       Error code from can_drv_init().
 */
int isotp_link_init(uint32_t tx_id, uint32_t rx_id, isotp_link_rx_cb_t cb);

#endif