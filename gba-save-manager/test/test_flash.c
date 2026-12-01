// Tests the FLASH save memory driver (gba-common/flash.c) on a computer,
// against a model of a FLASH chip following GBATEK's command descriptions.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

///////////////////////////////////////////////////////////////////////////////
// Stand-in for the registers flash.c uses. The timer (TIMER_SAVE, the only one
// flash.c uses) advances one tick every time it is read, so timeouts end.
///////////////////////////////////////////////////////////////////////////////

static uint16_t waitcnt;
static uint16_t timer_control;
static uint16_t timer_counter;

static uint16_t *timer_counter_read(void) {
    if (timer_control & 0x80) timer_counter++;
    return &timer_counter;
}

#define GBA_HARDWARE_H              // Use the definitions below
#define REG_WAITCNT                 waitcnt
#define WAITCNT_SRAM_MASK           0x0003
#define WAITCNT_SRAM_8              0x0003
#define REG_TMCNT_L(timer)          (*((void)(timer), timer_counter_read()))
#define REG_TMCNT_H(timer)          (*((void)(timer), &timer_control))
#define TIMER_START                 0x0080
#define TIMER_PRESCALER_1024        0x0003

#define FLASH_TEST
#include "../../gba-common/flash.c"

///////////////////////////////////////////////////////////////////////////////
// Chip model
///////////////////////////////////////////////////////////////////////////////

#define BANK_SIZE_MODEL 0x10000

static struct {
    uint16_t id;
    uint32_t size;
    bool is_sram;           // Plain memory, ignores commands
    uint8_t mem[0x20000];
    int step;               // Position in the AAh, 55h command sequence
    bool id_mode;
    bool erase_armed;
    bool write_next;
    bool bank_next;
    int bank;
    int sector_erases;
    int bank_commands;
    int bad_addresses;      // Accesses outside the 64kB window
} chip;

static void chip_reset(uint16_t id, uint32_t size, bool is_sram, unsigned seed) {
    memset(&chip, 0, sizeof(chip));
    chip.id = id;
    chip.size = size;
    chip.is_sram = is_sram;
    srand(seed);
    for (uint32_t i = 0; i < sizeof(chip.mem); ++i) chip.mem[i] = rand() & 0xFF;
}

uint8_t chip_read(uint32_t addr) {
    if (addr >= BANK_SIZE_MODEL) { chip.bad_addresses++; return 0; }
    if (chip.is_sram) return chip.mem[addr];
    if (chip.id_mode && addr < 2) return addr == 0 ? chip.id & 0xFF : chip.id >> 8;
    return chip.mem[chip.bank * BANK_SIZE_MODEL + addr];
}

void chip_write(uint32_t addr, uint8_t value) {
    if (addr >= BANK_SIZE_MODEL) { chip.bad_addresses++; return; }
    if (chip.is_sram) { chip.mem[addr] = value; return; }
    if (chip.write_next) {
        // Programming can only clear bits, that is what erasing is for
        chip.mem[chip.bank * BANK_SIZE_MODEL + addr] &= value;
        chip.write_next = false;
        return;
    }
    if (chip.bank_next) {
        if (addr == 0) chip.bank = value & 1;
        chip.bank_commands++;
        chip.bank_next = false;
        return;
    }
    switch (chip.step) {
    case 0:
        if (addr == 0x5555 && value == 0xAA) chip.step = 1;
        else if (addr == 0x5555 && value == 0xF0) chip.erase_armed = false;
        break;
    case 1:
        chip.step = addr == 0x2AAA && value == 0x55 ? 2 : 0;
        break;
    case 2:
        chip.step = 0;
        if (chip.erase_armed && value == 0x30) {
            uint32_t start = chip.bank * BANK_SIZE_MODEL + (addr & 0xF000);
            memset(&chip.mem[start], 0xFF, 0x1000);
            chip.sector_erases++;
            chip.erase_armed = false;
        } else if (addr == 0x5555) {
            switch (value) {
            case 0x90: chip.id_mode = true; break;
            case 0xF0: chip.id_mode = false; break;
            case 0x80: chip.erase_armed = true; break;
            case 0x10: if (chip.erase_armed) memset(chip.mem, 0xFF, chip.size); break;
            case 0xA0: chip.write_next = true; break;
            case 0xB0: chip.bank_next = true; break;
            }
        }
        break;
    }
}

///////////////////////////////////////////////////////////////////////////////
// Tests
///////////////////////////////////////////////////////////////////////////////

static int failures;
static uint8_t data[0x20000];
static uint8_t out[0x20000];

#define CHECK(cond, ...) do {                                   \
    if (!(cond)) {                                              \
        printf("  FAIL %s:%d: ", __FILE__, __LINE__);           \
        printf(__VA_ARGS__);                                    \
        printf("\n");                                           \
        failures++;                                             \
    }                                                           \
} while (0)

// Random data where about one byte in 8 is FFh, which flash_write skips
static void fill_data(uint32_t len, unsigned seed) {
    srand(seed);
    for (uint32_t i = 0; i < len; ++i) data[i] = rand() % 8 == 0 ? 0xFF : rand() & 0xFF;
}

static void test_chip(const char *name, uint16_t id, uint32_t size) {
    printf("%s\n", name);
    chip_reset(id, size, false, 1);
    CHECK(flash_init() == size, "size %u", flash_init());
    CHECK(flash_id() == id, "id %04X", flash_id());
    CHECK(waitcnt == 3, "waitcnt %u", waitcnt);
    CHECK(!chip.id_mode, "left in ID mode");

    CHECK(flash_erase(), "erase failed");
    CHECK(chip.sector_erases == (int)(size / 0x1000), "sector erases %d", chip.sector_erases);
    bool all_erased = true;
    for (uint32_t i = 0; i < size; ++i) all_erased &= chip.mem[i] == 0xFF;
    CHECK(all_erased, "not all erased");

    fill_data(size, 2);
    CHECK(flash_write(0, data, size), "write failed");
    CHECK(memcmp(chip.mem, data, size) == 0, "memory differs after write");
    CHECK(flash_verify(0, data, size) == -1, "verify reports %d", flash_verify(0, data, size));
    memset(out, 0, size);
    flash_read(0, out, size);
    CHECK(memcmp(out, data, size) == 0, "read differs");

    // A difference in the last bank is found at the right offset
    uint32_t bad = size - 0x1234;
    chip.mem[bad] ^= 0x01;
    CHECK(flash_verify(0, data, size) == (int32_t)bad, "verify reports %d, want %u",
          flash_verify(0, data, size), bad);

    // Partial save (8kB), the rest stays erased
    CHECK(flash_erase(), "erase failed");
    fill_data(0x2000, 3);
    CHECK(flash_write(0, data, 0x2000), "partial write failed");
    CHECK(flash_verify(0, data, 0x2000) == -1, "partial verify failed");
    CHECK(chip.mem[0x2000] == 0xFF && chip.mem[size - 1] == 0xFF, "rest not erased");

    CHECK(!flash_write(0, data, size + 1), "write past the end accepted");
    CHECK(chip.bank == 0, "bank %d left selected", chip.bank);
    if (size <= 0x10000) CHECK(chip.bank_commands == 0, "bank commands on 64kB chip");
    CHECK(chip.bad_addresses == 0, "%d accesses outside 64kB window", chip.bad_addresses);
}

static void test_write_without_erase(void) {
    printf("write to memory that is not erased\n");
    chip_reset(0x09C2, 0x20000, false, 4);
    flash_init();
    memset(chip.mem, 0x00, sizeof(chip.mem));
    memset(data, 0x5A, 16);
    CHECK(!flash_write(0, data, 16), "write succeeded");
}

static void test_not_flash(void) {
    printf("SRAM instead of FLASH\n");
    chip_reset(0, 0x10000, true, 5);
    chip.mem[0] = 0x12;
    chip.mem[1] = 0x34;
    CHECK(flash_init() == 0, "size %u", flash_init());
    CHECK(!flash_erase(), "erase succeeded");
    CHECK(!flash_write(0, data, 16), "write succeeded");

    printf("Atmel (writes in pages, not supported)\n");
    chip_reset(0x3D1F, 0x10000, false, 6);
    CHECK(flash_init() == 0x10000, "size %u", flash_init());
    CHECK(!flash_erase(), "erase succeeded");
    CHECK(!flash_write(0, data, 16), "write succeeded");
}

int main(void) {
    test_chip("Macronix 128kB", 0x09C2, 0x20000);
    test_chip("Sanyo 128kB", 0x1362, 0x20000);
    test_chip("Macronix 64kB", 0x1CC2, 0x10000);
    test_chip("SST 64kB", 0xD4BF, 0x10000);
    test_chip("Panasonic 64kB", 0x1B32, 0x10000);
    test_write_without_erase();
    test_not_flash();
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("All tests passed\n");
    return 0;
}
