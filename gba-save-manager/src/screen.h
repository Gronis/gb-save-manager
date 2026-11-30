#ifndef SCREEN_H
#define SCREEN_H

#include <stdint.h>
#include "hardware.h"

// Same look as gb-companion: black text on white
#define COLOR_BACKGROUND        RGB5(31, 31, 31)
#define COLOR_TEXT              RGB5( 0,  0,  0)
#define COLOR_TEXT_DISABLED     RGB5(18, 18, 18)

#define LINE_HEIGHT             10

// Check mark and cross, same as in gb-companion. Put them in strings like
// "Cartridge: " TEXT_CHECK, as separate string literals.
#define TEXT_CHECK              "\x01"
#define TEXT_CROSS              "\x02"

// Set up a 240x160 bitmap screen (mode 3) and clear it
void screen_init(void);

// Drawing goes to a back buffer. Changed rows become visible when they are
// copied to the screen during vertical blank, by these functions:

// Wait until the start of the next vertical blank, and copy changed rows
// (as many as there is time for)
void screen_wait_vblank(void);

// Wait until all changed rows are visible. Takes up to 3 frames.
void screen_flush(void);

// Copy some changed rows if in vertical blank right now, without waiting.
// For loops that must not wait for the screen.
void screen_present_if_vblank(void);

void screen_fill_rect(int x, int y, int width, int height, uint16_t color);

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

#endif // SCREEN_H
