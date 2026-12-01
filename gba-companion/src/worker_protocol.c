#include <stddef.h>
#include "worker_protocol.h"
#include "link.h"

uint8_t worker_idle_answer(bool has_cartridge) {
    return has_cartridge ? LINK_MAGIC_BYTE_SYNC : LINK_MAGIC_BYTE_NO_CARTRIDGE;
}

bool worker_is_sync(uint8_t received, bool has_cartridge) {
    return has_cartridge && received == (uint8_t)~LINK_MAGIC_BYTE_SYNC;
}

// Inlined: worker_transfer in IWRAM can not call code in EWRAM directly
__attribute__((always_inline)) static inline bool exchange(uint8_t send, uint8_t *received) {
    link_send(send);
    return link_receive(received);
}

bool worker_exchange_header(const link_header_t *own, link_header_t *leader) {
    return exchange(own->device_mode, &leader->device_mode) &&
           exchange(own->transfer_mode, &leader->transfer_mode) &&
           exchange(own->mbc, &leader->mbc) &&
           exchange(own->rom_size, &leader->rom_size) &&
           exchange(own->sram_size, &leader->sram_size);
}

bool worker_answer_poll(uint8_t value) {
    uint8_t received;
    return exchange(value, &received);
}

// Each byte must be loaded before the leader's next one, ~60us after the last
IWRAM_CODE worker_result_t worker_transfer(uint8_t *data, uint32_t size, bool receiving,
                                           void (*progress)(uint32_t done, uint32_t total)) {
    uint32_t packets = size / LINK_PACKET_SIZE;
    uint8_t received = 0;
    for (uint32_t packet = 0; packet < packets; ++packet) {
        // Packet number. The screen is updated while the first byte waits.
        link_send(packet & 0xFF);
        if (packet > 0 && progress != NULL) {
            progress(packet, packets);
        }
        if (!link_receive(&received)) {
            return WORKER_ERROR_TIMEOUT;
        }
        uint16_t leader_packet = received;
        if (!exchange(packet >> 8, &received)) {
            return WORKER_ERROR_TIMEOUT;
        }
        leader_packet |= received << 8;
        // Like gb-companion, only checked when receiving: the leader checks
        // it when sending
        bool same_packet = !receiving || leader_packet == packet;

        uint8_t *bytes = &data[packet * LINK_PACKET_SIZE];
        uint8_t checksum = 0;
        for (int i = 0; i < LINK_PACKET_SIZE; ++i) {
            // When receiving, send back the last received byte, like
            // send_last_byte. The leader does not use it.
            if (!exchange(receiving ? received : bytes[i], &received)) {
                return WORKER_ERROR_TIMEOUT;
            }
            if (receiving) {
                bytes[i] = received;
            }
            checksum ^= bytes[i];
        }

        // Both send the checksum of the data. Like gb-companion, only checked
        // when sending: the leader checks it when receiving.
        if (!exchange(checksum, &received)) {
            return WORKER_ERROR_TIMEOUT;
        }
        if (!same_packet) {
            return WORKER_ERROR_NUMBER;
        }
        if (!receiving && received != checksum) {
            return WORKER_ERROR_CHECKSUM;
        }
    }
    if (progress != NULL) {
        progress(packets, packets);
    }
    return WORKER_OK;
}
