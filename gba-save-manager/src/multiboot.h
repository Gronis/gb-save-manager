#ifndef MULTIBOOT_H
#define MULTIBOOT_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    MULTIBOOT_OK,
    MULTIBOOT_ERROR_IMAGE,          // Image size or alignment not accepted by BIOS
    MULTIBOOT_ERROR_CLIENTS,        // Unexpected reply when confirming client
    MULTIBOOT_ERROR_HEADER,         // Unexpected reply while sending header
    MULTIBOOT_ERROR_HEADER_DONE,    // Unexpected reply after header
    MULTIBOOT_ERROR_RECONFIRM,      // Unexpected reply when confirming client again
    MULTIBOOT_ERROR_PALETTE,        // Client never replied to palette data
    MULTIBOOT_ERROR_HANDSHAKE,      // Unexpected reply to handshake data
    MULTIBOOT_ERROR_TRANSFER,       // BIOS failed to send the image
} multiboot_result_t;

// The last exchange when something went wrong, for showing on screen
typedef struct {
    uint16_t sent;
    uint16_t expected;
    uint16_t received;
} multiboot_error_t;

// Look for another GBA whose BIOS waits for a multiboot image (turned on
// without a cartridge, or with Start + Select held). Sends a short burst of
// detection words over a GBC link cable in normal mode (32-bit, 256kHz).
// Takes a few milliseconds. Returns true if the other GBA replied. The last
// reply is stored in reply, for showing on screen when debugging.
bool multiboot_probe(uint16_t *reply);

// Send a multiboot image. Call right after multiboot_probe returned true.
//
// image:   Word aligned GBA image, starting with its C0h byte header.
// size:    Image size. Size after the header must be a multiple of 10h,
//          at least 100h and at most 3FF40h.
// error:   Filled in when the result is an error.
multiboot_result_t multiboot_send(const uint8_t *image, uint32_t size,
                                  multiboot_error_t *error);

#endif // MULTIBOOT_H
