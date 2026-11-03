/**
 * @file xcore_sys.c
 * @brief XCORE system services: crash record and board reset.
 */

#include <xcore.h>
#include <xcore_sys.h>
#include <storage.h>
#include <reset.h>

_Static_assert(XCORE_MAX_PAYLOAD_SIZE <= STORAGE_CRASH_RECORD_MAX_SIZE,
               "crash record must fit the payload");

int xcore_crash_record(const uint8_t *data, size_t len)
{
    return storage_record_crash(data, len);
}

int xcore_crash_retrieve(uint8_t *buf, size_t len)
{
    return storage_retrieve_crash(buf, len);
}

void xcore_system_reset(void)
{
    force_system_reset();
}
