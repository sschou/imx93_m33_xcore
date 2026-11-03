/**
 * @file rpmsg_drv.h
 * @brief RPMsg driver API.
 */

#ifndef RPMSG_DRV_H
#define RPMSG_DRV_H

#include <stddef.h>

/** Endpoints owned by the driver. */
enum rpmsg_drv_channel {
    RPMSG_DRV_CH_HEARTBEAT,
    RPMSG_DRV_CH_SERVICE,
    RPMSG_DRV_CH_COUNT,
};

/**
 * @brief Receive callback type.
 *
 * Runs in the rpmsg manage thread.
 *
 * @param data  Received packet.
 * @param len   Packet length in bytes.
 *
 * @return 0 when the packet is accepted, non-zero when it is rejected.
 */
typedef int (*rpmsg_drv_rx_callback_t)(const void *data, size_t len);

/**
 * @brief Register the receive callback of a channel.
 *
 * Must be called before rpmsg_drv_init(). Registering again for the same
 * channel replaces the old callback.
 *
 * @param channel   Channel to receive from.
 * @param callback  Function to call for each received packet. Must not
 *                  be NULL.
 *
 * @retval 0        Callback registered.
 * @retval -EBUSY   rpmsg_drv_init() was already called.
 * @retval -EINVAL  Bad channel or NULL callback.
 */
int rpmsg_drv_register_rx_callback(enum rpmsg_drv_channel channel,
                                   rpmsg_drv_rx_callback_t callback);

/**
 * @brief Start the rpmsg driver.
 *
 * Creates the rpmsg manage thread. The thread brings up OpenAMP and
 * creates the endpoints, so the channels are not ready right when this
 * function returns.
 *
 * @return 0 always.
 */
int rpmsg_drv_init(void);

/**
 * @brief Send a packet on a channel.
 *
 * @param channel  Channel to send on.
 * @param data     Packet data. Must not be NULL.
 * @param len      Packet length in bytes. Must not be 0.
 *
 * @return Number of bytes sent, or -1 on error (bad parameters, endpoint
 *         not ready, or the send failed).
 */
int rpmsg_drv_send(enum rpmsg_drv_channel channel, const void *data, size_t len);

#endif /* RPMSG_DRV_H */
