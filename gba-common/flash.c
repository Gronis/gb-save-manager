#include "flash.h"
#include "hardware.h"
#include "iwram.h"
#include "timer.h"

// Everything that accesses the chip runs from IWRAM (see flash.h). All chip
// access goes through chip_read and chip_write, so the driver can also be
// tested on a computer against a model of a chip (gba-save-manager/test/).
#ifndef FLASH_TEST

IWRAM_CODE static inline uint8_t chip_read(uint32_t addr) {
    return SAVE_MEMORY[addr];
}

IWRAM_CODE static inline void chip_write(uint32_t addr, uint8_t value) {
    SAVE_MEMORY[addr] = value;
}
#else
uint8_t chip_read(uint32_t addr);
void chip_write(uint32_t addr, uint8_t value);
#endif

// Command sequence: AAh to 5555h, 55h to 2AAAh, then the command to 5555h
#define CMD_ADDR_1              0x5555
#define CMD_ADDR_2              0x2AAA
#define CMD_ID_ENTER            0x90
#define CMD_ID_EXIT             0xF0
#define CMD_ERASE               0x80
#define CMD_ERASE_CHIP          0x10
#define CMD_ERASE_SECTOR        0x30    // Written to the sector address
#define CMD_WRITE               0xA0    // Atmel: then the 128 bytes of a page
#define CMD_SET_BANK            0xB0    // Then bank number written to 0000h
#define CMD_TERMINATE           0xF0    // Written alone, ends a timed out command

#define BANK_SIZE               0x10000
#define SECTOR_SIZE             0x1000

// Atmel chips have no sector erase and no byte write: they erase and write a
// page of 128 bytes in one go, after one CMD_WRITE (GBATEK)
#define ATMEL_PAGE_SIZE         0x80

// GBATEK lists at most 10ms per byte and 2s per sector erase (Macronix). Both
// get a margin on top.
#define TIMEOUT_WRITE           TIMER_MS(20)
#define TIMEOUT_ERASE           TIMER_MS(3000)
// GBATEK lists 40ms for an Atmel page write
#define TIMEOUT_PAGE            TIMER_MS(80)
#define DELAY_ID                TIMER_MS(20)

// GBATEK: Nintendo's library retries a failed erase or write up to 3 times
#define RETRIES                 3

static uint16_t chip_id;
static uint32_t chip_size;

IWRAM_CODE static void command(uint8_t cmd) {
    chip_write(CMD_ADDR_1, 0xAA);
    chip_write(CMD_ADDR_2, 0x55);
    chip_write(CMD_ADDR_1, cmd);
}

IWRAM_CODE static void delay(uint16_t ticks) {
    timer_restart(TIMER_SAVE);
    while (timer_ticks(TIMER_SAVE) < ticks);
}

// Wait until the byte at addr reads value. Returns false on timeout.
IWRAM_CODE static bool wait_for(uint32_t addr, uint8_t value, uint16_t timeout) {
    timer_restart(TIMER_SAVE);
    while (chip_read(addr) != value) {
        if (timer_ticks(TIMER_SAVE) >= timeout) {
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

IWRAM_CODE uint32_t flash_init(void) {
    // GBATEK: "Use 8 clk waitstates for initial detection"
    REG_WAITCNT = (REG_WAITCNT & ~WAITCNT_SRAM_MASK) | WAITCNT_SRAM_8;

    command(CMD_ID_ENTER);
    delay(DELAY_ID);
    chip_id = (chip_read(1) << 8) | chip_read(0);
    command(CMD_ID_EXIT);
    delay(DELAY_ID);

    switch (chip_id) {
        case FLASH_ID_SST:
        case FLASH_ID_MACRONIX_64K:
        case FLASH_ID_PANASONIC:
        case FLASH_ID_ATMEL:
            chip_size = FLASH_SIZE_64K;
            break;
        case FLASH_ID_SANYO:
        case FLASH_ID_MACRONIX_128K:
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

IWRAM_CODE void flash_read(uint32_t offset, uint8_t *dst, uint32_t len) {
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

// Atmel chips have no sector erase, but erase the whole chip like the others
IWRAM_CODE static bool erase_chip(void) {
    for (int retry = 0; retry < RETRIES; ++retry) {
        command(CMD_ERASE);
        command(CMD_ERASE_CHIP);
        if (wait_for(0, 0xFF, TIMEOUT_ERASE) && is_erased(0, chip_size)) {
            return true;
        }
    }
    return false;
}

IWRAM_CODE bool flash_erase(void) {
    if (chip_size == 0) {
        return false;
    }
    if (chip_id == FLASH_ID_ATMEL) {
        return erase_chip();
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

// Whether the page at addr holds data
IWRAM_CODE static bool page_holds(uint32_t addr, const uint8_t *data) {
    for (uint32_t i = 0; i < ATMEL_PAGE_SIZE; ++i) {
        if (chip_read(addr + i) != data[i]) {
            return false;
        }
    }
    return true;
}

// Atmel: writing a page erases all of it, so its bytes outside offset..len
// are written again with what they hold. The chip starts writing once the
// bytes stop coming, so nothing may come between them: interrupts are off
// (see boot.S). Pages that already hold the data are skipped, like FFh bytes
// on the other chips. Atmel chips are 64kB, so there are no banks.
IWRAM_CODE static bool write_pages(uint32_t offset, const uint8_t *src, uint32_t len) {
    uint32_t end = offset + len;
    for (uint32_t page = offset & ~(ATMEL_PAGE_SIZE - 1); page < end; page += ATMEL_PAGE_SIZE) {
        uint8_t data[ATMEL_PAGE_SIZE];
        for (uint32_t i = 0; i < ATMEL_PAGE_SIZE; ++i) {
            uint32_t addr = page + i;
            data[i] = addr >= offset && addr < end ? src[addr - offset] : chip_read(addr);
        }
        bool ok = page_holds(page, data);
        for (int retry = 0; retry < RETRIES && !ok; ++retry) {
            command(CMD_WRITE);
            for (uint32_t i = 0; i < ATMEL_PAGE_SIZE; ++i) {
                chip_write(page + i, data[i]);
            }
            uint32_t last = ATMEL_PAGE_SIZE - 1;
            ok = wait_for(page + last, data[last], TIMEOUT_PAGE) && page_holds(page, data);
        }
        if (!ok) {
            return false;
        }
    }
    return true;
}

IWRAM_CODE bool flash_write(uint32_t offset, const uint8_t *src, uint32_t len) {
    if (chip_size == 0 || offset + len > chip_size) {
        return false;
    }
    if (chip_id == FLASH_ID_ATMEL) {
        return write_pages(offset, src, len);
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

IWRAM_CODE int32_t flash_verify(uint32_t offset, const uint8_t *src, uint32_t len) {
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
