// Tests the leader protocol (src/leader_protocol.c) on a computer, against a model
// of the worker side of gb-companion/src/transfer.c.
//
// The model replaces link_exchange. Like the real link, each exchange is
// full duplex: the worker's byte is whatever it loaded before the leader's
// byte arrives.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "leader_protocol.h"
#include "link.h"

#define SAVE_SIZE   0x20000

///////////////////////////////////////////////////////////////////////////////
// Worker model, following gb-companion/src/transfer.c with is_leader = false
///////////////////////////////////////////////////////////////////////////////

typedef enum {
    WORKER_WAIT,        // wait_for_other_device: sends AAh until it gets 55h
    WORKER_HEADER,      // send_recv_header
    WORKER_PACKET_LO,   // ram_fn_perform_transfer: packet number
    WORKER_PACKET_HI,
    WORKER_DATA,
    WORKER_CHECKSUM,
    WORKER_DONE,
    WORKER_ERROR,       // *rTransferError set, transfer loop left
} worker_state_t;

typedef struct {
    uint8_t header[5];          // Own: device, transfer mode, mbc, rom, sram
    uint8_t remote[5];
    uint8_t sram[SAVE_SIZE];    // Cartridge save, linear
    worker_state_t state;
    uint8_t sb;                 // Serial data register: sent on next exchange
    int header_index;
    uint16_t packet;
    uint16_t max_packets;
    uint16_t received_packet;
    int index;
    uint8_t checksum;
    int receiving;
    uint32_t offset;
} worker_t;

static worker_t worker;

// Written separately from leader_protocol.c on purpose, from cartridges.c
static uint16_t worker_packet_count(const uint8_t *header) {
    uint8_t mbc = header[2];
    uint8_t sram = header[4];
    static const uint8_t table[] = { 1, 3, 5, 4 };
    if ((mbc >= 0x01 && mbc <= 0x03) || (mbc >= 0x0F && mbc <= 0x13) ||
        (mbc >= 0x19 && mbc <= 0x1E)) {
        return sram >= 2 && sram <= 5 ? 64 << table[sram - 2] : 0;
    }
    if (mbc >= 0x05 && mbc <= 0x06) return 1 << 3;
    if (mbc == 0xFC) return 1 << 11;
    return 0;
}

static void worker_reset(uint8_t mbc, uint8_t sram_size) {
    memset(&worker, 0, sizeof(worker));
    worker.header[0] = LINK_DEVICE_MODE_AGB;
    worker.header[1] = 0;       // TRANSFER_MODE_NO_ACTION, worker never chooses
    worker.header[2] = mbc;
    worker.header[3] = 0x05;
    worker.header[4] = sram_size;
    worker.state = WORKER_WAIT;
    worker.sb = LINK_MAGIC_BYTE_SYNC;
}

static void worker_load_next_data(uint8_t last_received) {
    if (worker.receiving) {
        // send_last_byte: the serial register still holds the received byte
        worker.sb = last_received;
    } else {
        worker.sb = worker.sram[worker.offset];
        worker.checksum ^= worker.sb;
    }
}

static void worker_receive(uint8_t in) {
    switch (worker.state) {
    case WORKER_WAIT:
        if (in == (uint8_t)~LINK_MAGIC_BYTE_SYNC) {
            worker.state = WORKER_HEADER;
            worker.header_index = 0;
            worker.sb = worker.header[0];
        } else {
            worker.sb = LINK_MAGIC_BYTE_SYNC;
        }
        break;
    case WORKER_HEADER:
        worker.remote[worker.header_index++] = in;
        if (worker.header_index < 5) {
            worker.sb = worker.header[worker.header_index];
            break;
        }
        {
            uint8_t mode = worker.header[1] | worker.remote[1];
            worker.receiving = (mode & LINK_TRANSFER_MODE_RESTORE) != 0;
            worker.max_packets = worker_packet_count(worker.header);
            worker.packet = 0;
            worker.offset = 0;
            if (worker.max_packets == 0) {
                worker.state = WORKER_DONE;
                worker.sb = 0xFF;
            } else {
                worker.state = WORKER_PACKET_LO;
                worker.sb = 0;
            }
        }
        break;
    case WORKER_PACKET_LO:
        worker.received_packet = in;
        worker.sb = worker.packet >> 8;
        worker.state = WORKER_PACKET_HI;
        break;
    case WORKER_PACKET_HI:
        worker.received_packet |= in << 8;
        if (worker.receiving && worker.received_packet != worker.packet) {
            worker.state = WORKER_ERROR;
            worker.sb = 0xFF;
            break;
        }
        worker.state = WORKER_DATA;
        worker.index = 0;
        worker.checksum = 0;
        worker_load_next_data(in);
        break;
    case WORKER_DATA:
        if (worker.receiving) {
            worker.sram[worker.offset] = in;
            worker.checksum ^= in;
        }
        worker.offset++;
        if (++worker.index == LINK_PACKET_SIZE) {
            worker.state = WORKER_CHECKSUM;
            worker.sb = worker.checksum;
        } else {
            worker_load_next_data(in);
        }
        break;
    case WORKER_CHECKSUM:
        if (!worker.receiving && in != worker.checksum) {
            worker.state = WORKER_ERROR;
            worker.sb = 0xFF;
            break;
        }
        if (++worker.packet == worker.max_packets) {
            worker.state = WORKER_DONE;
            worker.sb = 0xFF;
        } else {
            worker.state = WORKER_PACKET_LO;
            worker.sb = worker.packet & 0xFF;
        }
        break;
    case WORKER_DONE:
    case WORKER_ERROR:
        worker.sb = 0xFF;
        break;
    }
}

///////////////////////////////////////////////////////////////////////////////
// Fake link, with optional corruption of one byte
///////////////////////////////////////////////////////////////////////////////

static uint32_t exchange_count;
static uint32_t corrupt_to_worker;  // Exchange number to corrupt, 0 = none
static uint32_t corrupt_to_leader;

uint32_t link_exchange(uint32_t data, int bits, uint16_t gap) {
    (void)bits;
    (void)gap;
    exchange_count++;
    uint8_t out = worker.sb;
    if (exchange_count == corrupt_to_worker) data ^= 0x01;
    worker_receive(data);
    if (exchange_count == corrupt_to_leader) out ^= 0x01;
    return out;
}

// The worker side of link_transfer_packet, not used: the worker is the model
void link_send(uint8_t byte) {
    (void)byte;
    abort();
}

bool link_receive(uint8_t *byte) {
    (void)byte;
    abort();
}

///////////////////////////////////////////////////////////////////////////////
// Tests
///////////////////////////////////////////////////////////////////////////////

static int failures;
static uint8_t leader_buffer[SAVE_SIZE];

#define CHECK(cond, ...) do {                                   \
    if (!(cond)) {                                              \
        printf("  FAIL %s:%d: ", __FILE__, __LINE__);           \
        printf(__VA_ARGS__);                                    \
        printf("\n");                                           \
        failures++;                                             \
    }                                                           \
} while (0)

static void fill_random(uint8_t *data, uint32_t len, unsigned seed) {
    srand(seed);
    for (uint32_t i = 0; i < len; ++i) data[i] = rand() & 0xFF;
}

static void reset_link(void) {
    exchange_count = 0;
    corrupt_to_worker = 0;
    corrupt_to_leader = 0;
}

// Runs a whole transfer like the leader UI does. Returns the first packet
// error, and the packet it happened at in *failed_packet.
static link_packet_t run(uint8_t mode, uint16_t *count, uint16_t *failed_packet) {
    *failed_packet = 0;
    if (!leader_sync(10)) {
        *count = 0;
        return LINK_PACKET_ERROR_NUMBER;
    }
    link_header_t leader = leader_header(mode);
    link_header_t remote = leader_exchange_header(&leader);
    *count = leader_save_size(&remote) / LINK_PACKET_SIZE;
    link_transfer_t transfer = { .is_leader = true, .gap = leader_gap(),
                                 .receiving = mode == LINK_TRANSFER_MODE_BACKUP };
    for (uint16_t p = 0; p < *count; ++p) {
        link_packet_t result = link_transfer_packet(&transfer, p, &leader_buffer[p * LINK_PACKET_SIZE]);
        if (result != LINK_PACKET_OK) {
            *failed_packet = p;
            return result;
        }
    }
    return LINK_PACKET_OK;
}

typedef struct {
    const char *name;
    uint8_t mbc;
    uint8_t sram_size;
    uint16_t packets;
} cartridge_t;

static const cartridge_t cartridges[] = {
    { "MBC1 8kB",           0x03, 2, 128 },
    { "MBC1 no SRAM",       0x01, 0, 0 },
    { "MBC1 2kB",           0x03, 1, 0 },
    { "MBC2 512B",          0x06, 0, 8 },
    { "MBC3 32kB",          0x13, 3, 512 },
    { "MBC3+RTC 32kB",      0x10, 3, 512 },
    { "MBC5 128kB",         0x1B, 4, 2048 },
    { "MBC5 64kB",          0x1B, 5, 1024 },
    { "MBC5 rumble 32kB",   0x1E, 3, 512 },
    { "GB Camera 128kB",    0xFC, 4, 2048 },
    { "ROM only",           0x00, 0, 0 },
    { "MBC6 (unsupported)", 0x20, 4, 0 },
};

static void test_transfers(void) {
    for (size_t c = 0; c < sizeof(cartridges) / sizeof(*cartridges); ++c) {
        const cartridge_t *cart = &cartridges[c];
        uint16_t count, failed;
        uint32_t size = cart->packets * LINK_PACKET_SIZE;

        printf("backup  %s\n", cart->name);
        worker_reset(cart->mbc, cart->sram_size);
        reset_link();
        fill_random(worker.sram, SAVE_SIZE, 1 + c);
        memset(leader_buffer, 0, SAVE_SIZE);
        link_packet_t result = run(LINK_TRANSFER_MODE_BACKUP, &count, &failed);
        CHECK(result == LINK_PACKET_OK, "result %d at packet %u", result, failed);
        CHECK(count == cart->packets, "packets %u, want %u", count, cart->packets);
        CHECK(memcmp(leader_buffer, worker.sram, size) == 0, "data differs");
        CHECK(worker.state == WORKER_DONE, "worker state %d", worker.state);

        printf("restore %s\n", cart->name);
        worker_reset(cart->mbc, cart->sram_size);
        reset_link();
        fill_random(leader_buffer, SAVE_SIZE, 100 + c);
        memset(worker.sram, 0, SAVE_SIZE);
        result = run(LINK_TRANSFER_MODE_RESTORE, &count, &failed);
        CHECK(result == LINK_PACKET_OK, "result %d at packet %u", result, failed);
        CHECK(count == cart->packets, "packets %u, want %u", count, cart->packets);
        CHECK(memcmp(leader_buffer, worker.sram, size) == 0, "data differs");
        CHECK(worker.state == WORKER_DONE, "worker state %d", worker.state);
    }
}

// Exchange numbers: 1 sync, 5 header, then 67 per packet (2 number,
// 64 data, 1 checksum)
#define FIRST_PACKET_EXCHANGE   7
#define EXCHANGES_PER_PACKET    (2 + LINK_PACKET_SIZE + 1)

static void test_errors(void) {
    uint16_t count, failed;
    link_packet_t result;
    uint32_t packet_3 = FIRST_PACKET_EXCHANGE + 3 * EXCHANGES_PER_PACKET;

    printf("backup  data corrupted on its way to leader\n");
    worker_reset(0x03, 2);
    reset_link();
    fill_random(worker.sram, SAVE_SIZE, 7);
    corrupt_to_leader = packet_3 + 2 + 10;
    result = run(LINK_TRANSFER_MODE_BACKUP, &count, &failed);
    CHECK(result == LINK_PACKET_ERROR_CHECKSUM && failed == 3, "result %d at packet %u", result, failed);
    CHECK(worker.state == WORKER_ERROR, "worker state %d", worker.state);

    printf("restore data corrupted on its way to worker\n");
    worker_reset(0x03, 2);
    reset_link();
    fill_random(leader_buffer, SAVE_SIZE, 8);
    corrupt_to_worker = packet_3 + 2 + 10;
    result = run(LINK_TRANSFER_MODE_RESTORE, &count, &failed);
    CHECK(result == LINK_PACKET_ERROR_CHECKSUM && failed == 3, "result %d at packet %u", result, failed);

    printf("restore packet number corrupted on its way to worker\n");
    worker_reset(0x03, 2);
    reset_link();
    corrupt_to_worker = packet_3;
    result = run(LINK_TRANSFER_MODE_RESTORE, &count, &failed);
    CHECK(result != LINK_PACKET_OK && failed <= 4, "result %d at packet %u", result, failed);
    CHECK(worker.state == WORKER_ERROR, "worker state %d", worker.state);

    printf("backup  packet number corrupted on its way to leader\n");
    worker_reset(0x03, 2);
    reset_link();
    corrupt_to_leader = packet_3 + 1;
    result = run(LINK_TRANSFER_MODE_BACKUP, &count, &failed);
    CHECK(result == LINK_PACKET_ERROR_NUMBER && failed == 3, "result %d at packet %u", result, failed);

    printf("sync    worker not answering\n");
    worker_reset(0x03, 2);
    worker.state = WORKER_DONE;
    worker.sb = 0xFF;
    reset_link();
    CHECK(!leader_sync(100), "sync succeeded");
    CHECK(exchange_count == 100, "exchanges %u", exchange_count);
}

int main(void) {
    test_transfers();
    test_errors();
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("All tests passed\n");
    return 0;
}
