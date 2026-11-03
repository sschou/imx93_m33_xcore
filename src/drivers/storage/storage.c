/**
 * @file storage.c
 * @brief Crash record storage in SPI flash.
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "storage.h"
#include "zephyr/logging/log.h"

#define SPI_FLASH_SECTOR_SIZE        4096

/* spi flash is defined in boards/imx93_evk_mimx9352_m33.overlay*/
#if DT_HAS_COMPAT_STATUS_OKAY(jedec_spi_nor)
#define SPI_FLASH_COMPAT jedec_spi_nor
#else
#define SPI_FLASH_COMPAT invalid
#endif

LOG_MODULE_REGISTER(xcore_storage);

int storage_record_crash(const uint8_t *data, size_t len) {
    int rc;
    const struct device *flash_dev = DEVICE_DT_GET_ONE(SPI_FLASH_COMPAT);

	if (!device_is_ready(flash_dev)) {
		LOG_ERR("%s: device not ready.\n", flash_dev->name);
		return -1;
	}

    if (len > STORAGE_CRASH_RECORD_MAX_SIZE) {
        LOG_ERR("Crash report len (%u) is too large (should be %u)\n", len, STORAGE_CRASH_RECORD_MAX_SIZE);
        return -1;
    }

    if (data == NULL) {
        LOG_ERR("Invalid data pointer\n");
        return -1;
    }

    /* clean storage area */
	rc = flash_erase(flash_dev, 0, SPI_FLASH_SECTOR_SIZE);
	if (rc != 0) {
		LOG_ERR("Flash erase failed! %d\n", rc);
        return -1;
    }

	rc = flash_write(flash_dev, 0, data, len);
	if (rc != 0) {
		LOG_ERR("Flash write failed! %d\n", rc);
		return -1;
	}

    return 0;
}

int storage_retrieve_crash(uint8_t *buf, size_t len) {
    int rc;
    const struct device *flash_dev = DEVICE_DT_GET_ONE(SPI_FLASH_COMPAT);

	if (!device_is_ready(flash_dev)) {
		LOG_ERR("%s: device not ready.\n", flash_dev->name);
		return -1;
	}

    if (len > STORAGE_CRASH_RECORD_MAX_SIZE) {
        LOG_ERR("Crash report len (%u) is too large (should be %u)\n", len, STORAGE_CRASH_RECORD_MAX_SIZE);
        return -1;
    }

    if (buf == NULL) {
        LOG_ERR("Invalid data pointer\n");
        return -1;
    }

	rc = flash_read(flash_dev, 0, buf, len);
	if (rc != 0) {
		LOG_ERR("Flash read failed! %d\n", rc);
		return -1;
	}

    /* clean storage area */
	rc = flash_erase(flash_dev, 0, SPI_FLASH_SECTOR_SIZE);
	if (rc != 0) {
		LOG_ERR("Flash erase failed! %d\n", rc);
        return -1;
    }

    return 0;
}