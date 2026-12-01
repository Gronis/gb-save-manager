#include "eeprom.h"
#include "hardware.h"

// The EEPROM answers in the whole upper area of the cartridge bus. Only the
// last 256 bytes work for every ROM size (GBATEK).
#define EEPROM                  ((volatile uint16_t *)0x0DFFFF00)

// Longest request: 2 bits, 14 address bits, 64 data bits and 1 stop bit
#define MAX_BITS                (2 + EEPROM_BITS_8K + 64 + 1)
// Reply to a read: 4 bits to ignore, then 64 data bits
#define READ_BITS               (4 + 64)

// Timer 1 ticks (~61us) to wait for a write. GBATEK: ~6.8ms, check for 10ms.
#define WRITE_TIMEOUT           (20 * 16)

static uint16_t bits[MAX_BITS];

// Halfwords are copied with DMA 3: the EEPROM needs each bit in a row,
// without other accesses between them
static void dma_copy(const volatile uint16_t *src, volatile uint16_t *dst, uint32_t count) {
    REG_DMA3SAD = (uint32_t)src;
    REG_DMA3DAD = (uint32_t)dst;
    REG_DMA3CNT = DMA_ENABLE | count;
    while (REG_DMA3CNT & DMA_ENABLE);
}

// Put the request start (2 bits) and block address, most significant bit
// first. Returns the number of bits put.
static int put_request(uint16_t block, int address_bits, uint16_t first, uint16_t second) {
    int n = 0;
    bits[n++] = first;
    bits[n++] = second;
    for (int i = address_bits - 1; i >= 0; --i) {
        bits[n++] = (block >> i) & 1;
    }
    return n;
}

void eeprom_read_block(uint16_t block, uint8_t *data, int address_bits) {
    int n = put_request(block, address_bits, 1, 1);
    bits[n++] = 0;
    dma_copy(bits, EEPROM, n);
    dma_copy(EEPROM, bits, READ_BITS);
    for (int byte = 0; byte < EEPROM_BLOCK_SIZE; ++byte) {
        uint8_t value = 0;
        for (int bit = 0; bit < 8; ++bit) {
            value = (value << 1) | (bits[4 + byte * 8 + bit] & 1);
        }
        data[byte] = value;
    }
}

bool eeprom_write_block(uint16_t block, const uint8_t *data, int address_bits) {
    int n = put_request(block, address_bits, 1, 0);
    for (int byte = 0; byte < EEPROM_BLOCK_SIZE; ++byte) {
        for (int bit = 7; bit >= 0; --bit) {
            bits[n++] = (data[byte] >> bit) & 1;
        }
    }
    bits[n++] = 0;
    dma_copy(bits, EEPROM, n);

    // Bit 0 reads 1 once the write is done
    REG_TM1CNT_H = 0;
    REG_TM1CNT_L = 0;
    REG_TM1CNT_H = TIMER_START | TIMER_PRESCALER_1024;
    while (!(*EEPROM & 1)) {
        if (REG_TM1CNT_L >= WRITE_TIMEOUT) {
            return false;
        }
    }
    return true;
}
