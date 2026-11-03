/**
 * @file reset.h
 * @brief Board reset API.
 */

#ifndef RESET_H
#define RESET_H

/**
 * @brief Reset the whole board using the watchdog.
 *
 * Sets up WDOG to time out right away and waits for the reset. This
 * function does not return.
 */
void force_system_reset(void);

#endif /* RESET_H */
