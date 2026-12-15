/*
 * PillOS - configuration
 *
 * Everything tunable lives here. Change a value, rebuild, done.
 * No heap, no dynamic allocation anywhere in the kernel: all stacks
 * come from a fixed static pool (see kernel.c).
 */
#ifndef PILLOS_CONFIG_H
#define PILLOS_CONFIG_H

#define PILLOS_VERSION        "1.0.0"
#define PILLOS_NAME           "PillOS"

/* Board identity (used by the shell `info`/`mem` commands). */
#define CONFIG_CHIP_NAME      "ATmega328P (Arduino Uno)"
#define CONFIG_CPU_NAME       "AVR 8-bit"
#define CONFIG_FLASH_KIB      32
#define CONFIG_RAM_BYTES      2048

/* --- Kernel ------------------------------------------------------------- */
/* SysTick frequency. 1000 Hz = 1 ms tick granularity. */
#define CONFIG_TICK_HZ        1000

/* Round-robin time slice given to each ready task, in milliseconds. */
#define CONFIG_TIME_SLICE_MS  10

/* Hard cap on number of tasks (TCBs are statically allocated). */
#define CONFIG_MAX_TASKS      8

/* Static stack pool carved up by kernel_create_task(). On AVR the unit
 * is still "words" of 4 bytes for API compatibility with the other
 * ports (internally a byte pool). 160 words = 640 bytes of the Uno's
 * 2 KiB RAM. Budget: idle 16 + shell 80 + LED 16 = 112 words. */
#define CONFIG_STACK_POOL_WORDS 160

#define CONFIG_IDLE_STACK_WORDS 16

/* --- Console / UART ----------------------------------------------------- */
#define CONFIG_UART_BAUD      115200

/* UART RX ring buffer size. Must be a power of two. */
#define CONFIG_UART_RX_BUF_SIZE 64

/* --- Shell -------------------------------------------------------------- */
#define CONFIG_SHELL_LINE_MAX   96
#define CONFIG_SHELL_HISTORY    2
#define CONFIG_SHELL_MAX_TOKENS 8

/* --- Optional demo tasks / peripherals ---------------------------------- */
/* SSD1306 OLED on pins PC5 (SCL) / PC4 (SDA), address 0x3C.
 * DISABLED by default on Uno: the 1 KiB framebuffer does not fit
 * alongside everything else in 2 KiB of RAM. Flipping these on is
 * possible (see README) if you shrink stacks/history further. */
#define CONFIG_OLED_ENABLED       0
#define CONFIG_OLED_TASK_ENABLED  0

/* PB5 heartbeat LED task (Uno LED_BUILTIN on D13). */
#define CONFIG_LED_TASK_ENABLED   1

#endif /* PILLOS_CONFIG_H */
