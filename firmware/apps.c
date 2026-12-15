/*
 * PillOS demo applications - see apps.h
 */
#include "apps.h"
#include "board.h"
#include "kernel.h"
#include "oled.h"
#include "config.h"

#include <stdio.h>

/* AVR: format strings live in flash, not the 2 KiB RAM (printf_P). */
#include <avr/pgmspace.h>
#define printf(fmt, ...) printf_P(PSTR(fmt), ##__VA_ARGS__)

/* --- LED app state ------------------------------------------------------ */
static volatile led_mode_t led_mode = LED_MODE_BLINK;
static volatile uint32_t led_blink_ms = 500;

void led_app_set_mode(led_mode_t mode)
{
    led_mode = mode;
}

led_mode_t led_app_get_mode(void)
{
    return led_mode;
}

void led_app_set_blink_ms(uint32_t ms)
{
    if (ms >= 20u && ms <= 10000u) {
        led_blink_ms = ms;
    }
}

uint32_t led_app_get_blink_ms(void)
{
    return led_blink_ms;
}

const char *led_app_mode_name(led_mode_t mode)
{
    switch (mode) {
        case LED_MODE_ON:    return "ON";
        case LED_MODE_BLINK: return "BLINK";
        case LED_MODE_OFF:
        default:             return "OFF";
    }
}

void led_task_fn(void *arg)
{
    (void)arg;
    int level = 0;
    for (;;) {
        led_mode_t mode = led_mode;
        if (mode == LED_MODE_ON) {
            board_led_on();
            kernel_delay_ms(50);
        } else if (mode == LED_MODE_BLINK) {
            level = !level;
            board_led_write(level);
            kernel_delay_ms(led_blink_ms);
        } else {
            board_led_off();
            kernel_delay_ms(50);
        }
    }
}

/* --- OLED dashboard app ------------------------------------------------- */
static volatile int oled_enabled = 1;

int oled_app_is_present(void)
{
    return oled_is_present();
}

int oled_app_is_enabled(void)
{
    return oled_enabled;
}

void oled_app_set_enabled(int enabled)
{
    oled_enabled = enabled ? 1 : 0;
}

void oled_task_fn(void *arg)
{
    (void)arg;
#if !CONFIG_OLED_ENABLED
    /* OLED compiled out (e.g. ATmega328P's 2 KiB RAM): park cheaply. */
    for (;;) {
        kernel_delay_ms(1000);
    }
#else
    char line[28];
    int was_shown = 0;

    for (;;) {
        if (!oled_is_present()) {
            /* No display wired up: park cheaply and check never. */
            kernel_delay_ms(1000);
            continue;
        }
        if (!oled_enabled) {
            if (was_shown) {
                oled_clear();
                oled_flush();
                was_shown = 0;
            }
            kernel_delay_ms(200);
            continue;
        }

        uint32_t up = kernel_uptime_s();
        uint32_t h = up / 3600u;
        uint32_t m = (up % 3600u) / 60u;
        uint32_t s = up % 60u;

        oled_clear();
        oled_draw_text(0, 0, "PILLOS " PILLOS_VERSION);
        snprintf(line, sizeof(line), "UP %02u:%02u:%02u",
                 (unsigned int)h, (unsigned int)m, (unsigned int)s);
        oled_draw_text(0, 10, line);
        snprintf(line, sizeof(line), "TASKS %d", kernel_task_count());
        oled_draw_text(0, 20, line);
        snprintf(line, sizeof(line), "LED %s %ums",
                 led_app_mode_name(led_app_get_mode()),
                 (unsigned int)led_app_get_blink_ms());
        oled_draw_text(0, 30, line);
        snprintf(line, sizeof(line), "TICK %lu", (unsigned long)kernel_tick_ms());
        oled_draw_text(0, 40, line);
        oled_flush();
        was_shown = 1;

        kernel_delay_ms(500);
    }
#endif /* CONFIG_OLED_ENABLED */
}
