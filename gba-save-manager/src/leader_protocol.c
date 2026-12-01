#include "leader_protocol.h"
#include "link.h"
#include "save.h"

// From gb-companion/src/cartridges.h and cartridges.c
#define MBC_UNSUPPORTED         0
#define MBC_1                   1
#define MBC_2                   2
#define MBC_3                   3
#define MBC_5                   5
#define MBC_5_RUMBLE            (MBC_5 | 0x10)
#define MBC_GB_CAMERA           0x20

// cartridge_sram_table: packets are 64 << this, for SRAM size codes 2-5
static const uint8_t sram_size_shift[] = {
    1,      // 2: 8kB
    3,      // 3: 32kB
    5,      // 4: 128kB
    4,      // 5: 64kB
};

// base_size_override: packets are 1 << this, regardless of SRAM size code
#define MBC_2_PACKETS_SHIFT         3   // 512 bytes
#define MBC_GB_CAMERA_PACKETS_SHIFT 11  // 128kB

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

// Same as get_mbc_type
static uint8_t get_mbc_type(uint8_t mbc) {
    if (0x01 <= mbc && mbc <= 0x03) return MBC_1;
    if (0x05 <= mbc && mbc <= 0x06) return MBC_2;
    if (0x0F <= mbc && mbc <= 0x13) return MBC_3;
    if (0x19 <= mbc && mbc <= 0x1B) return MBC_5;
    if (0x1C <= mbc && mbc <= 0x1E) return MBC_5_RUMBLE;
    if (mbc == 0xFC) return MBC_GB_CAMERA;
    return MBC_UNSUPPORTED;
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
    uint8_t mbc_type = get_mbc_type(worker->mbc);
    if (mbc_type == MBC_UNSUPPORTED) {
        return 0;
    }
    if (mbc_type == MBC_2) {
        return LINK_PACKET_SIZE << MBC_2_PACKETS_SHIFT;
    }
    if (mbc_type == MBC_GB_CAMERA) {
        return LINK_PACKET_SIZE << MBC_GB_CAMERA_PACKETS_SHIFT;
    }
    // gb-companion reads past its table for SRAM size codes above 5, so the
    // worker's packet count is unknown then. Treat as unsupported.
    if (worker->sram_size >= 2 && worker->sram_size <= 5) {
        return (LINK_PACKET_SIZE * 64) << sram_size_shift[worker->sram_size - 2];
    }
    return 0;
}

leader_packet_t leader_transfer_packet(uint16_t number, uint8_t *data, bool leader_sends) {
    // Both send their packet number. gb-companion only checks it when it
    // receives, but a different number is an error either way.
    uint16_t worker_number = exchange(number & 0xFF);
    uint8_t last_received = exchange(number >> 8);
    worker_number |= last_received << 8;

    uint8_t checksum = 0;
    for (int i = 0; i < LINK_PACKET_SIZE; ++i) {
        if (leader_sends) {
            checksum ^= data[i];
            exchange(data[i]);
        } else {
            // Like the leader GB, send back the last received byte. The
            // worker does not use it.
            last_received = exchange(last_received);
            data[i] = last_received;
            checksum ^= last_received;
        }
    }

    // Both send the checksum of the data. gb-companion only checks it when
    // sending, but they must always be the same.
    uint8_t worker_checksum = exchange(checksum);

    if (worker_number != number) {
        return LEADER_PACKET_ERROR_NUMBER;
    }
    if (worker_checksum != checksum) {
        return LEADER_PACKET_ERROR_CHECKSUM;
    }
    return LEADER_PACKET_OK;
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
