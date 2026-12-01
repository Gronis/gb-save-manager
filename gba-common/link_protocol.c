#include <stddef.h>
#include "link_protocol.h"
#include "link.h"

// Like send_byte and recv_byte of gb-companion, with use_internal_clock for
// the leader
ALWAYS_INLINE bool exchange(const link_transfer_t *transfer, uint8_t send, uint8_t *received) {
    if (transfer->is_leader) {
        *received = link_exchange(send, 8, transfer->gap);
        return true;
    }
    link_send(send);
    return link_receive(received);
}

IWRAM_CODE link_packet_t link_transfer_packet(const link_transfer_t *transfer, uint16_t number,
                                              uint8_t *data) {
    uint8_t received;
    if (transfer->is_leader) {
        received = link_exchange(number & 0xFF, 8, transfer->gap);
    } else {
        link_send(number & 0xFF);
        if (transfer->waiting != NULL) {
            transfer->waiting(number);
        }
        if (!link_receive(&received)) {
            return LINK_PACKET_ERROR_TIMEOUT;
        }
    }
    uint16_t other_number = received;
    if (!exchange(transfer, number >> 8, &received)) {
        return LINK_PACKET_ERROR_TIMEOUT;
    }
    other_number |= received << 8;

    uint8_t checksum = 0;
    for (int i = 0; i < LINK_PACKET_SIZE; ++i) {
        if (!exchange(transfer, transfer->receiving ? received : data[i], &received)) {
            return LINK_PACKET_ERROR_TIMEOUT;
        }
        if (transfer->receiving) {
            data[i] = received;
        }
        checksum ^= data[i];
    }

    if (!exchange(transfer, checksum, &received)) {
        return LINK_PACKET_ERROR_TIMEOUT;
    }
    if (other_number != number) {
        return LINK_PACKET_ERROR_NUMBER;
    }
    if (received != checksum) {
        return LINK_PACKET_ERROR_CHECKSUM;
    }
    return LINK_PACKET_OK;
}
