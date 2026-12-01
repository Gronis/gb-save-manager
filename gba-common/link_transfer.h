#ifndef GBA_LINK_TRANSFER_H
#define GBA_LINK_TRANSFER_H

// The packets of the protocol (common/link_protocol.h), for either side: the
// leader (gba-save-manager) and gba-companion use the same function, like
// gb-companion's ram_fn_perform_transfer does for both of its roles.

#include <stdbool.h>
#include <stdint.h>
#include "iwram.h"
#include "link_protocol.h"

// How one side takes part in a transfer
typedef struct {
    // The leader clocks each byte, gap ticks (see timer.h) after the last
    // one. The worker waits for the leader's clock, ~2s at most.
    bool is_leader;
    uint16_t gap;
    // Data is received, or sent
    bool receiving;
    // Worker only: called with the packet number while the first byte of
    // each packet waits for the leader, or NULL. The worker draws its
    // progress here: between packets it has only the leader's gap, and
    // within a packet no time at all. Not idle(), which runs whenever there
    // is time to wait.
    void (*waiting)(uint16_t number);
} link_transfer_t;

typedef enum {
    LINK_PACKET_OK,
    LINK_PACKET_ERROR_TIMEOUT,      // Worker only: the leader stopped sending
    LINK_PACKET_ERROR_NUMBER,       // The other side is at another packet
    LINK_PACKET_ERROR_CHECKSUM,     // Data was not the same on both sides
} link_packet_t;

// Exchange packet number, like one iteration of ram_fn_perform_transfer in
// gb-companion: data is LINK_PACKET_SIZE bytes. gb-companion checks the
// packet number only when receiving and the checksum only when sending. Both
// are checked here, on both sides.
IWRAM_CODE link_packet_t link_transfer_packet(const link_transfer_t *transfer, uint16_t number,
                                              uint8_t *data);

#endif // GBA_LINK_TRANSFER_H
