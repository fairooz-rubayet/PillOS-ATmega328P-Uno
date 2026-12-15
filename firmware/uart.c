/*
 * PillOS USART0 driver (ATmega328P) - PD1 = TX, PD0 = RX (Uno D1/D0)
 *
 * TX: polling on UDRE0. RX: interrupt + ring buffer.
 * Baud: U2X double-speed from 16 MHz (the only way 115200 baud lands
 * within 2% on a 16 MHz crystal: UBRR=16 -> 117647 baud actual).
 * printf retarget: avr-libc fdev stream bound to stdout in uart_init.
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include "uart.h"
#include "board.h"
#include "config.h"
#include "ringbuf.h"

#include <avr/interrupt.h>
#include <avr/io.h>
#include <stdio.h>

static ringbuf_t rx_ring;
static uint8_t rx_storage[CONFIG_UART_RX_BUF_SIZE];

static void uart_putc_raw(char c)
{
    while ((UCSR0A & (1u << UDRE0)) == 0u) {
        /* spin until data register empty */
    }
    UDR0 = (uint8_t)c;
}

static int uart_putc_stream(char c, FILE *stream)
{
    (void)stream;
    if (c == '\n') {
        uart_putc_raw('\r');
    }
    uart_putc_raw(c);
    return 0;
}

static FILE uart_stream = FDEV_SETUP_STREAM(uart_putc_stream, NULL,
                                            _FDEV_SETUP_WRITE);

void uart_init(uint32_t baud)
{
    ringbuf_init(&rx_ring, rx_storage, CONFIG_UART_RX_BUF_SIZE);

    /* U2X double-speed: UBRR = F_CPU/(8*baud) - 1 (rounded). */
    uint16_t ubrr = (uint16_t)((F_CPU / (8UL * (unsigned long)baud)) - 1UL);
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)(ubrr & 0xFFu);

    UCSR0A = (1u << U2X0);
    UCSR0B = (1u << RXEN0) | (1u << TXEN0) | (1u << RXCIE0);
    UCSR0C = (1u << UCSZ01) | (1u << UCSZ00); /* async 8-bit, no parity */

    stdout = &uart_stream;
    stderr = &uart_stream;
}

ISR(USART_RX_vect)
{
    uint8_t byte = UDR0; /* reading UDR clears RXC */
    (void)ringbuf_push(&rx_ring, byte); /* drop on overrun, by design */
}

void uart_putc(char c)
{
    uart_putc_raw(c);
}

void uart_puts(const char *s)
{
    while (*s != '\0') {
        uart_putc_raw(*s++);
    }
}

int uart_getc_nowait(void)
{
    return ringbuf_pop(&rx_ring);
}

int uart_getc_blocking(void)
{
    int c;
    while ((c = uart_getc_nowait()) < 0) {
        /* spin */
    }
    return c;
}

uint32_t uart_rx_pending(void)
{
    return ringbuf_count(&rx_ring);
}
