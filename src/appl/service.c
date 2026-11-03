/**
 * @file service.c
 * @brief Service channel handling. Reports the stored crash record to the A55 (Linux) core when it is ready.
 */

#include <stdint.h>
#include <string.h>
#include "xcore.h"
#include "service.h"
#include "xcore_sys.h"
#include "zephyr/logging/log.h"

LOG_MODULE_REGISTER(service, LOG_LEVEL_DBG);

static void service_handler(const struct xcore_message *msg) {
    if(msg == NULL){
        LOG_ERR("%s: Invalid msg pointer", __func__);
        return;
    }

    if (msg->header.type == XCORE_MSG_TYPE_HEARTBEAT) {
        LOG_ERR("%s: heartbeat mesg should not sent to service channel", __func__);
    } else if (msg->header.type == XCORE_MSG_TYPE_SERVICE_READY) {
        uint8_t payload[XCORE_MAX_PAYLOAD_SIZE];
        memset(payload, 0, XCORE_MAX_PAYLOAD_SIZE);
        xcore_crash_retrieve(payload, XCORE_MAX_PAYLOAD_SIZE);
        xcore_send(XCORE_MSG_TYPE_REPORT_CRASH, payload, XCORE_MAX_PAYLOAD_SIZE);
    }

    return;
}


int xcore_service_init(void) {
    int ret;
    ret = xcore_register_recv_callback(XCORE_MSG_TYPE_SERVICE_READY, service_handler);

    if (ret != XCORE_OK) {
        LOG_ERR("Unable to register service callback!!!");
        return -1;
    }

    return 0;
}
