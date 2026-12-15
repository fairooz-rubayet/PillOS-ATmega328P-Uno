/*
 * PillOS demo applications - real tasks running on the kernel:
 *   - led_task:   board LED heartbeat (off / on / blink, shell-controlled)
 *   - oled_task:  SSD1306 dashboard (uptime, task count, LED mode)
 * The shell drives these through the small API below.
 */
#ifndef PILLOS_APPS_H
#define PILLOS_APPS_H

#include <stdint.h>

typedef enum {
    LED_MODE_OFF = 0,
    LED_MODE_ON,
    LED_MODE_BLINK
} led_mode_t;

void led_app_set_mode(led_mode_t mode);
led_mode_t led_app_get_mode(void);
void led_app_set_blink_ms(uint32_t ms);
uint32_t led_app_get_blink_ms(void);
const char *led_app_mode_name(led_mode_t mode);

void led_task_fn(void *arg);   /* task entry point (see main.c)   */
void oled_task_fn(void *arg);  /* task entry point (see main.c)   */

/* Optional display app state (no-ops if CONFIG_OLED_ENABLED is 0). */
int oled_app_is_present(void);
int oled_app_is_enabled(void);
void oled_app_set_enabled(int enabled);

#endif /* PILLOS_APPS_H */
