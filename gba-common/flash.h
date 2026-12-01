#ifndef GBA_FLASH_H
#define GBA_FLASH_H

// Driver for FLASH save memory (64kB and 128kB chips) in GBA cartridges.
//
// Reading FLASH only works from code running in WRAM, so these functions are
// placed in IWRAM (see iwram.h).
//
// GBA hardware docs: https://problemkaputt.de/gbatek.htm#gbacartbackupflashrom

#include <stdbool.h>
#include <stdint.h>
#include "iwram.h"

#define FLASH_SIZE_64K          0x10000
#define FLASH_SIZE_128K         0x20000

// Chip IDs (flash_id): device type in the high byte, maker in the low byte
#define FLASH_ID_SST            0xD4BF  // 64kB
#define FLASH_ID_MACRONIX_64K   0x1CC2  // 64kB
#define FLASH_ID_PANASONIC      0x1B32  // 64kB
#define FLASH_ID_ATMEL          0x3D1F  // 64kB, 128 byte pages: flash_write does not support it
#define FLASH_ID_SANYO          0x1362  // 128kB
#define FLASH_ID_MACRONIX_128K  0x09C2  // 128kB

// Read the chip ID and remember it for the other functions. Returns the
// size in bytes, or 0 if the ID is not a known FLASH chip (e.g. when the
// save memory is SRAM).
IWRAM_CODE uint32_t flash_init(void);

// Chip ID from flash_init: device type in the high byte, maker in the low.
uint16_t flash_id(void);

// Read len bytes at offset into dst.
IWRAM_CODE void flash_read(uint32_t offset, uint8_t *dst, uint32_t len);

// Erase the whole chip (all bytes become FFh). Returns false on failure.
IWRAM_CODE bool flash_erase(void);

// Write len bytes from src at offset, into erased memory. Bytes that are FFh
// are skipped since erased memory already holds FFh. Returns false on failure.
// Not supported for Atmel chips (see FLASH_ID_ATMEL).
IWRAM_CODE bool flash_write(uint32_t offset, const uint8_t *src, uint32_t len);

// Compare len bytes at offset with src. Returns the offset of the first
// difference, or -1 if all match.
IWRAM_CODE int32_t flash_verify(uint32_t offset, const uint8_t *src, uint32_t len);

#endif // GBA_FLASH_H
