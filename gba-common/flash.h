#ifndef GBA_FLASH_H
#define GBA_FLASH_H

// Driver for FLASH save memory (64kB and 128kB chips) in GBA cartridges.
//
// Reading FLASH only works from code running in WRAM, so these functions are
// placed in IWRAM. long_call lets code in ROM call them without linker stubs.
//
// GBA hardware docs: https://problemkaputt.de/gbatek.htm#gbacartbackupflashrom

#include <stdbool.h>
#include <stdint.h>

#define FLASH_SIZE_64K          0x10000
#define FLASH_SIZE_128K         0x20000

#if defined(__arm__)
#define FLASH_FN                __attribute__((long_call))
#else
#define FLASH_FN                // Built for a computer by the tests
#endif

// Read the chip ID and remember it for the other functions. Returns the
// size in bytes, or 0 if the ID is not a known FLASH chip (e.g. when the
// save memory is SRAM).
FLASH_FN uint32_t flash_init(void);

// Chip ID from flash_init: device type in the high byte, maker in the low.
uint16_t flash_id(void);

// Read len bytes at offset into dst.
FLASH_FN void flash_read(uint32_t offset, uint8_t *dst, uint32_t len);

// Erase the whole chip (all bytes become FFh). Returns false on failure.
FLASH_FN bool flash_erase(void);

// Write len bytes from src at offset, into erased memory. Bytes that are FFh
// are skipped since erased memory already holds FFh. Returns false on failure.
// Not supported for Atmel chips (64kB only, written in 128 byte pages).
FLASH_FN bool flash_write(uint32_t offset, const uint8_t *src, uint32_t len);

// Compare len bytes at offset with src. Returns the offset of the first
// difference, or -1 if all match.
FLASH_FN int32_t flash_verify(uint32_t offset, const uint8_t *src, uint32_t len);

#endif // GBA_FLASH_H
