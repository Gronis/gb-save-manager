#ifndef WORKER_PROTOCOL_H
#define WORKER_PROTOCOL_H

// Worker side of the protocol in link_protocol.h: the worker path of
// gb-companion/src/transfer.c, so the leader talks to both companions the
// same way. The packets are link_transfer_packet, shared with the leader.
// Uses only link.h, so it can be tested on a computer against the leader
// side (gba-save-manager/test/test_gba_protocol.c).

#include <stdbool.h>
#include <stdint.h>
#include "link_protocol.h"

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

#endif // WORKER_PROTOCOL_H
