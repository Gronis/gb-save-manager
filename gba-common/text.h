#ifndef GBA_TEXT_H
#define GBA_TEXT_H

// Numbers as text, to draw (screen_draw_text) or measure first. Each writes a
// terminated string at text and returns where it ends, so texts can follow
// each other: text_copy(text_size(text, size), " file").

#include <stdint.h>

// Space a text needs, with its terminating 0
#define TEXT_DEC_LENGTH         11      // "4294967295"
#define TEXT_HEX_LENGTH         9       // "FFFFFFFF"
#define TEXT_SIZE_LENGTH        11      // "4194303 kB"

// value in decimal
char *text_dec(char *text, uint32_t value);

// value in hex, with the given number of digits (1-8)
char *text_hex(char *text, uint32_t value, int digits);

// A size in bytes: "8 kB" from 1kB on, else "512 B"
char *text_size(char *text, uint32_t size);

// Copy other to text
char *text_copy(char *text, const char *other);

#endif // GBA_TEXT_H
