#ifndef GBA_EEPROM_H
#define GBA_EEPROM_H

// Driver for EEPROM save memory in GBA cartridges: 512 bytes (6-bit block
// addresses) or 8kB (14-bit block addresses), read and written in blocks of
// 8 bytes. Bits are sent one per halfword with DMA 3.
//
// GBA hardware docs: https://problemkaputt.de/gbatek.htm#gbacartbackupeeprom
// Based on libSave.c of gba-link-cable-dumper by FIX94 (MIT license), from
// SendSave by Chishm: https://github.com/FIX94/gba-link-cable-dumper

#include <stdbool.h>
#include <stdint.h>

#define EEPROM_BLOCK_SIZE       8
#define EEPROM_BITS_512         6
#define EEPROM_BITS_8K          14

// Read the 8 bytes of block into data, with address_bits 6 or 14
void eeprom_read_block(uint16_t block, uint8_t *data, int address_bits);

// Write 8 bytes into block, and wait until the chip is done (at most ~10ms).
// Returns false if it never was.
bool eeprom_write_block(uint16_t block, const uint8_t *data, int address_bits);

#endif // GBA_EEPROM_H
