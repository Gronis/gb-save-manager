#ifndef GB_LINK_H
#define GB_LINK_H

#include <stdbool.h>
#include <stdint.h>

// Link with gb-companion running on the other GBA in GB mode. This GBA is the
// leader and drives the clock, like the leader GB does in the GB version.
// The protocol is defined by gb-companion/src/transfer.c.

// Same as LINK_CABLE_MAGIC_BYTE_SYNC in gb-companion/src/transfer.h
#define GB_LINK_MAGIC_BYTE_SYNC     0xAA
// Same as LINK_CABLE_MAGIC_BYTE_NO_CARTRIDGE in gb-companion/src/transfer.h
#define GB_LINK_MAGIC_BYTE_NO_CARTRIDGE 0xC3

// Default time between two bytes, in timer ticks of ~61us. gb-companion
// needs this time to handle a byte and get ready for the next one. 16 ticks
// is ~1ms, about the same as a byte takes between two GBs (8kHz clock).
#define GB_LINK_GAP_DEFAULT         16
#define GB_LINK_GAP_MIN             1
#define GB_LINK_GAP_MAX             255

// Exchange one byte in normal mode (8-bit, 256kHz, internal clock)
uint8_t gb_link_transfer(uint8_t data);

// Exchange one byte, at least the current gap after the previous one
uint8_t gb_link_exchange(uint8_t data);

// Function called over and over while gb_link_exchange waits between bytes,
// e.g. to update the screen. NULL for none. It may make the wait longer.
void gb_link_set_idle(void (*idle)(void));

// Set the time between bytes for gb_link_exchange, in timer ticks (~61us)
void gb_link_set_gap(uint16_t ticks);
uint16_t gb_link_gap(void);

// What the reply to a probe says about gb-companion
typedef enum {
    GB_LINK_NO_ANSWER,
    GB_LINK_NO_CARTRIDGE,       // Running, but without cartridge
    GB_LINK_CARTRIDGE,          // Has a cartridge, waits for the leader
} gb_link_state_t;

// Bytes sent by gb_link_probe. A BIOS that waits for multiboot counts the bits
// of 32-bit words, and other counts would get it out of step with the
// multiboot probes (seen on hardware as replies like 807Fh). The bytes must
// still be separate with a gap between them: gb-companion needs time to get
// ready for the next byte, and when it starts counting in the middle of
// AAAAAAAAh it gets 55h, its signal to start a transfer.
#define GB_LINK_PROBE_BYTES         4

// Send the link detection byte, like the leader GB does while idle, but
// GB_LINK_PROBE_BYTES times with the default gap between them (~3ms).
// gb-companion answers LINK_CABLE_MAGIC_BYTE_NO_CARTRIDGE while it has no
// cartridge, about once per screen update. With a cartridge it echoes the last
// byte it received. The reply is stored in reply, for showing on screen when
// debugging. Call at most once per frame, so gb-companion is ready for the
// first byte.
gb_link_state_t gb_link_probe(uint8_t *reply);

#endif // GB_LINK_H
