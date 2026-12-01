// The companions sent to the second GBA by multiboot. Their images are built
// by other projects in this repo and padded to a multiple of 16 bytes by the
// Makefile.

#include <stddef.h>
#include <stdint.h>
#include "companion.h"
#include "gb_companion_mb_bin.h"
#include "gba_companion_mb_bin.h"

// Multiboot reads the image in 16 and 32-bit units, so it must be word
// aligned. The attribute on this declaration applies to the definition below.
extern const uint8_t gb_companion_mb[gb_companion_mb_length] __attribute__((aligned(4)));
extern const uint8_t gba_companion_mb[gba_companion_mb_length] __attribute__((aligned(4)));

#define INCLUDE_BIN_DATA_DONT_USE_IN_HEADER
#include "gb_companion_mb_bin.h"
#include "gba_companion_mb_bin.h"

// bin2c strips trailing FFh bytes. Zero padding survives that, but an image
// ending with FFh bytes at a multiple of 16 would not.
_Static_assert(gb_companion_mb_length % 16 == 0,
               "gb-companion_mb image must be padded to a multiple of 16 bytes");
_Static_assert(gba_companion_mb_length % 16 == 0,
               "gba-companion_mb image must be padded to a multiple of 16 bytes");

// gb-companion is silent until the GB/GBC switch in the cartridge slot of the
// 2nd GBA is pressed (see save_mode.c), so it asks for the cartridge right
// after it was sent. The cartridge can only go in after it started, since
// with a GB cartridge in the 2nd GBA boots in GBC mode.
const companion_t gb_companion = {
    .title = "GB / GBC cartridge",
    .connect_text = { "Connect link cable, turn on", "2nd GBA without cartridge" },
    .sent_text = NULL,
    .insert_text = "Insert GB cartridge in 2nd GBA",
    .restart_text = "Remove cartridge, restart 2nd GBA",
    .image = gb_companion_mb,
    .image_length = gb_companion_mb_length,
};

// A GBA game can be in already: the BIOS of the 2nd GBA waits for multiboot
// instead of starting it when START + SELECT are held while it starts.
// gba-companion first checks the cartridge before it answers.
const companion_t gba_companion = {
    .title = "GBA cartridge",
    .connect_text = { "Insert game in 2nd GBA, turn it on", "holding START + SELECT" },
    .sent_text = "Waiting for 2nd GBA...",
    .insert_text = "Insert GBA cartridge in 2nd GBA",
    .restart_text = "Restart 2nd GBA holding START+SELECT",
    .image = gba_companion_mb,
    .image_length = gba_companion_mb_length,
};
