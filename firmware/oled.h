/*
 * PillOS SSD1306 OLED driver (128x64, I2C addr 0x3C, bit-banged I2C)
 *
 * Renders into a 1 KiB framebuffer and flushes on demand. Text uses a
 * built-in 3x5 micro font (A-Z, 0-9 and common symbols, lowercase is
 * folded to uppercase) - deliberately tiny and dependency-free.
 * If no display answers on the bus, oled_init() reports "absent" and
 * every other call becomes a harmless no-op.
 */
#ifndef PILLOS_OLED_H
#define PILLOS_OLED_H

#include <stdint.h>

#define OLED_WIDTH  128
#define OLED_HEIGHT 64

/* Probe + initialise the display. Returns 1 if a display responded. */
int oled_init(void);
int oled_is_present(void);

/* Clear the framebuffer (does not flush). */
void oled_clear(void);

/* Send the framebuffer to the display. */
void oled_flush(void);

/* Draw text into the framebuffer at pixel (x, y). Does not flush. */
void oled_draw_text(int x, int y, const char *text);

#endif /* PILLOS_OLED_H */
