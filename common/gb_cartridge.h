#ifndef COMMON_GB_CARTRIDGE_H
#define COMMON_GB_CARTRIDGE_H

// What the header of a GB cartridge says about its save: the cartridge type
// at 0147h and the SRAM size at 0149h. gb-companion sends the save in as many
// packets as this says, and gba-save-manager expects as many, from the same
// code.

#include "stdtypes.h"

// MBC types, from the cartridge type
#define MBC_UNSUPPORTED         0x00
#define MBC_1                   0x01
#define MBC_2                   0x02
#define MBC_3                   0x03
#define MBC_5                   0x05
#define MBC_5_RUMBLE            0x15    // Bit 3 of the bank number runs the motor
#define MBC_GB_CAMERA           0x20

uint8_t gb_cartridge_mbc_type(uint8_t cartridge_type);

// Size of the save in packets (LINK_PACKET_SIZE bytes, see link_protocol.h),
// which fits 16 bits on the GB: 128kB is 2048 packets. 0 for no save or an
// unsupported cartridge.
uint16_t gb_cartridge_save_packets(uint8_t cartridge_type, uint8_t sram_size);

#endif // COMMON_GB_CARTRIDGE_H
