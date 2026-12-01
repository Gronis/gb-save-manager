#include "gb_cartridge.h"

#if defined(__SDCC)
// gb-companion runs this from RAM, like the rest of its transfer code
#include "area_ram.h"
#endif

// Packets of the SRAM sizes 2-5 at 0149h: 8kB, 32kB, 128kB and 64kB. A table,
// since shifting by a variable is a loop on the GB.
static const uint16_t sram_packets[] = { 128, 512, 2048, 1024 };

uint8_t gb_cartridge_mbc_type(uint8_t cartridge_type) {
    if (0x01 <= cartridge_type && cartridge_type <= 0x03) return MBC_1;
    if (0x05 <= cartridge_type && cartridge_type <= 0x06) return MBC_2;
    if (0x0F <= cartridge_type && cartridge_type <= 0x13) return MBC_3;
    if (0x19 <= cartridge_type && cartridge_type <= 0x1B) return MBC_5;
    if (0x1C <= cartridge_type && cartridge_type <= 0x1E) return MBC_5_RUMBLE;
    if (cartridge_type == 0xFC) return MBC_GB_CAMERA;
    return MBC_UNSUPPORTED;
}

uint16_t gb_cartridge_save_packets(uint8_t cartridge_type, uint8_t sram_size) {
    switch (gb_cartridge_mbc_type(cartridge_type)) {
        case MBC_UNSUPPORTED:
            return 0;
        // These two have their size whatever the header says
        case MBC_2:
            return 8;           // 512 bytes, inside the MBC
        case MBC_GB_CAMERA:
            return 2048;        // 128kB
    }
    // 0 and 1 are no SRAM and 2kB (never used with a battery)
    if (sram_size < 2 || sram_size > 5) {
        return 0;
    }
    return sram_packets[sram_size - 2];
}
