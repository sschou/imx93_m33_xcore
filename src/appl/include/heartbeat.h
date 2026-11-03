/**
 * @file heartbeat.h
 * @brief Heartbeat monitor for the A55 (Linux) core.
 */

#ifndef HEARTBEAT_H
#define HEARTBEAT_H

/**
 * @brief Start the heartbeat monitor.
 *
 * Registers the heartbeat callback and starts the monitor. The monitor
 * waits a grace period for the A55 (Linux) to boot, then checks the
 * heartbeat periodically. If too many heartbeats are missed, it saves
 * the last heartbeat payload as the crash record and resets the board.
 *
 * @retval 0   Monitor started.
 * @retval -1  Registering the heartbeat callback failed.
 */
int xcore_heartbeat_init(void);

#endif /* HEARTBEAT_H */
