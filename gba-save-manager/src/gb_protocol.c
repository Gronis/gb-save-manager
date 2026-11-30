#include "gb_protocol.h"
#include "gb_link.h"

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

gb_header_t gb_leader_header(uint8_t transfer_mode) {
    return (gb_header_t) {
        .device_mode = GB_DEVICE_MODE_AGB,
        .transfer_mode = transfer_mode,
        .mbc = 0x1B,        // MBC5 + RAM + BATTERY
        .rom_size = 0x00,   // 32kB
        .sram_size = 0x04,  // 128kB
    };
}

bool gb_sync(uint32_t attempts) {
    for (uint32_t i = 0; i < attempts; ++i) {
        if (gb_link_exchange((uint8_t)~GB_LINK_MAGIC_BYTE_SYNC) == GB_LINK_MAGIC_BYTE_SYNC) {
            return true;
        }
    }
    return false;
}

gb_header_t gb_exchange_header(const gb_header_t *leader) {
    gb_header_t worker;
    worker.device_mode = gb_link_exchange(leader->device_mode);
    worker.transfer_mode = gb_link_exchange(leader->transfer_mode);
    worker.mbc = gb_link_exchange(leader->mbc);
    worker.rom_size = gb_link_exchange(leader->rom_size);
    worker.sram_size = gb_link_exchange(leader->sram_size);
    return worker;
}

uint16_t gb_packet_count(const gb_header_t *worker) {
    uint8_t mbc_type = get_mbc_type(worker->mbc);
    if (mbc_type == MBC_UNSUPPORTED) {
        return 0;
    }
    if (mbc_type == MBC_2) {
        return 1 << MBC_2_PACKETS_SHIFT;
    }
    if (mbc_type == MBC_GB_CAMERA) {
        return 1 << MBC_GB_CAMERA_PACKETS_SHIFT;
    }
    // gb-companion reads past its table for SRAM size codes above 5, so the
    // worker's packet count is unknown then. Treat as unsupported.
    if (worker->sram_size >= 2 && worker->sram_size <= 5) {
        return 64 << sram_size_shift[worker->sram_size - 2];
    }
    return 0;
}

gb_packet_result_t gb_transfer_packet(uint16_t number, uint8_t *data, bool leader_sends) {
    // Both send their packet number. gb-companion only checks it when it
    // receives, but a different number is an error either way.
    uint16_t worker_number = gb_link_exchange(number & 0xFF);
    uint8_t last_received = gb_link_exchange(number >> 8);
    worker_number |= last_received << 8;

    uint8_t checksum = 0;
    for (int i = 0; i < GB_PACKET_SIZE; ++i) {
        if (leader_sends) {
            checksum ^= data[i];
            gb_link_exchange(data[i]);
        } else {
            // Like the leader GB, send back the last received byte. The
            // worker does not use it.
            last_received = gb_link_exchange(last_received);
            data[i] = last_received;
            checksum ^= last_received;
        }
    }

    // Both send the checksum of the data. gb-companion only checks it when
    // sending, but they must always be the same.
    uint8_t worker_checksum = gb_link_exchange(checksum);

    if (worker_number != number) {
        return GB_PACKET_ERROR_NUMBER;
    }
    if (worker_checksum != checksum) {
        return GB_PACKET_ERROR_CHECKSUM;
    }
    return GB_PACKET_OK;
}
