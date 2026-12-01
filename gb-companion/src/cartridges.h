#ifndef CARTRIDGES_H
#define CARTRIDGES_H

#include "types.h"
#include "gb_cartridge.h"

// How to reach the SRAM of each MBC type (gb_cartridge.h has its size)
typedef struct {
    uint8_t bank_enable_addr;               // (address, 8 msb)
    uint8_t bank_enable_value;
    uint8_t bank_disable_value;
    uint8_t bank_selector_addr;             // (address, 8 msb)
    uint8_t bank_data_addr_start;           // (inclusive, address, 8 msb)
    uint8_t bank_data_addr_end;             // (exclusive, address, 8 msb)
    uint8_t bank_enable_advanced_addr;
    uint8_t bank_enable_advanced_value;
    uint8_t bank_selector_bit_skip;
} cartridge_mode_t;

extern const cartridge_mode_t cartridge_mbc_1_ram_data;
extern const cartridge_mode_t cartridge_mbc_2_ram_data;
extern const cartridge_mode_t cartridge_mbc_3_and_5_ram_data;
extern const cartridge_mode_t cartridge_mbc_5_rumble_ram_data;
cartridge_mode_t* get_cartridge_mode_ptr (uint8_t mbc_type);

#endif // CARTRIDGES_H
