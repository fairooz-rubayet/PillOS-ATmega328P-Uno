/*
 * PillOS interactive shell - see shell.h
 *
 * The editor is a small state machine fed one byte at a time from the
 * UART RX ring: printable echo, backspace, Tab completion against the
 * command table, and ESC [ A/B arrow-key history. Execution is simple
 * in-place tokenisation; commands are plain C functions in a table,
 * so adding one is a one-line entry (see docs/ARCHITECTURE.md).
 */
#include "shell.h"
#include "apps.h"
#include "board.h"
#include "calc.h"
#include "config.h"
#include "kernel.h"
#include "oled.h"
#include "uart.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* AVR: format strings live in flash, not the 2 KiB RAM (printf_P). */
#include <avr/pgmspace.h>
#define printf(fmt, ...) printf_P(PSTR(fmt), ##__VA_ARGS__)

/* Linker symbols (samd21.ld) for the `mem` command.
 * Declared as arrays: the array address IS the symbol address. */
/* avr-libc default linker script symbols (data..bss span in SRAM). */
extern char __data_start[];
extern char __bss_end[];

typedef void (*cmd_fn_t)(int argc, char **argv);

typedef struct {
    const char *name;
    const char *help;
    cmd_fn_t fn;
} command_t;

static const char *task_state_name(task_state_t state)
{
    switch (state) {
        case TASK_READY:   return "READY";
        case TASK_RUNNING: return "RUNNING";
        case TASK_BLOCKED: return "BLOCKED";
        default:           return "UNUSED";
    }
}

/* ------------------------------------------------------------------ */
/* Commands                                                            */
/* ------------------------------------------------------------------ */

static void cmd_help(int argc, char **argv);

static void cmd_help(int argc, char **argv)
{
    (void)argc; (void)argv;
    extern const command_t command_table[];
    extern const int command_count;
    printf("commands:\n");
    for (int i = 0; i < command_count; i++) {
        printf("  %-9s %s\n", command_table[i].name, command_table[i].help);
    }
}

static void cmd_about(int argc, char **argv)
{
    (void)argc; (void)argv;
    printf("%s %s - a tiny preemptive OS for the STM32 Blue Pill\n",
           PILLOS_NAME, PILLOS_VERSION);
    printf("%s @ %lu MHz, round-robin kernel, UART shell, static stacks\n",
           CONFIG_CPU_NAME, (unsigned long)(SystemCoreClock / 1000000u));
    printf("No heap, no init order roulette: what you see is what boots.\n");
}

static void cmd_info(int argc, char **argv)
{
    (void)argc; (void)argv;
    printf("chip      : %s\n", CONFIG_CHIP_NAME);
    printf("cpu       : %s @ %lu MHz\n", CONFIG_CPU_NAME,
           (unsigned long)(SystemCoreClock / 1000000u));
    printf("flash     : %lu KiB @ 0x08000000\n",
           (unsigned long)CONFIG_FLASH_KIB);
    printf("ram       : %lu KiB @ 0x20000000\n",
           (unsigned long)(CONFIG_RAM_BYTES / 1024u));
    printf("PillOS    : %s (tick %d Hz, slice %d ms)\n",
           PILLOS_VERSION, CONFIG_TICK_HZ, CONFIG_TIME_SLICE_MS);
    printf("build     : %s %s\n", __DATE__, __TIME__);
    printf("uptime    : %lu s, tasks: %d\n",
           (unsigned long)kernel_uptime_s(), kernel_task_count());
}

static void cmd_tasks(int argc, char **argv)
{
    (void)argc; (void)argv;
    printf("%-3s %-10s %-9s %s\n", "id", "name", "state", "stack used/total (words)");
    for (int i = 0; i < CONFIG_MAX_TASKS; i++) {
        task_info_t info;
        if (kernel_get_task_info(i, &info) != 0) {
            continue;
        }
        printf("%-3d %-10s %-9s %4lu/%4lu%s\n",
               i, info.name, task_state_name(info.state),
               (unsigned long)info.stack_used_words,
               (unsigned long)info.stack_words,
               (i == kernel_current_task_index()) ? " *" : "");
    }
    printf("* = running now (this shell)\n");
}

static void cmd_led(int argc, char **argv)
{
    if (argc < 2) {
        printf("led: %s, blink period %lu ms\n",
               led_app_mode_name(led_app_get_mode()),
               (unsigned long)led_app_get_blink_ms());
        printf("usage: led on|off|toggle|blink [period_ms]\n");
        return;
    }
    if (strcmp(argv[1], "on") == 0) {
        led_app_set_mode(LED_MODE_ON);
        printf("led on\n");
    } else if (strcmp(argv[1], "off") == 0) {
        led_app_set_mode(LED_MODE_OFF);
        printf("led off\n");
    } else if (strcmp(argv[1], "toggle") == 0) {
        led_app_set_mode(led_app_get_mode() == LED_MODE_OFF
                             ? LED_MODE_ON : LED_MODE_OFF);
        printf("led toggled (now %s)\n", led_app_mode_name(led_app_get_mode()));
    } else if (strcmp(argv[1], "blink") == 0) {
        if (argc >= 3) {
            long ms = strtol(argv[2], NULL, 10);
            if (ms < 20 || ms > 10000) {
                printf("led: period must be 20..10000 ms\n");
                return;
            }
            led_app_set_blink_ms((uint32_t)ms);
        }
        led_app_set_mode(LED_MODE_BLINK);
        printf("led blinking every %lu ms\n",
               (unsigned long)led_app_get_blink_ms());
    } else {
        printf("usage: led on|off|toggle|blink [period_ms]\n");
    }
}

static void cmd_uptime(int argc, char **argv)
{
    (void)argc; (void)argv;
    uint32_t up = kernel_uptime_s();
    printf("up %lud %02luh:%02lum:%02lus (%lu ms, %lu ticks)\n",
           (unsigned long)(up / 86400u),
           (unsigned long)((up % 86400u) / 3600u),
           (unsigned long)((up % 3600u) / 60u),
           (unsigned long)(up % 60u),
           (unsigned long)kernel_tick_ms(),
           (unsigned long)kernel_tick_ms());
}

static void cmd_mem(int argc, char **argv)
{
    (void)argc; (void)argv;
    uint32_t static_used = (uint32_t)(__bss_end - __data_start);
    uint32_t pool_used = kernel_stack_pool_used_bytes();
    uint32_t pool_total = (uint32_t)CONFIG_STACK_POOL_WORDS * 4u;
    printf("static RAM (.data+.bss, incl. stack pool): %lu / %lu bytes (%lu%%)\n",
           (unsigned long)static_used,
           (unsigned long)CONFIG_RAM_BYTES,
           (unsigned long)(static_used * 100u / (unsigned int)CONFIG_RAM_BYTES));
    printf("stack pool in use                        : %lu / %lu bytes\ntask stacks live here; run 'tasks' for per-task usage\n",
           (unsigned long)pool_used, (unsigned long)pool_total);
    printf("free approx (minus heap/stack guard)     : %lu bytes\n",
           (unsigned long)((unsigned int)CONFIG_RAM_BYTES - static_used));
}

static void cmd_echo(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (i > 1) {
            uart_putc(' ');
        }
        uart_puts(argv[i]);
    }
    uart_puts("\r\n");
}

static void cmd_calc(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: calc <expression>   e.g. calc (2+3)*4-10/3\n");
        return;
    }
    char expr[CONFIG_SHELL_LINE_MAX];
    expr[0] = '\0';
    for (int i = 1; i < argc; i++) {
        if (i > 1) {
            strncat(expr, " ", sizeof(expr) - strlen(expr) - 1u);
        }
        strncat(expr, argv[i], sizeof(expr) - strlen(expr) - 1u);
    }
    int32_t result;
    if (calc_eval(expr, &result) != 0) {
        printf("calc: error (bad syntax or division by zero)\n");
        return;
    }
    printf("= %ld  (0x%08lX)\n", (long)result, (unsigned long)(uint32_t)result);
}

static void cmd_clear(int argc, char **argv)
{
    (void)argc; (void)argv;
    uart_puts("\033[2J\033[H");
}

#if CONFIG_OLED_ENABLED
static void cmd_oled(int argc, char **argv)
{
    if (!oled_app_is_present()) {
        printf("oled: no display detected on PB6/PB7 (SCL/SDA, addr 0x3C)\n");
        printf("wiring: VCC->3.3V, GND->GND, SCL->PB6, SDA->PB7\n");
        return;
    }
    if (argc >= 2 && strcmp(argv[1], "on") == 0) {
        oled_app_set_enabled(1);
    } else if (argc >= 2 && strcmp(argv[1], "off") == 0) {
        oled_app_set_enabled(0);
    } else if (argc >= 2) {
        printf("usage: oled on|off\n");
        return;
    }
    printf("oled dashboard: %s\n", oled_app_is_enabled() ? "ON" : "OFF");
}
#endif

static void cmd_reboot(int argc, char **argv)
{
    (void)argc; (void)argv;
    printf("rebooting...\n");
    kernel_delay_ms(50); /* let the last bytes leave the UART */
    board_reset();
}

/* Command table: alphabetical, shown by `help`. Add yours here. */
const command_t command_table[] = {
    {"about",   "what PillOS is",                          cmd_about},
    {"calc",    "calc <expr>  integer calculator",         cmd_calc},
    {"clear",   "clear the terminal",                      cmd_clear},
    {"echo",    "echo <text>",                             cmd_echo},
    {"help",    "show this list",                          cmd_help},
    {"info",    "chip, clocks, build info",                cmd_info},
    {"led",     "led on|off|toggle|blink [ms]",            cmd_led},
    {"mem",     "RAM and stack pool usage",                cmd_mem},
#if CONFIG_OLED_ENABLED
    {"oled",    "oled on|off  (SSD1306 dashboard)",        cmd_oled},
#endif
    {"reboot",  "reboot the board",                        cmd_reboot},
    {"tasks",   "list tasks and stack usage",              cmd_tasks},
    {"uptime",  "how long PillOS has been running",        cmd_uptime},
    {"version", "print the PillOS version",                cmd_about},
};

const int command_count =
    (int)(sizeof(command_table) / sizeof(command_table[0]));

/* ------------------------------------------------------------------ */
/* Line editor state                                                   */
/* ------------------------------------------------------------------ */

static char line_buf[CONFIG_SHELL_LINE_MAX];
static int line_len;

/* Bounded string copy that always NUL-terminates (and never triggers
 * -Wstringop-truncation noise the way strncpy does). */
static void copy_str(char *dst, const char *src, size_t dst_size)
{
    size_t i = 0;
    if (dst_size == 0u) {
        return;
    }
    while (src[i] != '\0' && i + 1u < dst_size) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static char history[CONFIG_SHELL_HISTORY][CONFIG_SHELL_LINE_MAX];
static int hist_count;    /* number of stored entries          */
static int hist_pos = -1; /* -1 = editing fresh line           */

static void print_prompt(void)
{
    uart_puts("pill> ");
}

static void redraw_line(void)
{
    printf("\r\033[Kpill> %s", line_buf);
}

static void save_history(const char *line)
{
    if (line[0] == '\0') {
        return;
    }
    if (hist_count > 0 &&
        strcmp(history[hist_count - 1], line) == 0) {
        return; /* consecutive duplicate */
    }
    if (hist_count >= CONFIG_SHELL_HISTORY) {
        /* Shift out the oldest entry. */
        memmove(&history[0], &history[1],
                sizeof(history[0]) * (uint32_t)(CONFIG_SHELL_HISTORY - 1));
        hist_count = CONFIG_SHELL_HISTORY - 1;
    }
    copy_str(history[hist_count], line, CONFIG_SHELL_LINE_MAX);
    hist_count++;
}

static void load_into_line(const char *s)
{
    copy_str(line_buf, s, CONFIG_SHELL_LINE_MAX);
    line_len = (int)strlen(line_buf);
    redraw_line();
}

static void history_up(void)
{
    if (hist_count == 0) {
        return;
    }
    if (hist_pos < 0) {
        hist_pos = hist_count - 1;
    } else if (hist_pos > 0) {
        hist_pos--;
    }
    load_into_line(history[hist_pos]);
}

static void history_down(void)
{
    if (hist_pos < 0) {
        return;
    }
    hist_pos++;
    if (hist_pos >= hist_count) {
        hist_pos = -1;
        load_into_line("");
    } else {
        load_into_line(history[hist_pos]);
    }
}

static void tab_complete(void)
{
    /* Complete the first word only. */
    int prefix_len = 0;
    while (line_buf[prefix_len] != '\0' && line_buf[prefix_len] != ' ') {
        prefix_len++;
    }
    if (prefix_len == 0 || line_buf[prefix_len] == ' ') {
        return; /* empty or already past the first word */
    }

    const command_t *match = NULL;
    int matches = 0;
    for (int i = 0; i < command_count; i++) {
        if (strncmp(command_table[i].name, line_buf, (size_t)prefix_len) == 0) {
            match = &command_table[i];
            matches++;
        }
    }

    if (matches == 0) {
        uart_putc('\a'); /* bell: no candidates */
        return;
    }
    if (matches > 1) {
        uart_puts("\r\n");
        for (int i = 0; i < command_count; i++) {
            if (strncmp(command_table[i].name, line_buf, (size_t)prefix_len) == 0) {
                printf("%s  ", command_table[i].name);
            }
        }
        uart_puts("\r\n");
        redraw_line();
        return;
    }

    /* Unique match: replace first word with the full name + space. */
    char completed[CONFIG_SHELL_LINE_MAX];
    copy_str(completed, match->name, sizeof(completed));
    size_t used = strlen(completed);
    if (used + 1u < sizeof(completed)) {
        completed[used++] = ' ';
        completed[used] = '\0';
    }
    const char *rest = line_buf + prefix_len;
    while (*rest != '\0' && used + 1u < sizeof(completed)) {
        completed[used++] = *rest++;
    }
    completed[used] = '\0';
    load_into_line(completed);
}

/* ------------------------------------------------------------------ */
/* Execution                                                           */
/* ------------------------------------------------------------------ */

static void execute_line(void)
{
    save_history(line_buf);
    hist_pos = -1;

    /* Tokenise in place (mutable copy is line_buf itself). */
    char *argv[CONFIG_SHELL_MAX_TOKENS];
    int argc = 0;
    char *p = line_buf;
    while (*p != '\0' && argc < CONFIG_SHELL_MAX_TOKENS) {
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        argv[argc++] = p;
        while (*p != '\0' && *p != ' ' && *p != '\t') {
            p++;
        }
        if (*p != '\0') {
            *p = '\0';
            p++;
        }
    }

    if (argc == 0) {
        return;
    }

    for (int i = 0; i < command_count; i++) {
        if (strcmp(argv[0], command_table[i].name) == 0) {
            command_table[i].fn(argc, argv);
            return;
        }
    }
    printf("unknown command '%s' - type 'help'\n", argv[0]);
}

static void print_banner(void)
{
    printf("\n");
    printf("   ____  _ _ _    ___  ____   ___ \n");
    printf("  |  _ \\ (_) | |  / _ \\/ ___| / _ \\\n");
    printf("  | |_) | | | | | | | \\___ \\| | | |\n");
    printf("  |  __/ | | | |_| |_| |___) | |_| |\n");
    printf("  |_|    |_|_|_|  \\___/|____/ \\___/\n");
    printf("\n%s %s - tiny OS for %s (%s @ %lu MHz)\n",
           PILLOS_NAME, PILLOS_VERSION, CONFIG_CHIP_NAME, CONFIG_CPU_NAME,
           (unsigned long)(SystemCoreClock / 1000000u));
    printf("Type 'help' for commands.\n\n");
}

/* ------------------------------------------------------------------ */
/* Shell task                                                          */
/* ------------------------------------------------------------------ */

void shell_task_fn(void *arg)
{
    (void)arg;

    /* Unbuffered stdout: the prompt must appear immediately.
     * (avr-libc stdio is unbuffered by default - no setvbuf there.) */
#ifndef __AVR__
    setvbuf(stdout, NULL, _IONBF, 0);
#endif

    print_banner();
    print_prompt();

    int esc_state = 0;      /* 0=none, 1=got ESC, 2=got ESC [     */
    int swallow_lf = 0;     /* previous Enter was CR: eat one LF  */

    line_buf[0] = '\0';
    line_len = 0;

    for (;;) {
        int c = uart_getc_nowait();
        if (c < 0) {
            kernel_delay_ms(1); /* poll at 1 kHz, then block-sleep */
            continue;
        }

        if (esc_state == 1) {
            esc_state = (c == '[') ? 2 : 0;
            continue;
        }
        if (esc_state == 2) {
            esc_state = 0;
            if (c == 'A') {
                history_up();
            } else if (c == 'B') {
                history_down();
            }
            /* Left/right arrows and other sequences: ignored. */
            continue;
        }

        if (c == 0x1B) {
            esc_state = 1;
            continue;
        }

        if (swallow_lf && c == '\n') {
            swallow_lf = 0;
            continue;
        }
        swallow_lf = 0;

        if (c == '\r' || c == '\n') {
            uart_puts("\r\n");
            if (c == '\r') {
                swallow_lf = 1;
            }
            execute_line();
            line_buf[0] = '\0';
            line_len = 0;
            print_prompt();
        } else if (c == '\t') {
            tab_complete();
        } else if (c == 0x7F || c == 0x08) {
            if (line_len > 0) {
                line_len--;
                line_buf[line_len] = '\0';
                uart_puts("\b \b");
            }
        } else if (c >= 0x20 && c < 0x7F) {
            if (line_len < CONFIG_SHELL_LINE_MAX - 1) {
                line_buf[line_len++] = (char)c;
                line_buf[line_len] = '\0';
                uart_putc((char)c);
            }
        }
        /* Other control characters are ignored. */
    }
}
