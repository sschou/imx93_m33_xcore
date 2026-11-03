/**
 * @file reset.c
 * @brief Board reset through the WDOG2 watchdog.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/sys_io.h>
#include <zephyr/spinlock.h>

#include "reset.h"

#define WDOG_CS				0x0
#define WDOG_CS_ULK_BIT		BIT(11)
#define WDOG_CNT			0x4
#define WDOG_TOVAL			0x8

/* The function program the Watchdog to assert right away and wait.
   The watchdog is set to reset entire system by SRC GENERAL register.
   Then the assertion will go through WDOG_ANY_MASK[WDOGX] and OR gate together before
   triggered WDOG_ANY PAD.
   Reference manual: CH32 System Reset Controller (SRC) and CH69 Watchdog timer (WDOG)
*/
void force_system_reset(void)
{
    struct k_spinlock lock;
    k_spinlock_key_t lock_key;

    lock_key = k_spin_lock(&lock);

	sys_write32(0xd928c520, WDOG2_BASE + WDOG_CNT);
	while ((sys_read32(WDOG2_BASE + WDOG_CS) & WDOG_CS_ULK_BIT) == 0U) {
		;
	}

	sys_write32(0x10, WDOG2_BASE + WDOG_TOVAL);
	sys_write32(0x21e3, WDOG2_BASE + WDOG_CS);
    k_spin_unlock(&lock, lock_key);

    (void)irq_lock();
    /* block until reset */
	while (1) {
		k_cpu_idle();
	}
}