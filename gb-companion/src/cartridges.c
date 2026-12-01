
#include "cartridges.h"
#include "version.h"

// This will ensure code is put inside RAM
#include "area_ram.h"

// First gen cartridge types
const cartridge_mode_t cartridge_mbc_1_ram_data = {
    .bank_enable_addr           = 0x00, // (address, 8 msb)
    .bank_enable_value          = 0x0A,
    .bank_disable_value         = 0x00,
    .bank_selector_addr         = 0x40, // (address, 8 msb)
    .bank_data_addr_start       = 0xA0, // (inclusive, address, 8 msb)
    .bank_data_addr_end         = 0xC0, // (exclusive, address, 8 msb)
    .bank_enable_advanced_addr  = 0x60,
    .bank_enable_advanced_value = 0x01,
    .bank_selector_bit_skip     = 0xFF,
};

// Mostly the same as MBC_1 except no advanced mode, just set enable again
const cartridge_mode_t cartridge_mbc_2_ram_data = {
    .bank_enable_addr           = 0x00, // (address, 8 msb)
    .bank_enable_value          = 0x0A,
    .bank_disable_value         = 0x00,
    .bank_selector_addr         = 0x90, // <- write to dummy address
    .bank_data_addr_start       = 0xA0, // (inclusive, address, 8 msb)
    .bank_data_addr_end         = 0xA2, // (exclusive, address, 8 msb)
    .bank_enable_advanced_addr  = 0x00, // <- same as enable RAM mode
    .bank_enable_advanced_value = 0x0A,
    .bank_selector_bit_skip     = 0xFF,
};

// Mostly the same as MBC_1 except no advanced mode, just set enable again.
// The GB Camera works the same way.
const cartridge_mode_t cartridge_mbc_3_and_5_ram_data = {
    .bank_enable_addr           = 0x00, // (address, 8 msb)
    .bank_enable_value          = 0x0A,
    .bank_disable_value         = 0x00,
    .bank_selector_addr         = 0x40, // (address, 8 msb)
    .bank_data_addr_start       = 0xA0, // (inclusive, address, 8 msb)
    .bank_data_addr_end         = 0xC0, // (exclusive, address, 8 msb)
    .bank_enable_advanced_addr  = 0x00, // <- same as enable RAM mode
    .bank_enable_advanced_value = 0x0A,
    .bank_selector_bit_skip     = 0xFF,
};

// MBC_5 with rumble data uses bank selector register bit 3 (%0000_1000)
// to enable or disable the rumble motor. If we reach this bank number,
// we need to multiply by 2, skipping this bit entirely.
const cartridge_mode_t cartridge_mbc_5_rumble_ram_data = {
    .bank_enable_addr           = 0x00, // (address, 8 msb)
    .bank_enable_value          = 0x0A,
    .bank_disable_value         = 0x00,
    .bank_selector_addr         = 0x40, // (address, 8 msb)
    .bank_data_addr_start       = 0xA0, // (inclusive, address, 8 msb)
    .bank_data_addr_end         = 0xC0, // (exclusive, address, 8 msb)
    .bank_enable_advanced_addr  = 0x00, // <- same as enable RAM mode
    .bank_enable_advanced_value = 0x0A,
    .bank_selector_bit_skip     = 0x08, // <- bit 3 (%0000_1000) controls motor
};

cartridge_mode_t* get_cartridge_mode_ptr (uint8_t mbc_type) {
    const cartridge_mode_t* ram_data = (
        mbc_type == MBC_1?          &cartridge_mbc_1_ram_data :
        mbc_type == MBC_2?          &cartridge_mbc_2_ram_data :
        mbc_type == MBC_3?          &cartridge_mbc_3_and_5_ram_data :
        mbc_type == MBC_5?          &cartridge_mbc_3_and_5_ram_data :
        mbc_type == MBC_5_RUMBLE?   &cartridge_mbc_5_rumble_ram_data :
        mbc_type == MBC_GB_CAMERA?  &cartridge_mbc_3_and_5_ram_data :
        (cartridge_mode_t*)0x0000 // null, should never happen
    );
    // Since this rom lives in RAM it's ok to cast it to non-const
    // (we are not const strict in this codebase anyways)
    return ((cartridge_mode_t*)ram_data);
}
