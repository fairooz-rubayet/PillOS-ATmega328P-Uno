/*
 * PillOS SSD1306 OLED driver - see oled.h for the design notes.
 * Framebuffer layout: 8 pages of 8 pixel-rows; byte index x + page*128,
 * bit 0 of each byte is the top pixel of the page (SSD1306 native).
 */
#include "oled.h"
#include "i2c_bitbang.h"
#include <stddef.h>
#include <string.h>

#define OLED_ADDR_WRITE ((uint8_t)(0x3Cu << 1))

static uint8_t fb[OLED_WIDTH * (OLED_HEIGHT / 8)];
static int present;

/* ------------------------------------------------------------------ */
/* 3x5 micro font. Each glyph is 5 rows; row bits: bit2=left,        */
/* bit1=middle, bit0=right. E.g. 'A' = 010 101 111 101 101.           */
/* ------------------------------------------------------------------ */
typedef struct {
    char ch;
    uint8_t rows[5];
} glyph_t;

static const glyph_t font_table[] = {
    {' ', {0, 0, 0, 0, 0}},
    {'!', {2, 2, 2, 0, 2}},
    {'?', {6, 5, 1, 0, 2}},
    {'.', {0, 0, 0, 0, 2}},
    {',', {0, 0, 0, 2, 4}},
    {':', {0, 2, 0, 2, 0}},
    {'-', {0, 0, 7, 0, 0}},
    {'+', {0, 2, 7, 2, 0}},
    {'/', {1, 1, 2, 4, 4}},
    {'%', {5, 1, 2, 4, 5}},
    {'(', {1, 2, 2, 2, 1}},
    {')', {4, 2, 2, 2, 4}},
    {'=', {0, 7, 0, 7, 0}},
    {'<', {1, 2, 4, 2, 1}},
    {'>', {4, 2, 1, 2, 4}},
    {'_', {0, 0, 0, 0, 7}},
    {'*', {2, 5, 2, 0, 0}},
    {'\'', {2, 2, 0, 0, 0}},
    {'0', {7, 5, 5, 5, 7}},
    {'1', {2, 6, 2, 2, 7}},
    {'2', {7, 1, 7, 4, 7}},
    {'3', {7, 1, 7, 1, 7}},
    {'4', {5, 5, 7, 1, 1}},
    {'5', {7, 4, 7, 1, 7}},
    {'6', {7, 4, 7, 5, 7}},
    {'7', {7, 1, 1, 2, 2}},
    {'8', {7, 5, 7, 5, 7}},
    {'9', {7, 5, 7, 1, 7}},
    {'A', {2, 5, 7, 5, 5}},
    {'B', {6, 5, 6, 5, 6}},
    {'C', {3, 4, 4, 4, 3}},
    {'D', {6, 5, 5, 5, 6}},
    {'E', {7, 4, 6, 4, 7}},
    {'F', {7, 4, 6, 4, 4}},
    {'G', {3, 4, 5, 5, 3}},
    {'H', {5, 5, 7, 5, 5}},
    {'I', {7, 2, 2, 2, 7}},
    {'J', {1, 1, 1, 5, 2}},
    {'K', {5, 5, 6, 5, 5}},
    {'L', {4, 4, 4, 4, 7}},
    {'M', {5, 7, 7, 5, 5}},
    {'N', {5, 7, 5, 5, 5}},
    {'O', {2, 5, 5, 5, 2}},
    {'P', {7, 5, 7, 4, 4}},
    {'Q', {2, 5, 5, 5, 3}},
    {'R', {7, 5, 6, 5, 5}},
    {'S', {3, 4, 2, 1, 6}},
    {'T', {7, 2, 2, 2, 2}},
    {'U', {5, 5, 5, 5, 7}},
    {'V', {5, 5, 5, 5, 2}},
    {'W', {5, 5, 5, 7, 7}},
    {'X', {5, 5, 2, 5, 5}},
    {'Y', {5, 5, 2, 2, 2}},
    {'Z', {7, 1, 2, 4, 7}},
};

static const glyph_t *find_glyph(char c)
{
    if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    }
    for (uint32_t i = 0; i < sizeof(font_table) / sizeof(font_table[0]); i++) {
        if (font_table[i].ch == c) {
            return &font_table[i];
        }
    }
    return &font_table[0]; /* space for anything unknown */
}

static void fb_set_pixel(int x, int y)
{
    if (x < 0 || x >= OLED_WIDTH || y < 0 || y >= OLED_HEIGHT) {
        return;
    }
    uint32_t idx = (uint32_t)(x + (y / 8) * OLED_WIDTH);
    fb[idx] |= (uint8_t)(1u << (uint32_t)(y % 8));
}

void oled_draw_text(int x, int y, const char *text)
{
    if (text == NULL) {
        return;
    }
    int cx = x;
    while (*text != '\0') {
        const glyph_t *g = find_glyph(*text);
        for (int row = 0; row < 5; row++) {
            for (int col = 0; col < 3; col++) {
                int bit = (int)(g->rows[row] >> (2 - col)) & 1;
                if (bit) {
                    fb_set_pixel(cx + col, y + row);
                }
            }
        }
        cx += 4; /* 3 px glyph + 1 px spacing */
        text++;
    }
}

static int oled_cmd(const uint8_t *cmds, uint32_t len)
{
    uint8_t buf[4];
    buf[0] = 0x00u; /* control byte: command stream */
    uint32_t n = len + 1u;
    if (n > sizeof(buf)) {
        return 0;
    }
    for (uint32_t i = 0; i < len; i++) {
        buf[1u + i] = cmds[i];
    }
    return i2c_write(buf, n);
}

static int oled_probe(void)
{
    i2c_start();
    int ack = i2c_write_byte(OLED_ADDR_WRITE);
    i2c_stop();
    return ack;
}

int oled_init(void)
{
    i2c_init();
    present = 0;
    if (!oled_probe()) {
        return 0;
    }

    /* SSD1306 power-up sequence, in order (charge pump on before
     * display on). `len` is 1 or 2 command bytes. */
    static const struct { uint8_t bytes[2]; uint8_t len; } init_seq[] = {
        {{0xAE, 0x00}, 1}, /* display off                       */
        {{0xD5, 0x80}, 2}, /* clock divide                      */
        {{0xA8, 0x3F}, 2}, /* multiplex 64                      */
        {{0xD3, 0x00}, 2}, /* display offset 0                  */
        {{0x40, 0x00}, 1}, /* start line 0                      */
        {{0x8D, 0x14}, 2}, /* charge pump enable                */
        {{0x20, 0x00}, 2}, /* horizontal addressing mode        */
        {{0xA1, 0x00}, 1}, /* segment remap (typical 0.96" mod) */
        {{0xC8, 0x00}, 1}, /* COM scan direction remapped       */
        {{0xDA, 0x12}, 2}, /* COM pins hardware configuration   */
        {{0x81, 0xCF}, 2}, /* contrast                          */
        {{0xD9, 0xF1}, 2}, /* pre-charge period                 */
        {{0xDB, 0x40}, 2}, /* VCOMH deselect level              */
        {{0xA4, 0x00}, 1}, /* entire display ON from RAM        */
        {{0xA6, 0x00}, 1}, /* normal (non-inverted) display     */
        {{0xAF, 0x00}, 1}, /* display ON                        */
    };
    for (uint32_t i = 0; i < sizeof(init_seq) / sizeof(init_seq[0]); i++) {
        if (!oled_cmd(init_seq[i].bytes, init_seq[i].len)) {
            return 0;
        }
    }

    present = 1;
    oled_clear();
    oled_flush();
    return 1;
}

int oled_is_present(void)
{
    return present;
}

void oled_clear(void)
{
    memset(fb, 0, sizeof(fb));
}

void oled_flush(void)
{
    if (!present) {
        return;
    }
    /* Column window 0..127, page window 0..7. */
    uint8_t win_x[3] = {0x21, 0x00, 0x7F};
    uint8_t win_y[3] = {0x22, 0x00, 0x07};
    if (!oled_cmd(win_x, 3) || !oled_cmd(win_y, 3)) {
        return;
    }
    /* One page at a time: control byte 0x40 + 128 data bytes. */
    uint8_t chunk[1 + OLED_WIDTH];
    chunk[0] = 0x40u;
    for (int page = 0; page < OLED_HEIGHT / 8; page++) {
        memcpy(&chunk[1], &fb[page * OLED_WIDTH], OLED_WIDTH);
        (void)i2c_write(chunk, sizeof(chunk));
    }
}
