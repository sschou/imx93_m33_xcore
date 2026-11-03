/**
 * @file xcore_sys.h
 * @brief XCORE system services API: crash record and board reset.
 */

#ifndef XCORE_SYS_H
#define XCORE_SYS_H

#include <stddef.h>
#include <stdint.h>

/* System services for the application layer */

/**
 * @brief Store the crash record.
 *
 * @param data  Record data. Must not be NULL.
 * @param len   Record length in bytes, at most XCORE_MAX_PAYLOAD_SIZE.
 *
 * @retval 0   Record was stored.
 * @retval -1  Storing failed.
 */
int xcore_crash_record(const uint8_t *data, size_t len);

/**
 * @brief Read back the stored crash record and clear it.
 *
 * The record can only be read once.
 *
 * @param buf  Buffer for the record. Must not be NULL.
 * @param len  Number of bytes to read, at most XCORE_MAX_PAYLOAD_SIZE.
 *
 * @retval 0   Record was read.
 * @retval -1  Reading failed.
 */
int xcore_crash_retrieve(uint8_t *buf, size_t len);

/**
 * @brief Reset the whole board.
 *
 * This function does not return.
 */
void xcore_system_reset(void);

#endif /* XCORE_SYS_H */
