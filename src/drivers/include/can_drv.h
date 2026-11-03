/**
 * @file can_drv.h
 * @brief Classic CAN driver wrapper API.
 */

#ifndef CAN_DRV_H
#define CAN_DRV_H

#include <stdint.h>
#include <zephyr/kernel.h>


#define CAN_DRV_MAX_DLEN    8   /* classic CAN */

/**
 * @brief Bring up the CAN controller.
 *
 * Sets the bit timing for @p bitrate, adds a receive filter for @p rx_id
 * and starts the controller. Classic CAN only.
 *
 * @param bitrate  Bus bitrate in bit/s.
 * @param rx_id    11-bit standard CAN ID to receive.
 *
 * @retval 0         Controller is running.
 * @retval -ENODEV   CAN device is not ready.
 * @retval <0        Error code from the Zephyr CAN API.
 */
int can_drv_init(uint32_t bitrate, uint32_t rx_id);

/**
 * @brief Send one classic CAN frame.
 *
 * If an earlier send failed or the bus went off, the controller is
 * restarted before this frame is sent.
 *
 * @param id    CAN ID of the frame.
 * @param data  Frame data. Must not be NULL.
 * @param len   Data length in bytes, at most CAN_DRV_MAX_DLEN.
 *
 * @retval 0        Frame was handed to the controller.
 * @retval -EINVAL  @p data is NULL or @p len is too big.
 * @retval <0       Error code from can_send().
 */
int can_drv_send(uint32_t id, const uint8_t *data, uint8_t len);

/**
 * @brief Wait for one received frame.
 *
 * @param[out] data     Buffer for the frame data. Must hold at least
 *                      CAN_DRV_MAX_DLEN bytes.
 * @param[out] len      Number of bytes copied into @p data.
 * @param      timeout  How long to wait for a frame.
 *
 * @retval 0          A frame was received.
 * @retval -EAGAIN    Timeout, no frame received.
 * @retval -EMSGSIZE  Frame is longer than a classic CAN frame, it is dropped.
 */
int can_drv_recv(uint8_t *data, uint8_t *len, k_timeout_t timeout);

#endif
