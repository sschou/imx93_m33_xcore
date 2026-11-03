/**
 * @file storage.h
 * @brief Crash record storage API.
 */

#ifndef STORAGE_H
#define STORAGE_H

#include <stddef.h>
#include <stdint.h>

/* Maximum size of the crash record kept in SPI flash */
#define STORAGE_CRASH_RECORD_MAX_SIZE 64U

/**
 * @brief Store the crash record in SPI flash.
 *
 * Erases the storage sector first, then writes @p len bytes to it. Any
 * old record is lost.
 *
 * @param data  Record data. Must not be NULL.
 * @param len   Record length in bytes, at most STORAGE_CRASH_RECORD_MAX_SIZE.
 *
 * @retval 0   Record was written.
 * @retval -1  Flash not ready, bad parameters, or an erase/write error.
 */
int storage_record_crash(const uint8_t *data, size_t len);

/**
 * @brief Read the crash record from SPI flash and clear it.
 *
 * Reads @p len bytes, then erases the storage sector, so the same record
 * can only be read once.
 *
 * @param buf  Buffer for the record. Must not be NULL.
 * @param len  Number of bytes to read, at most STORAGE_CRASH_RECORD_MAX_SIZE.
 *
 * @retval 0   Record was read and the sector was erased.
 * @retval -1  Flash not ready, bad parameters, or a read/erase error.
 */
int storage_retrieve_crash(uint8_t *buf, size_t len);

#endif /* STORAGE_H */
