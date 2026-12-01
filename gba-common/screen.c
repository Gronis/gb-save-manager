#include <stdbool.h>
#include <stddef.h>
#include "screen.h"
#include "iwram.h"

#define INCLUDE_BIN_DATA_DONT_USE_IN_HEADER
#include "font_bin.h"

// The font (assets/font.png) is 16x8 glyphs of 8x8 pixels, 1 bit per pixel,
// one glyph per ASCII code, plus TEXT_CHECK and TEXT_CROSS in the unused codes
// below space. Bit 7 of each byte is the leftmost pixel. Glyphs
// are left aligned in their cell, so the width of a glyph is how far right
// its widest row reaches. The space glyph is empty and gets a fixed width.
// gb-companion's text images are drawn with the same glyphs.
#define GLYPH_SIZE              8
#define GLYPH_COUNT             128
#define LETTER_SPACING          1
#define SPACE_WIDTH             3

// bin2c strips trailing 0xFF bytes, which would make the last glyphs unsafe
// to read. This also catches a font image of the wrong size.
_Static_assert(font_length == GLYPH_COUNT * GLYPH_SIZE,
               "font.png must be 128x64 pixels with 1 bit per pixel");

// Normally everything is drawn into this back buffer first, and copied to
// VRAM (the visible screen) during vertical blank. Drawing straight into VRAM
// showed lines half drawn (flicker), since clearing and drawing a line can
// take longer than a vertical blank.
static uint16_t back_buffer[SCREEN_WIDTH * SCREEN_HEIGHT]
    __attribute__((section(".ewram_bss"), aligned(4)));

// Where drawing goes: the back buffer, or VRAM when zoomed
static volatile uint16_t *target = back_buffer;

// Rows changed since they were last copied: top inclusive, bottom exclusive
static int dirty_top = SCREEN_HEIGHT;
static int dirty_bottom = 0;

static void (*idle_function)(void) = NULL;

// Rows one vertical blank (~4.9ms) has time for. DMA from EWRAM to VRAM
// takes ~8 cycles per 32-bit word, so 64 rows (7680 words) take ~3.7ms.
#define ROWS_PER_VBLANK         64

// Rows to copy when the vertical blank may already be partly over
#define ROWS_PER_LATE_COPY      32
#define LATE_COPY_LAST_LINE     200

// Inlined: the drawing functions in IWRAM can not call code in ROM directly
__attribute__((always_inline)) static inline void mark_dirty(int top, int bottom) {
    if (target != back_buffer) return;
    if (top < 0) top = 0;
    if (bottom > SCREEN_HEIGHT) bottom = SCREEN_HEIGHT;
    if (top >= bottom) return;
    if (top < dirty_top) dirty_top = top;
    if (bottom > dirty_bottom) dirty_bottom = bottom;
}

static bool is_dirty(void) {
    return dirty_top < dirty_bottom;
}

// Copy up to max_rows dirty rows, from the top, to VRAM
static void copy_rows(int max_rows) {
    if (!is_dirty()) {
        return;
    }
    int bottom = dirty_bottom;
    if (bottom - dirty_top > max_rows) {
        bottom = dirty_top + max_rows;
    }
    uint32_t offset = dirty_top * SCREEN_WIDTH;
    REG_DMA3SAD = (uint32_t)&back_buffer[offset];
    REG_DMA3DAD = (uint32_t)&VRAM[offset];
    REG_DMA3CNT = DMA_ENABLE | DMA_32BIT | ((bottom - dirty_top) * SCREEN_WIDTH / 2);
    dirty_top = bottom;
    if (!is_dirty()) {
        dirty_top = SCREEN_HEIGHT;
        dirty_bottom = 0;
    }
}

static const uint8_t *get_glyph(char c) {
    uint8_t code = (uint8_t)c;
    if (code >= GLYPH_COUNT) {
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

static void set_affine(int16_t scale) {
    // Mode 3 draws background 2 as a bitmap through its affine registers:
    // how far the bitmap moves per screen pixel, from the top left corner
    REG_BG2PA = scale;
    REG_BG2PB = 0;
    REG_BG2PC = 0;
    REG_BG2PD = scale;
    REG_BG2X = 0;
    REG_BG2Y = 0;
}

void screen_init(void) {
    set_affine(0x100);
    // Nothing of ours is shown yet, so copy the whole screen at once
    screen_fill_rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, COLOR_BACKGROUND);
    copy_rows(SCREEN_HEIGHT);
    REG_DISPCNT = MODE_3 | BG2_ON;
}

void screen_init_zoomed(void) {
    REG_DISPCNT = 0;
    target = VRAM;
    set_affine(0x80);
    screen_fill_rect(0, 0, SCREEN_ZOOMED_WIDTH, SCREEN_ZOOMED_HEIGHT, COLOR_BACKGROUND);
    REG_DISPCNT = MODE_3 | BG2_ON;
}

void screen_set_idle(void (*idle)(void)) {
    idle_function = idle;
}

static void wait_while_vcount(bool in_vblank) {
    while ((REG_VCOUNT >= SCREEN_HEIGHT) == in_vblank) {
        if (idle_function != NULL) {
            idle_function();
        }
    }
}

void screen_wait_vblank(void) {
    wait_while_vcount(true);
    wait_while_vcount(false);
    copy_rows(ROWS_PER_VBLANK);
}

void screen_flush(void) {
    while (is_dirty()) {
        screen_wait_vblank();
    }
}

void screen_present_if_vblank(void) {
    uint16_t line = REG_VCOUNT;
    if (line >= SCREEN_HEIGHT && line < LATE_COPY_LAST_LINE) {
        copy_rows(ROWS_PER_LATE_COPY);
    }
}

IWRAM_CODE void screen_fill_rect(int x, int y, int width, int height, uint16_t color) {
    int left = x < 0 ? 0 : x;
    int top = y < 0 ? 0 : y;
    int right = x + width > SCREEN_WIDTH ? SCREEN_WIDTH : x + width;
    int bottom = y + height > SCREEN_HEIGHT ? SCREEN_HEIGHT : y + height;
    if (left >= right || top >= bottom) {
        return;
    }
    for (int py = top; py < bottom; ++py) {
        volatile uint16_t *row = &target[py * SCREEN_WIDTH];
        for (int px = left; px < right; ++px) {
            row[px] = color;
        }
    }
    mark_dirty(top, bottom);
}

IWRAM_CODE void screen_draw_bits(int x, int y, const uint8_t rows[8], uint16_t color) {
    for (int row = 0; row < 8; ++row) {
        int py = y + row;
        uint8_t bits = rows[row];
        for (int px = x; bits != 0; ++px, bits <<= 1) {
            if ((bits & 0x80) && px >= 0 && px < SCREEN_WIDTH &&
                py >= 0 && py < SCREEN_HEIGHT) {
                target[py * SCREEN_WIDTH + px] = color;
            }
        }
    }
    mark_dirty(y, y + 8);
}

int screen_draw_text(int x, int y, const char *text, uint16_t color) {
    for (; *text != 0; ++text) {
        const uint8_t *glyph = get_glyph(*text);
        screen_draw_bits(x, y, glyph, color);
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
