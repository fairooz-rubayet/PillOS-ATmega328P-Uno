/*
 * PillOS AVR port layer (ATmega328P) - implemented in port.c
 *
 * No PendSV/SysTick here: Timer0 compare-match fires every 1 ms and
 * the naked TIMER0_COMPA ISR performs the context switch (all GPRs +
 * SREG saved on the task stack). kernel.c (AVR flavour) holds the
 * scheduling policy; this header is the mechanism interface.
 */
#ifndef PILLOS_PORT_H
#define PILLOS_PORT_H

#include <stdint.h>
#include "kernel.h"

/* Pointer to the currently running TCB (defined in kernel.c). The
 * saved stack pointer is TCB word 0 (16-bit on AVR). */
extern tcb_t *volatile g_kernel_current;

/* Set to 1 by kernel_start() so the first tick ISR skips saving the
 * boot/main stack (same trick as the Cortex-M ports). */
extern volatile uint8_t g_first_switch;

/* Called from the tick ISR after saving registers. Picks the next
 * ready task (round-robin) and returns its TCB. */
tcb_t *kernel_pick_next(void);

/* Called from the tick ISR. Advances the tick, wakes delayed tasks,
 * expires the quantum. Returns non-zero if a switch is needed. */
uint8_t kernel_on_tick(void);

/* Configure Timer0 CTC for a 1 ms compare tick (interrupts off/on
 * is the caller's job via port_irq_lock/unlock + sei semantics). */
void port_tick_init(void);

/* Force the tick ISR to run now (sets TIFR0 OCF0A): used by yield/delay. */
void port_pend_switch(void);

/* cli/sei with SREG save-restore (critical sections). */
uint8_t port_irq_lock(void);
void port_irq_unlock(uint8_t sreg);

#endif /* PILLOS_PORT_H */
