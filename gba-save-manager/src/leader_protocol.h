#ifndef LEADER_PROTOCOL_H
#define LEADER_PROTOCOL_H

// Leader side of the protocol in link_protocol.h, spoken with gb-companion
// and gba-companion. Each function mirrors the leader path of
// gb-companion/src/transfer.c, so the two can be compared side by side. Uses
// link_exchange for every byte, so it can be tested on a computer against the
// worker sides (see test/).

#include <stdbool.h>
#include <stdint.h>
#include "link_protocol.h"

// Time between two bytes, in timer ticks of ~61us. gb-companion needs this
// time to handle a byte and get ready for the next one. 16 ticks is ~1ms,
// about the same as a byte takes between two GBs (8kHz clock).
#define LEADER_GAP_DEFAULT          16
// gba-companion handles a byte in a few us, during packets
#define LEADER_GAP_GBA_CARTRIDGE    1
#define LEADER_GAP_MIN              1
#define LEADER_GAP_MAX              255

void leader_set_gap(uint16_t ticks);
uint16_t leader_gap(void);

// What a probe tells about the companion on the 2nd GBA
typedef enum {
    LEADER_NO_ANSWER,
    LEADER_NO_CARTRIDGE,        // Running, but without cartridge
    LEADER_CARTRIDGE,           // Has a cartridge, waits for the leader
} leader_probe_t;

// Bytes sent by leader_probe. A BIOS that waits for multiboot counts the bits
// of 32-bit words, and other counts would get it out of step with the
// multiboot probes (seen on hardware as replies like 807Fh). The bytes must
// still be separate with a gap between them: gb-companion needs time to get
// ready for the next byte, and when it starts counting in the middle of
// AAAAAAAAh it gets 55h, its signal to start a transfer.
#define LEADER_PROBE_BYTES          4

// Send the link detection byte, like the leader GB does while idle, but
// LEADER_PROBE_BYTES times with LEADER_GAP_DEFAULT between them (~3ms).
// A companion answers LINK_MAGIC_BYTE_NO_CARTRIDGE while it has no
// cartridge (gb-companion about once per screen update). With a cartridge it
// answers AAh or 55h. The reply is stored in reply, for showing on screen
// when debugging. Call at most once per frame, so gb-companion is ready for
// the first byte.
leader_probe_t leader_probe(uint8_t *reply);

typedef enum {
    LEADER_PACKET_OK,
    LEADER_PACKET_ERROR_NUMBER,     // Worker is at another packet
    LEADER_PACKET_ERROR_CHECKSUM,   // Data was not the same on both sides
} leader_packet_t;

// Header to send. Same as the leader GB, whose cartridge is gb-save-manager
// (MBC5, 128kB SRAM). The worker only uses transfer_mode.
link_header_t leader_header(uint8_t transfer_mode);

// Send 55h until the worker replies AAh, like wait_for_other_device.
// Returns false if it did not reply within the given number of attempts.
bool leader_sync(uint32_t attempts);

// Exchange headers, like send_recv_header
link_header_t leader_exchange_header(const link_header_t *leader);

// True if the worker is gba-companion, with a GBA cartridge
bool leader_is_gba_cartridge(const link_header_t *worker);

// Size of the worker's save, a multiple of LINK_PACKET_SIZE: like
// ram_fn_get_number_of_pkts_sram for GB cartridges, from the save type for
// GBA cartridges. 0 for no save or unsupported cartridges.
uint32_t leader_save_size(const link_header_t *worker);

// Exchange one packet, like one iteration of ram_fn_perform_transfer: packet
// number, LINK_PACKET_SIZE data bytes and checksum. When restoring the leader
// sends data; when backing up it receives into data.
leader_packet_t leader_transfer_packet(uint16_t number, uint8_t *data, bool leader_sends);

// GBA cartridges only: send LINK_POLL_BYTE until the worker answers with tag
// (LINK_PREPARED or LINK_DONE) in the high nibble, at most attempts times.
// Gets the low nibble. Returns false if it never did.
bool leader_poll(uint8_t tag, uint32_t attempts, uint8_t *value);

#endif // LEADER_PROTOCOL_H
