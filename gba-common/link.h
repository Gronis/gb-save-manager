#ifndef GBA_LINK_H
#define GBA_LINK_H

// Link port in normal mode (256kHz), over a GBC link cable. The leader
// drives the clock; the worker loads a byte and the leader's next byte
// exchanges it.

#include <stdbool.h>
#include <stdint.h>
#include "iwram.h"

// Leader: exchange bits (8 or 32) of data, at least gap timer ticks (see
// timer.h) after the previous exchange ended, calling idle() while it waits.
// Returns what the worker sent. In IWRAM, so the shared link_transfer_packet
// can call it.
IWRAM_CODE uint32_t link_exchange(uint32_t data, int bits, uint16_t gap);

// Leader: wait until gap ticks after the last exchange ended, calling idle()
void link_wait(uint16_t gap);

// Worker: set up the link port for 8-bit exchanges with the leader's clock.
// While nothing is loaded, the worker sends 1s (FFh).
IWRAM_CODE void link_worker_init(void);

// Worker: load the byte for the next exchange
IWRAM_CODE void link_send(uint8_t byte);

// Worker: true once the loaded byte was exchanged
IWRAM_CODE bool link_done(void);

// Worker: byte received by the last exchange
IWRAM_CODE uint8_t link_received(void);

// Worker: wait until the loaded byte was exchanged, and get the leader's
// byte. Returns false if the leader sent nothing for ~2s.
IWRAM_CODE bool link_receive(uint8_t *byte);

#endif // GBA_LINK_H
