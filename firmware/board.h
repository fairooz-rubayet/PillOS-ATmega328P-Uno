/*
 * PillOS board support - ATmega328P (Arduino Uno)
 *   - 16 MHz crystal assumed (Uno standard), Timer0 tick in port.c
 *   - PB5 LED (Uno LED_BUILTIN on D13, active-high)
 *   - sleep mode enabled for the idle task
 */
#ifndef PILLOS_BOARD_H
#define PILLOS_BOARD_H

#include <stdint.h>

/* Core clock: Uno's 16 MHz crystal (fixed on this board). */
extern uint32_t SystemCoreClock;

void board_init(void);

/* PB5 (D13) LED helpers, active-high. */
void board_led_on(void);
void board_led_off(void);
void board_led_toggle(void);
void board_led_write(int on);

/* Soft reset: jump to the reset vector (crt1 re-runs). */
void board_reset(void);

#endif /* PILLOS_BOARD_H */
