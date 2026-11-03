/**
 * @file xcore.h
 * @brief XCORE public API, message format and return codes.
 */

#ifndef XCORE_H
#define XCORE_H

#include <stddef.h>
#include <stdint.h>

/* Configurable limits */
#define XCORE_MAX_PAYLOAD_SIZE       64U
#define XCORE_HEARTBEAT_QUEUE_DEPTH  1U
#define XCORE_SERVICE_QUEUE_DEPTH    8U

/* Message types */
#define XCORE_MSG_TYPE_HEARTBEAT        1U
#define XCORE_MSG_TYPE_SERVICE_READY    2U
#define XCORE_MSG_TYPE_TELEMETRY        3U
#define XCORE_MSG_TYPE_REPORT_CRASH     4U

/* Protocol header */
struct xcore_header {
    uint32_t type;
    uint32_t length;
    uint64_t timestamp_ms;
};

_Static_assert(sizeof(struct xcore_header) == 16,
               "xcore_header size mismatch");

_Static_assert(offsetof(struct xcore_header, type) == 0,
               "xcore_header.type offset mismatch");

_Static_assert(offsetof(struct xcore_header, length) == 4,
               "xcore_header.length offset mismatch");

_Static_assert(offsetof(struct xcore_header, timestamp_ms) == 8,
               "xcore_header.timestamp_ms offset mismatch");

/* Complete application message */
struct xcore_message {
    struct xcore_header header;
    uint8_t payload[XCORE_MAX_PAYLOAD_SIZE];
};

/* API return codes */
#define XCORE_OK                     0
#define XCORE_ERR_INVALID           -1
#define XCORE_ERR_FULL              -2
#define XCORE_ERR_EMPTY             -3
#define XCORE_ERR_BUSY              -4
#define XCORE_ERR_IO                -5
#define XCORE_ERR_NOMEM             -6

/**
 * @brief Initialize the XCORE module.
 *
 * Only sets up the callback registry and clears the receive queues.
 * Call this first, then register the callbacks. Calling it again after
 * a successful init does nothing.
 *
 * @return XCORE_OK on success.
 */
int xcore_init(void);

/**
 * @brief Start the XCORE module.
 *
 * Registers the RPMsg receive handlers, brings up the RPMsg driver and
 * creates the worker threads. After this call no callback registration
 * is allowed.
 *
 * @retval XCORE_OK      Started, or already started.
 * @retval XCORE_ERR_IO  xcore_init() was not called, or the RPMsg driver
 *                       failed to start.
 */
int xcore_start(void);

/**
 * @brief Send a message to the other core.
 *
 * Builds the xcore header (type, length, uptime timestamp) and sends the
 * header plus payload on the RPMsg data channel. Calls from different
 * threads are serialized with a mutex, so it can wait for another sender
 * to finish.
 *
 * @param type  Message type, one of XCORE_MSG_TYPE_*.
 * @param data  Payload buffer. Must not be NULL.
 * @param len   Payload length in bytes, at most XCORE_MAX_PAYLOAD_SIZE.
 *
 * @retval XCORE_OK           Message was sent.
 * @retval XCORE_ERR_INVALID  Wrong type, @p data is NULL, or @p len is too big.
 * @retval XCORE_ERR_IO       xcore_start() was not called yet.
 * @retval XCORE_ERR_BUSY     The RPMsg driver could not send the message.
 */
int xcore_send(uint32_t type, const void *data, size_t len);

/**
 * @brief Close the XCORE module.
 *
 * Not implemented. It only prints an error log and returns. The RPMsg
 * lifecycle is not owned by XCORE.
 */
void xcore_close(void);

/**
 * @brief Receive callback type.
 *
 * Called from the XCORE worker thread, not from the RPMsg receive context.
 * The message is only valid during the call, so copy it if it is needed
 * later.
 *
 * @param msg  Received message, never NULL.
 */
typedef void (*xcore_callback_t)(const struct xcore_message *msg);

/**
 * @brief Register the receive callback for one message type.
 *
 * Each message type has one callback. Registering again for the same type
 * replaces the old one. It must be called after xcore_init() and before
 * xcore_start().
 *
 * @param type      Message type, one of XCORE_MSG_TYPE_*.
 * @param callback  Function to call when this type is received. Must not
 *                  be NULL.
 *
 * @retval XCORE_OK           Callback registered.
 * @retval XCORE_ERR_INVALID  Wrong type or NULL callback.
 * @retval XCORE_ERR_IO       Not initialized yet, or already started.
 */
int xcore_register_recv_callback(uint32_t type, xcore_callback_t callback);

#endif /* XCORE_H */
