/**
 * @file rpmsg_priv.h
 * @brief Private definitions of the RPMsg driver: shared memory, names, addresses and thread settings.
 */

#ifndef RPMSG_PRIV_H
#define RPMSG_PRIV_H

#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include <zephyr/drivers/ipm.h>

#include <openamp/open_amp.h>
#include <metal/sys.h>
#include <metal/io.h>
#include <resource_table.h>
#include <addr_translation.h>

#include <zephyr/logging/log.h>

/* Constants derived from device tree */
#define SHM_NODE		DT_CHOSEN(zephyr_ipc_shm)
#define SHM_START_ADDR	DT_REG_ADDR(SHM_NODE)
#define SHM_SIZE		DT_REG_SIZE(SHM_NODE)

/* Rpmsg name and addresses, must match Linux side */
#define PRMSG_NAME_SPACE "rpmsg-cm33" /* it corresponds to rpmsg_char in linux side */
#define PRMSG_BASE_SRC_ADDR         0x40  /* hardcode address should be less than RPMSG_RESERVED_ADDRESSES (0x400) */
#define PRMSG_HEARTBEAT_SRC_ADDR    (PRMSG_BASE_SRC_ADDR)
#define PRMSG_HEARTBEAT_DST_ADDR    (PRMSG_HEARTBEAT_SRC_ADDR + 0x8)
#define PRMSG_OTHER_SRC_ADDR        (PRMSG_BASE_SRC_ADDR + 0x10)
#define PRMSG_OTHER_DST_ADDR        (PRMSG_OTHER_SRC_ADDR + 0x8)

#define RPMSG_RECV_TASK_PRIORITY    K_PRIO_COOP(8)
#define MANAGE_TASK_STACK_SIZE  (1024)
#define RECV_TASK_STACK_SIZE    (1024)

#endif /* RPMSG_PRIV_H */
