/**
 * @file telemetry.h
 * @brief CAN telemetry path to the A55 (Linux) core.
 */

#ifndef TELEMETRY_H
#define TELEMETRY_H

/**
 * @brief Start the CAN telemetry path.
 *
 * Starts the ISO-TP link on the CAN bus and forwards each received
 * message to the A55 (Linux) as a telemetry message. 
 *
 * @retval 0   Telemetry started.
 * @retval <0  Error code from isotp_link_init().
 */
int telemetry_init(void);

#endif
