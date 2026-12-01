#ifndef GBA_SCREEN_H
#define GBA_SCREEN_H

// Bitmap screen (mode 3) with the font of gb-companion's text images, for the
// leader and gba-companion

#include <stdint.h>
#include "hardware.h"
#include "iwram.h"

// Same look as gb-companion: black text on white
#define COLOR_BACKGROUND        RGB5(31, 31, 31)
#define COLOR_TEXT              RGB5( 0,  0,  0)
#define COLOR_TEXT_DISABLED     RGB5(18, 18, 18)

#define LINE_HEIGHT             10

// Check mark and cross, same as in gb-companion. Put them in strings like
// "Cartridge: " TEXT_CHECK, as separate string literals.
#define TEXT_CHECK              "\x01"
#define TEXT_CROSS              "\x02"

// Set up a 240x160 bitmap screen and clear it. Drawing goes to a back
// buffer, and changed rows become visible when they are copied to the screen
// during vertical blank (by screen_wait_vblank, screen_flush and
// screen_present_if_vblank).
void screen_init(void);

// Or: show the top left SCREEN_ZOOMED_WIDTH x SCREEN_ZOOMED_HEIGHT pixels
// zoomed in 2x with the affine registers, like gba-switch2gbc shows
// gb-companion. Drawing goes straight to the screen, so it never has to wait
// for a vertical blank: gba-companion draws between bytes of a transfer.
#define SCREEN_ZOOMED_WIDTH     (SCREEN_WIDTH / 2)
#define SCREEN_ZOOMED_HEIGHT    (SCREEN_HEIGHT / 2)
void screen_init_zoomed(void);

// Function called over and over while waiting for a vertical blank. NULL for
// none.
void screen_set_idle(void (*idle)(void));

// Wait until the start of the next vertical blank, and copy changed rows
// (as many as there is time for)
void screen_wait_vblank(void);

// Wait until all changed rows are visible. Takes up to 3 frames.
void screen_flush(void);

// Copy some changed rows if in vertical blank right now, without waiting.
// For loops that must not wait for the screen.
void screen_present_if_vblank(void);

IWRAM_CODE void screen_fill_rect(int x, int y, int width, int height, uint16_t color);

// Draw 8x8 pixels, one byte per row, bit 7 leftmost. Only set bits are drawn.
IWRAM_CODE void screen_draw_bits(int x, int y, const uint8_t rows[8], uint16_t color);

// Draw text with the variable width font. Returns the x position after the
// last character. Pixels outside the screen are skipped.
int screen_draw_text(int x, int y, const char *text, uint16_t color);

// Draw value as hex with the given number of digits (1-8). Returns the x
// position after the last digit.
int screen_draw_hex(int x, int y, uint32_t value, int digits, uint16_t color);

// Draw value as a decimal number. Returns the x position after the last digit.
int screen_draw_dec(int x, int y, uint32_t value, uint16_t color);

// Width in pixels that screen_draw_text would use for text
int screen_text_width(const char *text);

#endif // GBA_SCREEN_H
