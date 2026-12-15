/*
 * PillOS USART1 driver (PA9 = TX, PA10 = RX) - see uart.c
 */
#ifndef PILLOS_UART_H
#define PILLOS_UART_H

#include <stdint.h>

void uart_init(uint32_t baud);

/* Raw transmit (no \n expansion). Blocks until the data register is free. */
void uart_putc(char c);
void uart_puts(const char *s);

/* Non-blocking receive: byte 0..255, or -1 if nothing arrived. */
int uart_getc_nowait(void);

/* Blocking receive (polls). Mostly for early boot / fault paths. */
int uart_getc_blocking(void);

uint32_t uart_rx_pending(void);

#endif /* PILLOS_UART_H */
