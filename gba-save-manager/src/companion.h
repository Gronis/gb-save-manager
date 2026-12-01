#ifndef COMPANION_H
#define COMPANION_H

// A type of cartridge the leader backs up and restores saves of, and the
// companion it sends to the 2nd GBA for that. Both companions speak the same
// protocol (link_protocol.h) and use the same screens (save_mode.c); only
// this differs between them.

#include <stdint.h>

typedef struct {
    const char *title;
    const char *connect_text[2];    // Until the 2nd GBA answers
    const char *sent_text;          // Companion just sent. NULL: insert_text
    const char *insert_text;        // Companion runs without cartridge
    const char *restart_text;       // Companion stopped answering

    // Multiboot image of the companion
    const uint8_t *image;
    uint32_t image_length;
} companion_t;

extern const companion_t gb_companion;
extern const companion_t gba_companion;

#endif // COMPANION_H
