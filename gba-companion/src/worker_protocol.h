#ifndef WORKER_PROTOCOL_H
#define WORKER_PROTOCOL_H

// Worker side of the protocol in link_protocol.h: the worker path of
// gb-companion/src/transfer.c, so the leader talks to both companions the
// same way. Uses only link.h, so it can be tested on a computer against the
// leader side (gba-save-manager/test/test_gba_protocol.c).

#include <stdbool.h>
#include <stdint.h>
#include "iwram.h"
#include "link_protocol.h"

typedef enum {
    WORKER_OK,
    WORKER_ERROR_TIMEOUT,       // Leader stopped sending
    WORKER_ERROR_NUMBER,        // Leader is at another packet
    WORKER_ERROR_CHECKSUM,      // Data was not the same on both sides
} worker_result_t;

// Byte to answer with while idle: like send_detect_link_cable_packet and
// wait_for_other_device, AAh with a cartridge and C3h without
uint8_t worker_idle_answer(bool has_cartridge);

// True if a byte received while idle starts a transfer: 55h from the leader,
// like in wait_for_other_device
bool worker_is_sync(uint8_t received, bool has_cartridge);

// Exchange headers, like send_recv_header. Call right after the sync byte.
// Returns false if the leader stopped sending.
bool worker_exchange_header(const link_header_t *own, link_header_t *leader);

// Answer the leader's polls with value until one is exchanged (see
// link_protocol.h). Returns false if the leader stopped sending.
bool worker_answer_poll(uint8_t value);

// Exchange the packets of a save of size bytes (a multiple of
// LINK_PACKET_SIZE), like ram_fn_perform_transfer: received when restoring,
// sent when backing up. progress is called with the number of packets done
// before each packet but the first, and after the last, while the next byte
// waits for the leader.
IWRAM_CODE worker_result_t worker_transfer(uint8_t *data, uint32_t size, bool receiving,
                                           void (*progress)(uint32_t done, uint32_t total));

#endif // WORKER_PROTOCOL_H
