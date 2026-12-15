/*
 * PillOS main - boot sequence
 *
 *   1. clocks + LED pin (board.c)          -> 72 MHz, or HSI fallback
 *   2. UART console (uart.c)               -> printf works from here on
 *   3. kernel (kernel.c / port.c)          -> idle task exists
 *   4. create application tasks            -> shell, LED, OLED
 *   5. start scheduler                     -> never returns
 *
 * The boot log lines below come from thread context on MSP; the banner
 * and prompt after them come from the shell task on its own stack -
 * that hand-over is the scheduler doing its first context switch.
 */
#include <stdio.h>

/* AVR: format strings live in flash, not the 2 KiB RAM (printf_P). */
#include <avr/pgmspace.h>
#define printf(fmt, ...) printf_P(PSTR(fmt), ##__VA_ARGS__)

#include "apps.h"
#include "board.h"
#include "config.h"
#include "kernel.h"
#include "oled.h"
#include "shell.h"
#include "uart.h"

int main(void)
{
    board_init();
    uart_init(CONFIG_UART_BAUD);

    printf("[boot] %s %s starting\n", PILLOS_NAME, PILLOS_VERSION);
    printf("[boot] core clock: %lu MHz%s\n",
           (unsigned long)(SystemCoreClock / 1000000u),
           (SystemCoreClock == 16000000u) ? "" : " (clock anomaly?)");
    printf("[boot] UART1 console ready (%u baud, 8N1)\n",
           (unsigned int)CONFIG_UART_BAUD);

    kernel_init();
    printf("[boot] kernel ready (1 ms tick, %u ms time slice)\n",
           (unsigned int)CONFIG_TIME_SLICE_MS);

    if (kernel_create_task("shell", shell_task_fn, NULL, 80) != 0) {
        printf("[boot] ERROR: could not create shell task\n");
    } else {
        printf("[boot] shell task created\n");
    }

#if CONFIG_LED_TASK_ENABLED
    if (kernel_create_task("led", led_task_fn, NULL, 16) != 0) {
        printf("[boot] ERROR: could not create led task\n");
    } else {
        printf("[boot] led task created (PB5 LED, blinking)\n");
    }
#endif

#if CONFIG_OLED_TASK_ENABLED
    if (oled_init()) {
        printf("[boot] OLED detected on PA08/PA09 (0x3C)\n");
    } else {
        printf("[boot] no OLED found (optional - continuing without)\n");
    }
    if (kernel_create_task("oled", oled_task_fn, NULL, 256) != 0) {
        printf("[boot] ERROR: could not create oled task\n");
    } else {
        printf("[boot] oled task created\n");
    }
#endif

    printf("[boot] %d tasks ready - starting scheduler\n", kernel_task_count());
    kernel_start();

    return 0; /* unreachable */
}
