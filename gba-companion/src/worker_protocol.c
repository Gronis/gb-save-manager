#include "worker_protocol.h"
#include "link.h"

uint8_t worker_idle_answer(bool has_cartridge) {
    return has_cartridge ? LINK_MAGIC_BYTE_SYNC : LINK_MAGIC_BYTE_NO_CARTRIDGE;
}

bool worker_is_sync(uint8_t received, bool has_cartridge) {
    return has_cartridge && received == (uint8_t)~LINK_MAGIC_BYTE_SYNC;
}

static bool exchange(uint8_t send, uint8_t *received) {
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

