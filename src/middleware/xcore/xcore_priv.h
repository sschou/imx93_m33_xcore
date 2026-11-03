/**
 * @file xcore_priv.h
 * @brief Private settings of XCORE: thread stack sizes, priorities and start delay.
 */

#ifndef XCORE_PRIV_H
#define XCORE_PRIV_H

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <xcore.h>
#include <rpmsg_drv.h>

#define XCORE_HEARTBEAT_TASK_STACK_SIZE 512  /* only handle heartbeat, no many memory is needed */
#define XCORE_SERVICE_TASK_STACK_SIZE   1024
#define XCORE_HEARTBEAT_TASK_PRIORITY   K_PRIO_COOP(0)  /* check for heartbeat as often as possible */
#define XCORE_SERVICE_TASK_PRIORITY     K_PRIO_PREEMPT(7)
#define XCORE_TASK_START_DELAY          K_NO_WAIT

#endif /* XCORE_PRIV_H */
