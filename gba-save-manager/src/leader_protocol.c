#include "leader_protocol.h"
#include "link.h"
#include "save.h"
#include "gb_cartridge.h"

static uint16_t gap = LEADER_GAP_DEFAULT;

void leader_set_gap(uint16_t ticks) {
    gap = ticks;
}

uint16_t leader_gap(void) {
    return gap;
}

static uint8_t exchange(uint8_t data) {
    return link_exchange(data, 8, gap);
}

static leader_probe_t probe_of(uint8_t reply) {
    if (reply == LINK_MAGIC_BYTE_NO_CARTRIDGE) {
        return LEADER_NO_CARTRIDGE;
    }
    if (reply == LINK_MAGIC_BYTE_SYNC || reply == (uint8_t)~LINK_MAGIC_BYTE_SYNC) {
        return LEADER_CARTRIDGE;
    }
    return LEADER_NO_ANSWER;
}

// gb-companion answers once per screen update when it has no cartridge, so its
// answer can be in any of the bytes. That answer counts over an echo of AAh.
leader_probe_t leader_probe(uint8_t *reply) {
    leader_probe_t state = LEADER_NO_ANSWER;
    for (int i = 0; i < LEADER_PROBE_BYTES; ++i) {
        uint8_t byte = link_exchange(LINK_MAGIC_BYTE_SYNC, 8, LEADER_GAP_DEFAULT);
        leader_probe_t byte_state = probe_of(byte);
        bool counts = byte_state == LEADER_NO_CARTRIDGE || state == LEADER_NO_ANSWER;
        if (i == 0 || (counts && byte_state != state)) {
            *reply = byte;
        }
        if (counts) {
            state = byte_state;
        }
    }
    return state;
}

link_header_t leader_header(uint8_t transfer_mode) {
    return (link_header_t) {
        .device_mode = LINK_DEVICE_MODE_AGB,
        .transfer_mode = transfer_mode,
        .mbc = 0x1B,        // MBC5 + RAM + BATTERY
        .rom_size = 0x00,   // 32kB
        .sram_size = 0x04,  // 128kB
    };
}

bool leader_sync(uint32_t attempts) {
    for (uint32_t i = 0; i < attempts; ++i) {
        if (exchange((uint8_t)~LINK_MAGIC_BYTE_SYNC) == LINK_MAGIC_BYTE_SYNC) {
            return true;
        }
    }
    return false;
}

link_header_t leader_exchange_header(const link_header_t *leader) {
    link_header_t worker;
    worker.device_mode = exchange(leader->device_mode);
    worker.transfer_mode = exchange(leader->transfer_mode);
    worker.mbc = exchange(leader->mbc);
    worker.rom_size = exchange(leader->rom_size);
    worker.sram_size = exchange(leader->sram_size);
    return worker;
}

bool leader_is_gba_cartridge(const link_header_t *worker) {
    return worker->mbc == LINK_MBC_GBA_CARTRIDGE;
}

uint32_t leader_save_size(const link_header_t *worker) {
    if (leader_is_gba_cartridge(worker)) {
        return save_size(worker->sram_size);
    }
    return gb_cartridge_save_packets(worker->mbc, worker->sram_size) * LINK_PACKET_SIZE;
}

bool leader_poll(uint8_t tag, uint32_t attempts, uint8_t *value) {
    for (uint32_t i = 0; i < attempts; ++i) {
        uint8_t reply = exchange(LINK_POLL_BYTE);
        if ((reply & LINK_TAG_MASK) == tag) {
            *value = reply & ~LINK_TAG_MASK;
            return true;
        }
    }
    return false;
}
