#ifndef GB_LINK_H
#define GB_LINK_H

#include <stdbool.h>
#include <stdint.h>

// Link with gb-companion running on the other GBA in GB mode. This GBA is the
// leader and drives the clock, like the leader GB does in the GB version.
// The protocol is defined by gb-companion/src/transfer.c.

// Same as LINK_CABLE_MAGIC_BYTE_SYNC in gb-companion/src/transfer.h
#define GB_LINK_MAGIC_BYTE_SYNC     0xAA

// Exchange one byte in normal mode (8-bit, 256kHz, internal clock)
uint8_t gb_link_transfer(uint8_t data);

// Send the link detection byte, like the leader GB does while idle.
// gb-companion only answers once a cartridge is inserted, by echoing the last
// byte it received. Returns true if it answered. The reply is stored in reply,
// for showing on screen when debugging. Call at most once per frame, so
// gb-companion is ready for each byte before it is sent.
bool gb_link_probe(uint8_t *reply);

#endif // GB_LINK_H
