#ifndef GBA_SAVE_H
#define GBA_SAVE_H

// Save memory of GBA cartridges: SRAM, FLASH and EEPROM, behind one
// interface. The leader uses it for its own save, gba-companion for the
// cartridge it backs up or restores.

#include <stdbool.h>
#include <stdint.h>

// Save types. gba-companion sends them to the leader (see link_protocol.h).
#define SAVE_NONE                   0x00    // No save, or not supported
#define SAVE_SRAM_32K               0x01    // SRAM or FRAM
#define SAVE_FLASH_64K              0x02
#define SAVE_FLASH_128K             0x03
#define SAVE_EEPROM_512             0x04
#define SAVE_EEPROM_8K              0x05
#define SAVE_TYPE_COUNT             0x06

#define SAVE_MAX_SIZE               0x20000

// Results of save_write. gba-companion sends them to the leader too.
#define SAVE_OK                     0x00
#define SAVE_ERROR_WRITE            0x01    // Chip did not take a write
#define SAVE_ERROR_VERIFY           0x02    // Reads back differently
#define SAVE_ERROR_UNSUPPORTED      0x03    // Not a save type it can write (SAVE_NONE)
#define SAVE_RESULT_COUNT           0x04

// Size in bytes of a save type, 0 for SAVE_NONE
static inline uint32_t save_size(uint8_t type) {
    switch (type) {
        case SAVE_SRAM_32K:     return 0x8000;
        case SAVE_FLASH_64K:    return 0x10000;
        case SAVE_FLASH_128K:   return 0x20000;
        case SAVE_EEPROM_512:   return 0x200;
        case SAVE_EEPROM_8K:    return 0x2000;
        default:                return 0;
    }
}

// Type of the save memory a flash cart gives this ROM: SAVE_SRAM_32K, the
// FLASH type from the chip's ID, or SAVE_NONE. The ROM asks for 128kB FLASH
// (see gba-save-manager/src/main.c), but flash carts may give another type.
uint8_t save_own_type(void);

// Something that identifies the inserted cartridge (header checksum, title
// and game code), or 0 if no cartridge with a valid header is in. Fast enough
// for every frame. Only for multiboot images: compares the cartridge's
// Nintendo logo with the image's own.
uint32_t save_cartridge_id(void);

// Find the save type of the cartridge by searching its ROM for the ID string
// of Nintendo's save library, like flash carts and emulators do. Searches up
// to the end of the ROM: takes up to a few seconds for the largest ROMs,
// calling idle() every few milliseconds. Returns SAVE_NONE if
// the cartridge was removed while searching.
uint8_t save_detect(void);

// Before a restore: an EEPROM detected as 512 bytes may be an 8kB EEPROM
// whose data looks the same everywhere (e.g. empty). Finds out by writing a
// block, so only call it right before overwriting the save. Returns the save
// type to use.
uint8_t save_check_before_restore(uint8_t type);

// Read size bytes of the save into data
void save_read(uint8_t type, uint8_t *data, uint32_t size);

// Write size bytes of the save from data (erasing all of a FLASH first), and
// read them back. Returns SAVE_OK or a SAVE_ERROR_* value.
uint8_t save_write(uint8_t type, const uint8_t *data, uint32_t size);

#endif // GBA_SAVE_H
