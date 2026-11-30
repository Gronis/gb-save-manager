#include "screen.h"

#define INCLUDE_BIN_DATA_DONT_USE_IN_HEADER
#include "font_bin.h"

// The font (assets/font.png) is 16x8 glyphs of 8x8 pixels, 1 bit per pixel,
// one glyph per ASCII code. Bit 7 of each byte is the leftmost pixel. Glyphs
// are left aligned in their cell, so the width of a glyph is how far right
// its widest row reaches. The space glyph is empty and gets a fixed width.
#define GLYPH_SIZE              8
#define GLYPH_COUNT             128
#define LETTER_SPACING          1
#define SPACE_WIDTH             3

// bin2c strips trailing 0xFF bytes, which would make the last glyphs unsafe
// to read. This also catches a font image of the wrong size.
_Static_assert(font_length == GLYPH_COUNT * GLYPH_SIZE,
               "font.png must be 128x64 pixels with 1 bit per pixel");

static const uint8_t *get_glyph(char c) {
    uint8_t code = (uint8_t)c;
    if (code < ' ' || code >= GLYPH_COUNT) {
        code = '?';
    }
    return &font[code * GLYPH_SIZE];
}

static int get_glyph_width(const uint8_t *glyph) {
    uint8_t columns = 0;
    for (int y = 0; y < GLYPH_SIZE; ++y) {
        columns |= glyph[y];
    }
    int width = 0;
    for (; columns != 0; columns <<= 1) {
        width++;
    }
    return width == 0 ? SPACE_WIDTH : width;
}

void screen_init(void) {
    // Mode 3 draws background 2 as a bitmap through its affine registers.
    // Set them to identity so one VRAM pixel is one screen pixel.
    REG_BG2PA = 0x100;
    REG_BG2PB = 0;
    REG_BG2PC = 0;
    REG_BG2PD = 0x100;
    REG_BG2X = 0;
    REG_BG2Y = 0;
    screen_fill_rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, COLOR_BACKGROUND);
    REG_DISPCNT = MODE_3 | BG2_ON;
}

void screen_wait_vblank(void) {
    while (REG_VCOUNT >= SCREEN_HEIGHT);
    while (REG_VCOUNT < SCREEN_HEIGHT);
}

void screen_fill_rect(int x, int y, int width, int height, uint16_t color) {
    for (int py = y; py < y + height; ++py) {
        for (int px = x; px < x + width; ++px) {
            if (px >= 0 && px < SCREEN_WIDTH && py >= 0 && py < SCREEN_HEIGHT) {
                VRAM[py * SCREEN_WIDTH + px] = color;
            }
        }
    }
}

int screen_draw_text(int x, int y, const char *text, uint16_t color) {
    for (; *text != 0; ++text) {
        const uint8_t *glyph = get_glyph(*text);
        for (int gy = 0; gy < GLYPH_SIZE; ++gy) {
            int py = y + gy;
            uint8_t row = glyph[gy];
            for (int px = x; row != 0; ++px, row <<= 1) {
                if ((row & 0x80) && px >= 0 && px < SCREEN_WIDTH &&
                    py >= 0 && py < SCREEN_HEIGHT) {
                    VRAM[py * SCREEN_WIDTH + px] = color;
                }
            }
        }
        x += get_glyph_width(glyph) + LETTER_SPACING;
    }
    return x;
}

int screen_draw_hex(int x, int y, uint32_t value, int digits, uint16_t color) {
    char text[9];
    if (digits < 1) digits = 1;
    if (digits > 8) digits = 8;
    for (int i = digits - 1; i >= 0; --i, value >>= 4) {
        text[i] = "0123456789ABCDEF"[value & 0xF];
    }
    text[digits] = 0;
    return screen_draw_text(x, y, text, color);
}

int screen_draw_dec(int x, int y, uint32_t value, uint16_t color) {
    char text[11];
    int i = sizeof(text) - 1;
    text[i] = 0;
    do {
        text[--i] = '0' + value % 10;
        value /= 10;
    } while (value != 0);
    return screen_draw_text(x, y, &text[i], color);
}

int screen_text_width(const char *text) {
    int width = 0;
    for (; *text != 0; ++text) {
        width += get_glyph_width(get_glyph(*text)) + LETTER_SPACING;
    }
    // No spacing after the last character
    return width == 0 ? 0 : width - LETTER_SPACING;
}
