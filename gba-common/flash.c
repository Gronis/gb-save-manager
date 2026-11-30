#include "flash.h"
#include "hardware.h"

// Everything that accesses the chip runs from IWRAM (see flash.h). All chip
// access goes through chip_read and chip_write, so the driver can also be
// tested on a computer against a model of a chip (gba-save-manager/test/).
#ifndef FLASH_TEST
#define IWRAM_CODE              __attribute__((section(".iwram")))

IWRAM_CODE static inline uint8_t chip_read(uint32_t addr) {
    return SAVE_MEMORY[addr];
}

IWRAM_CODE static inline void chip_write(uint32_t addr, uint8_t value) {
    SAVE_MEMORY[addr] = value;
}
#else
#define IWRAM_CODE
uint8_t chip_read(uint32_t addr);
void chip_write(uint32_t addr, uint8_t value);
#endif

// Command sequence: AAh to 5555h, 55h to 2AAAh, then the command to 5555h
#define CMD_ADDR_1              0x5555
#define CMD_ADDR_2              0x2AAA
#define CMD_ID_ENTER            0x90
#define CMD_ID_EXIT             0xF0
#define CMD_ERASE               0x80
#define CMD_ERASE_SECTOR        0x30    // Written to the sector address
#define CMD_WRITE               0xA0
#define CMD_SET_BANK            0xB0    // Then bank number written to 0000h
#define CMD_TERMINATE           0xF0    // Written alone, ends a timed out command

#define BANK_SIZE               0x10000
#define SECTOR_SIZE             0x1000

// Chip IDs: device type in the high byte, maker in the low byte
#define ID_SST                  0xD4BF  // 64kB
#define ID_MACRONIX_64K         0x1CC2  // 64kB
#define ID_PANASONIC            0x1B32  // 64kB
#define ID_ATMEL                0x3D1F  // 64kB, 128 byte pages
#define ID_SANYO                0x1362  // 128kB
#define ID_MACRONIX_128K        0x09C2  // 128kB

// Timeouts in timer ticks (~61us). GBATEK lists at most 10ms per byte and
// 2s per sector erase (Macronix). Both get a margin on top.
#define TICKS_PER_MS            16
#define TIMEOUT_WRITE           (20 * TICKS_PER_MS)
#define TIMEOUT_ERASE           (3000 * TICKS_PER_MS)
#define DELAY_ID                (20 * TICKS_PER_MS)

// GBATEK: Nintendo's library retries a failed erase or write up to 3 times
#define RETRIES                 3

static uint16_t chip_id;
static uint32_t chip_size;

IWRAM_CODE static void command(uint8_t cmd) {
    chip_write(CMD_ADDR_1, 0xAA);
    chip_write(CMD_ADDR_2, 0x55);
    chip_write(CMD_ADDR_1, cmd);
}

IWRAM_CODE static void timer_restart(void) {
    REG_TM1CNT_H = 0;
    REG_TM1CNT_L = 0;
    REG_TM1CNT_H = TIMER_START | TIMER_PRESCALER_1024;
}

IWRAM_CODE static void delay(uint16_t ticks) {
    timer_restart();
    while (REG_TM1CNT_L < ticks);
}

// Wait until the byte at addr reads value. Returns false on timeout.
IWRAM_CODE static bool wait_for(uint32_t addr, uint8_t value, uint16_t timeout) {
    timer_restart();
    while (chip_read(addr) != value) {
        if (REG_TM1CNT_L >= timeout) {
            return false;
        }
    }
    return true;
}

// Select the 64kB bank for offset (128kB chips only). Returns the address
// of offset within the bank.
IWRAM_CODE static uint32_t select_bank(uint32_t offset, uint32_t *current_bank) {
    uint32_t bank = offset / BANK_SIZE;
    if (chip_size > BANK_SIZE && bank != *current_bank) {
        command(CMD_SET_BANK);
        chip_write(0, bank);
        *current_bank = bank;
    }
    return offset % BANK_SIZE;
}

FLASH_FN IWRAM_CODE uint32_t flash_init(void) {
    // GBATEK: "Use 8 clk waitstates for initial detection"
    REG_WAITCNT = (REG_WAITCNT & ~WAITCNT_SRAM_MASK) | WAITCNT_SRAM_8;

    command(CMD_ID_ENTER);
    delay(DELAY_ID);
    chip_id = (chip_read(1) << 8) | chip_read(0);
    command(CMD_ID_EXIT);
    delay(DELAY_ID);

    switch (chip_id) {
        case ID_SST:
        case ID_MACRONIX_64K:
        case ID_PANASONIC:
        case ID_ATMEL:
            chip_size = FLASH_SIZE_64K;
            break;
        case ID_SANYO:
        case ID_MACRONIX_128K:
            chip_size = FLASH_SIZE_128K;
            break;
        default:
            chip_size = 0;
            break;
    }

    // Start from a known bank
    uint32_t bank = 1;
    select_bank(0, &bank);
    return chip_size;
}

uint16_t flash_id(void) {
    return chip_id;
}

FLASH_FN IWRAM_CODE void flash_read(uint32_t offset, uint8_t *dst, uint32_t len) {
    uint32_t bank = BANK_SIZE;
    for (uint32_t i = 0; i < len; ++i) {
        dst[i] = chip_read(select_bank(offset + i, &bank));
    }
    select_bank(0, &bank);
}

IWRAM_CODE static bool is_erased(uint32_t addr, uint32_t len) {
    for (uint32_t i = 0; i < len; ++i) {
        if (chip_read(addr + i) != 0xFF) {
            return false;
        }
    }
    return true;
}

FLASH_FN IWRAM_CODE bool flash_erase(void) {
    if (chip_size == 0 || chip_id == ID_ATMEL) {
        return false;
    }
    uint32_t bank = BANK_SIZE;
    bool ok = true;
    for (uint32_t offset = 0; offset < chip_size && ok; offset += SECTOR_SIZE) {
        uint32_t addr = select_bank(offset, &bank);
        ok = false;
        for (int retry = 0; retry < RETRIES && !ok; ++retry) {
            command(CMD_ERASE);
            chip_write(CMD_ADDR_1, 0xAA);
            chip_write(CMD_ADDR_2, 0x55);
            chip_write(addr, CMD_ERASE_SECTOR);
            if (!wait_for(addr, 0xFF, TIMEOUT_ERASE)) {
                chip_write(CMD_ADDR_1, CMD_TERMINATE);
                continue;
            }
            ok = is_erased(addr, SECTOR_SIZE);
        }
    }
    select_bank(0, &bank);
    return ok;
}

FLASH_FN IWRAM_CODE bool flash_write(uint32_t offset, const uint8_t *src, uint32_t len) {
    if (chip_size == 0 || chip_id == ID_ATMEL || offset + len > chip_size) {
        return false;
    }
    uint32_t bank = BANK_SIZE;
    bool ok = true;
    for (uint32_t i = 0; i < len && ok; ++i) {
        uint8_t value = src[i];
        if (value == 0xFF) {
            continue;
        }
        uint32_t addr = select_bank(offset + i, &bank);
        ok = false;
        for (int retry = 0; retry < RETRIES && !ok; ++retry) {
            command(CMD_WRITE);
            chip_write(addr, value);
            ok = wait_for(addr, value, TIMEOUT_WRITE);
            if (!ok) {
                chip_write(CMD_ADDR_1, CMD_TERMINATE);
            }
        }
    }
    select_bank(0, &bank);
    return ok;
}

FLASH_FN IWRAM_CODE int32_t flash_verify(uint32_t offset, const uint8_t *src, uint32_t len) {
    uint32_t bank = BANK_SIZE;
    int32_t mismatch = -1;
    for (uint32_t i = 0; i < len; ++i) {
        if (chip_read(select_bank(offset + i, &bank)) != src[i]) {
            mismatch = (int32_t)(offset + i);
            break;
        }
    }
    select_bank(0, &bank);
    return mismatch;
}
