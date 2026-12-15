/*
 * PillOS board support (ATmega328P / Arduino Uno)
 *
 * - 16 MHz crystal (Uno standard; fuses assumed factory: ext crystal,
 *   BOD 2.7 V). Timer0 1 ms tick is set up in port.c at kernel_start.
 * - Heap: avr-libc's malloc manages .bss..SP itself; PillOS's kernel
 *   never mallocs (static pool), printf may use a little internally.
 * - board_reset() jumps to vector 0: crt1 re-runs full init. On a
 *   chip-erased target (no Optiboot) this is equivalent to a cold boot.
 */
#include "board.h"

#include <avr/io.h>

uint32_t SystemCoreClock = 16000000u;

#define LED_PIN PB5

void board_led_write(int on)
{
    if (on) {
        PORTB |= (1u << LED_PIN);
    } else {
        PORTB &= ~(1u << LED_PIN);
    }
}

void board_led_on(void)  { board_led_write(1); }
void board_led_off(void) { board_led_write(0); }
void board_led_toggle(void)
{
    PORTB ^= (1u << LED_PIN);
}

void board_reset(void)
{
    __asm__ volatile("cli");
    __asm__ volatile("jmp 0");
    for (;;) { /* never reached */ }
}

void board_init(void)
{
    /* LED PB5 as output, off. */
    PORTB &= ~(1u << LED_PIN);
    DDRB |= (1u << LED_PIN);

    /* Enable sleep mode (SE) for the idle task's `sleep` instruction. */
    SMCR |= (1u << SE);

    SystemCoreClock = 16000000u;
}
