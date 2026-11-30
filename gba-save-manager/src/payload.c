// Multiboot images sent to the second GBA. They are built by other projects in
// this repo and padded to a multiple of 16 bytes by the Makefile.

#include <stdint.h>
#include "gb_companion_mb_bin.h"

// Multiboot reads the image in 16 and 32-bit units, so it must be word
// aligned. The attribute on this declaration applies to the definition below.
extern const uint8_t gb_companion_mb[gb_companion_mb_length] __attribute__((aligned(4)));

#define INCLUDE_BIN_DATA_DONT_USE_IN_HEADER
#include "gb_companion_mb_bin.h"

// bin2c strips trailing FFh bytes. Zero padding survives that, but an image
// ending with FFh bytes at a multiple of 16 would not.
_Static_assert(gb_companion_mb_length % 16 == 0,
               "gb-companion_mb image must be padded to a multiple of 16 bytes");
