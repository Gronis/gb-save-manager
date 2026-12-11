#include <stddef.h>
#include "save.h"
#include "hardware.h"
#include "flash.h"
#include "eeprom.h"
#include "iwram.h"
#include "idle.h"

// Cartridge header (GBATEK: GBA Cartridge Header)
#define HEADER_LOGO_START       0x04
#define HEADER_LOGO_END         0xA0
#define HEADER_TITLE            0xA0
#define HEADER_GAME_CODE_END    0xB0
#define HEADER_FIXED            0xB2
#define HEADER_FIXED_VALUE      0x96
#define HEADER_COMPLEMENT       0xBD

// A multiboot image was received with its header, so the logo the BIOS
// checks is at the start of EWRAM
#define OWN_HEADER              ((const uint8_t *)0x02000000)

// Start of the ID strings of Nintendo's save libraries, as little endian
// words. The strings are word aligned. Same as gba-link-cable-dumper by FIX94
// (https://github.com/FIX94/gba-link-cable-dumper).
#define ID_EEPR                 0x52504545  // "EEPR" of "EEPROM_Vnnn"
#define ID_SRAM                 0x4D415253  // "SRAM" of "SRAM_Vnnn" or "SRAM_F_Vnnn"
#define ID_FLAS                 0x53414C46  // "FLAS" of "FLASH_Vnnn", "FLASH512_Vnnn" or "FLASH1M_Vnnn"
#define ID_EEPROM_REST          0x565F4D4F  // "OM_V"
#define ID_FLASH1M_REST         0x5F4D3148  // "H1M_"
#define ID_FLASH512_REST        0x32313548  // "H512"
#define ID_FLASH_REST           0x5F48      // "H_" (low half)

// Smallest ROM size checked for the end of the ROM, and halfwords checked.
// A smaller ROM is searched up to 1MB.
#define ROM_MIN_SIZE            0x100000
#define ROM_END_HALFWORDS       0x1000

// Words searched between calls of idle(): 64kB, a few ms
#define SEARCH_CHUNK_WORDS      0x4000

// EEPROM blocks read between calls of idle()
#define EEPROM_CHUNK_BLOCKS     64

// An EEPROM detected as 512 bytes, which may be 8kB (see save_detect)
static bool eeprom_size_unsure;

static bool is_flash(uint8_t type) {
    return type == SAVE_FLASH_64K || type == SAVE_FLASH_128K;
}

static bool is_eeprom(uint8_t type) {
    return type == SAVE_EEPROM_512 || type == SAVE_EEPROM_8K;
}

// Type of the FLASH chip, from its ID, or SAVE_NONE if it is not a known
// FLASH chip. Only call it when the save memory is not SRAM: the FLASH
// commands would change two of its bytes.
static uint8_t save_flash_type(void) {
    switch (flash_init()) {
        case FLASH_SIZE_64K:    return SAVE_FLASH_64K;
        case FLASH_SIZE_128K:   return SAVE_FLASH_128K;
        default:                return SAVE_NONE;
    }
}

// SRAM takes a write to byte 0, FLASH ignores a write without its commands.
// The byte is written back.
uint8_t save_own_type(void) {
    uint8_t value = SAVE_MEMORY[0];
    SAVE_MEMORY[0] = ~value;
    bool is_sram = SAVE_MEMORY[0] == (uint8_t)~value;
    SAVE_MEMORY[0] = value;
    return is_sram ? SAVE_SRAM_32K : save_flash_type();
}

uint32_t save_cartridge_id(void) {
    // Without a cartridge, reads give the address / 2 (59h here)
    if (ROM[HEADER_FIXED] != HEADER_FIXED_VALUE) {
        return 0;
    }
    uint8_t complement = -0x19;
    for (int i = HEADER_TITLE; i < HEADER_COMPLEMENT; ++i) {
        complement -= ROM[i];
    }
    if (complement != ROM[HEADER_COMPLEMENT]) {
        return 0;
    }
    for (int i = HEADER_LOGO_START; i < HEADER_LOGO_END; ++i) {
        if (ROM[i] != OWN_HEADER[i]) {
            return 0;
        }
    }
    uint32_t id = complement;
    for (int i = HEADER_TITLE; i < HEADER_GAME_CODE_END; ++i) {
        id = id * 31 + ROM[i];
    }
    return id | 1;
}

// Find the first word that starts an ID string. Runs from IWRAM, since it
// may search through all 32MB.
IWRAM_CODE __attribute__((noinline)) static const volatile uint32_t *find_id(
        const volatile uint32_t *word, const volatile uint32_t *end) {
    for (; word < end; ++word) {
        uint32_t value = *word;
        if (value == ID_EEPR || value == ID_SRAM || value == ID_FLAS) {
            return word;
        }
    }
    return NULL;
}

// Save type of the ID string starting at word, or SAVE_NONE if it is not one
// after all. Any EEPROM is SAVE_EEPROM_8K here, its size is found later.
static uint8_t id_type(const volatile uint32_t *word) {
    uint32_t rest = word[1];
    switch (word[0]) {
        case ID_EEPR:
            return rest == ID_EEPROM_REST ? SAVE_EEPROM_8K : SAVE_NONE;
        case ID_SRAM:
            // "SRAM_V" or "SRAM_F_V"
            return (rest & 0xFF) == '_' ? SAVE_SRAM_32K : SAVE_NONE;
        case ID_FLAS:
            if (rest == ID_FLASH1M_REST) {
                return SAVE_FLASH_128K;
            }
            if ((rest & 0xFFFF) == ID_FLASH_REST || rest == ID_FLASH512_REST) {
                return SAVE_FLASH_64K;
            }
            return SAVE_NONE;
        default:
            return SAVE_NONE;
    }
}

static bool same_block(const uint8_t *a, const uint8_t *b) {
    for (int i = 0; i < EEPROM_BLOCK_SIZE; ++i) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

// The ID string only says EEPROM, not its size. Read all of it as 8kB, like
// gba-link-cable-dumper: a 512 byte EEPROM gives the same 8 bytes for every
// block then. An 8kB EEPROM with the same data in every block (e.g. empty)
// looks the same, which save_check_before_restore finds out.
static uint8_t detect_eeprom_size(void) {
    uint8_t first[EEPROM_BLOCK_SIZE];
    uint8_t block[EEPROM_BLOCK_SIZE];
    eeprom_read_block(0, first, EEPROM_BITS_8K);
    for (uint16_t i = 1; i < 0x2000 / EEPROM_BLOCK_SIZE; ++i) {
        if (i % EEPROM_CHUNK_BLOCKS == 0) {
            idle();
        }
        eeprom_read_block(i, block, EEPROM_BITS_8K);
        if (!same_block(block, first)) {
            eeprom_size_unsure = false;
            return SAVE_EEPROM_8K;
        }
    }
    eeprom_size_unsure = true;
    return SAVE_EEPROM_512;
}

// Where the ROM ends. Reads past it give the address / 2 in each halfword
// (see save_cartridge_id). ROMs are a power of 2 in size, so at the end the
// halfwords count up from 0: the address / 2 is a multiple of 10000h there.
// Like ROM dumpers find the size. Searching stops there, as most ROMs are
// much smaller than the 32MB a cartridge can have.
static uint32_t rom_size(void) {
    for (uint32_t size = ROM_MIN_SIZE; size < ROM_MAX_SIZE; size <<= 1) {
        const volatile uint16_t *half = (const volatile uint16_t *)(ROM + size);
        int i = 0;
        while (i < ROM_END_HALFWORDS && half[i] == i) {
            ++i;
        }
        if (i == ROM_END_HALFWORDS) {
            return size;
        }
    }
    return ROM_MAX_SIZE;
}

uint8_t save_detect(void) {
    uint32_t id = save_cartridge_id();
    const volatile uint32_t *word = (const volatile uint32_t *)ROM;
    const volatile uint32_t *end = (const volatile uint32_t *)(ROM + rom_size()) - 2;
    uint8_t type = SAVE_NONE;
    while (word < end && type == SAVE_NONE) {
        idle();
        if (save_cartridge_id() != id) {
            return SAVE_NONE;
        }
        const volatile uint32_t *chunk_end = word + SEARCH_CHUNK_WORDS;
        if (chunk_end > end) {
            chunk_end = end;
        }
        const volatile uint32_t *found = find_id(word, chunk_end);
        if (found == NULL) {
            word = chunk_end;
            continue;
        }
        type = id_type(found);
        word = found + 1;
    }
    if (type == SAVE_EEPROM_8K) {
        type = detect_eeprom_size();
    } else if (is_flash(type)) {
        // The chip knows better. An unknown chip of 64kB can still be read.
        uint8_t chip = save_flash_type();
        type = chip != SAVE_NONE ? chip : type == SAVE_FLASH_64K ? type : SAVE_NONE;
    }
    return save_cartridge_id() == id ? type : SAVE_NONE;
}

// Write block 1 of an 8kB EEPROM with other data than block 0. Only an 8kB
// EEPROM then reads back that data in block 1, and still block 0 in block 0.
uint8_t save_check_before_restore(uint8_t type) {
    if (type != SAVE_EEPROM_512 || !eeprom_size_unsure) {
        return type;
    }
    uint8_t before[EEPROM_BLOCK_SIZE];
    uint8_t pattern[EEPROM_BLOCK_SIZE];
    uint8_t block[EEPROM_BLOCK_SIZE];
    eeprom_read_block(0, before, EEPROM_BITS_8K);
    for (int i = 0; i < EEPROM_BLOCK_SIZE; ++i) {
        pattern[i] = ~before[i];
    }
    if (!eeprom_write_block(1, pattern, EEPROM_BITS_8K)) {
        return SAVE_EEPROM_512;
    }
    eeprom_read_block(1, block, EEPROM_BITS_8K);
    if (!same_block(block, pattern)) {
        return SAVE_EEPROM_512;
    }
    eeprom_read_block(0, block, EEPROM_BITS_8K);
    if (!same_block(block, before)) {
        return SAVE_EEPROM_512;
    }
    eeprom_size_unsure = false;
    return SAVE_EEPROM_8K;
}

static int eeprom_address_bits(uint8_t type) {
    return type == SAVE_EEPROM_8K ? EEPROM_BITS_8K : EEPROM_BITS_512;
}

void save_read(uint8_t type, uint8_t *data, uint32_t size) {
    if (is_flash(type)) {
        flash_read(0, data, size);
    } else if (is_eeprom(type)) {
        int bits = eeprom_address_bits(type);
        for (uint32_t i = 0; i < size / EEPROM_BLOCK_SIZE; ++i) {
            eeprom_read_block(i, &data[i * EEPROM_BLOCK_SIZE], bits);
        }
    } else if (type == SAVE_SRAM_32K) {
        for (uint32_t i = 0; i < size; ++i) {
            data[i] = SAVE_MEMORY[i];
        }
    }
}

uint8_t save_write(uint8_t type, const uint8_t *data, uint32_t size) {
    if (is_flash(type)) {
        if (!flash_erase() || !flash_write(0, data, size)) {
            return SAVE_ERROR_WRITE;
        }
        return flash_verify(0, data, size) < 0 ? SAVE_OK : SAVE_ERROR_VERIFY;
    }
    if (is_eeprom(type)) {
        int bits = eeprom_address_bits(type);
        for (uint32_t i = 0; i < size / EEPROM_BLOCK_SIZE; ++i) {
            if (!eeprom_write_block(i, &data[i * EEPROM_BLOCK_SIZE], bits)) {
                return SAVE_ERROR_WRITE;
            }
        }
        for (uint32_t i = 0; i < size / EEPROM_BLOCK_SIZE; ++i) {
            uint8_t block[EEPROM_BLOCK_SIZE];
            eeprom_read_block(i, block, bits);
            if (!same_block(block, &data[i * EEPROM_BLOCK_SIZE])) {
                return SAVE_ERROR_VERIFY;
            }
        }
        return SAVE_OK;
    }
    if (type != SAVE_SRAM_32K) {
        return SAVE_ERROR_UNSUPPORTED;
    }
    for (uint32_t i = 0; i < size; ++i) {
        SAVE_MEMORY[i] = data[i];
    }
    for (uint32_t i = 0; i < size; ++i) {
        if (SAVE_MEMORY[i] != data[i]) {
            return SAVE_ERROR_VERIFY;
        }
    }
    return SAVE_OK;
}
