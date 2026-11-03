/**
 * @file service.h
 * @brief Service channel handling for the A55 (Linux) core.
 */

#ifndef SERVICE_H
#define SERVICE_H

/**
 * @brief Register the service callback.
 *
 * When the A55 (Linux) sends the service ready message, the stored crash
 * record is read back and sent to it as a report crash message.  
 *
 * @retval 0   Callback registered.
 * @retval -1  Registering the callback failed.
 */
int xcore_service_init(void);

#endif /* SERVICE_H */
