/**
 * @file main.c
 * @brief Application entry point. Brings up XCORE and the applications in order, then starts the stack.
 */

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <xcore.h>
#include <heartbeat.h>
#include <service.h>
#include <telemetry.h>

LOG_MODULE_REGISTER(Main, LOG_LEVEL_DBG);

int main(void)
{
    LOG_DBG("Main is up!! %s:%s", __DATE__, __TIME__);
    /* Bring-up order: middleware registry, applications register, then start the stack */
    xcore_init();
    xcore_heartbeat_init();
    xcore_service_init();
    telemetry_init();
    xcore_start();

    while (1) {
        k_sleep(K_FOREVER);
    }
    return 0;
}
