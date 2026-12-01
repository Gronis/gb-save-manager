// Tests the leader protocol (src/leader_protocol.c and
// gba-common/link_transfer.c) against gb-companion's transfer code
// (gb-companion/src/transfer.c and cartridges.c), both as they are, on a
// computer.
//
// gb-companion runs in a thread of its own, as the worker (gb/worker.c). Its
// memory is gb_memory (gb/types.h), and the link cable a model of the GB's
// serial port: the GB loads a byte into rSB and waits for the clock by
// reading rSC; the leader's link_exchange swaps its byte with the loaded one.
// When the GB has not loaded a byte in time, the leader gets FFh and the GB
// never sees the byte, like on hardware.
//
// The model has no MBC: every bank shows the same 8kB at A000h-BFFFh.

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "leader_protocol.h"
#include "link.h"
#include "link_transfer.h"
#include "gb/worker.h"

#define SAVE_SIZE           0x20000

// GB addresses
#define CARTRIDGE_MBC       0x0147
#define CARTRIDGE_SRAM_SIZE 0x0149
#define SRAM                0xA000
#define SRAM_BANK_SIZE      0x2000
#define SERIAL_DATA         0xFF01
#define SERIAL_CONTROL      0xFF02
#define SERIAL_START        0x80

#define NOT_LOADED          0xFF

// How long the leader waits for the GB to load a byte before the exchange
// counts as missed. Also how long the GB waits for the leader's clock before
// its own timeout runs, which is a count of reads of rSC.
#define LOAD_WAIT_MS        50

uint8_t gb_memory[0x10000];

///////////////////////////////////////////////////////////////////////////////
// Link model. Only the GB's thread touches gb_memory, in gb_serial_control.
///////////////////////////////////////////////////////////////////////////////

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static bool pending;            // The leader's byte waits for the GB
static bool taken;              // The GB swapped it with its own
static uint8_t leader_byte;
static uint8_t worker_byte;
static bool load_waited;        // The GB waited for the byte it loaded
static struct timespec load_deadline;
// Exchanges are counted from the first packet
static uint32_t exchange_count;
static uint32_t corrupt_to_worker;  // Exchange whose byte to the GB flips a bit, 0 = none
static uint32_t corrupt_to_leader;  // Exchange whose byte to the leader flips a bit, 0 = none

static void deadline(struct timespec *ts, int ms) {
    clock_gettime(CLOCK_REALTIME, ts);
    ts->tv_sec += ms / 1000;
    ts->tv_nsec += (long)(ms % 1000) * 1000000;
    if (ts->tv_nsec >= 1000000000) {
        ts->tv_sec++;
        ts->tv_nsec -= 1000000000;
    }
}

static void reset_link(void) {
    pthread_mutex_lock(&mutex);
    pending = false;
    taken = false;
    load_waited = false;
    exchange_count = 0;
    corrupt_to_worker = 0;
    corrupt_to_leader = 0;
    pthread_mutex_unlock(&mutex);
}

volatile uint8_t *gb_serial_control(void) {
    uint8_t *control = &gb_memory[SERIAL_CONTROL];
    pthread_mutex_lock(&mutex);
    if (!(*control & SERIAL_START)) {
        load_waited = false;
    } else {
        // A byte is loaded: wait for the leader, once per byte
        if (!load_waited) {
            load_waited = true;
            deadline(&load_deadline, LOAD_WAIT_MS);
            while (!pending &&
                   pthread_cond_timedwait(&changed, &mutex, &load_deadline) != ETIMEDOUT);
        }
        if (pending) {
            worker_byte = gb_memory[SERIAL_DATA];
            gb_memory[SERIAL_DATA] = leader_byte;
            *control &= ~SERIAL_START;
            pending = false;
            taken = true;
            pthread_cond_broadcast(&changed);
        }
    }
    pthread_mutex_unlock(&mutex);
    return control;
}

uint32_t link_exchange(uint32_t data, int bits, uint16_t gap) {
    (void)bits;
    (void)gap;
    struct timespec ts;
    deadline(&ts, LOAD_WAIT_MS);
    pthread_mutex_lock(&mutex);
    exchange_count++;
    leader_byte = exchange_count == corrupt_to_worker ? data ^ 0x01 : data;
    pending = true;
    taken = false;
    pthread_cond_broadcast(&changed);
    while (!taken && pthread_cond_timedwait(&changed, &mutex, &ts) != ETIMEDOUT);
    uint8_t reply = NOT_LOADED;
    if (taken) {
        reply = exchange_count == corrupt_to_leader ? worker_byte ^ 0x01 : worker_byte;
    } else {
        pending = false;
    }
    pthread_mutex_unlock(&mutex);
    return reply;
}

// The worker side of link_transfer_packet, not used: the worker is
// gb-companion
void link_send(uint8_t byte) {
    (void)byte;
    abort();
}

bool link_receive(uint8_t *byte) {
    (void)byte;
    abort();
}

///////////////////////////////////////////////////////////////////////////////
// Worker
///////////////////////////////////////////////////////////////////////////////

static pthread_t worker_thread;
static bool worker_ok;

static void *worker_main(void *arg) {
    (void)arg;
    worker_ok = gb_worker_transfer();
    return NULL;
}

// A cartridge with its 8kB of SRAM filled from seed
static void start_worker(uint8_t mbc, uint8_t sram_size, unsigned seed) {
    memset(gb_memory, 0, sizeof(gb_memory));
    gb_memory[CARTRIDGE_MBC] = mbc;
    gb_memory[CARTRIDGE_SRAM_SIZE] = sram_size;
    srand(seed);
    for (int i = 0; i < SRAM_BANK_SIZE; ++i) {
        gb_memory[SRAM + i] = rand() & 0xFF;
    }
    reset_link();
    pthread_create(&worker_thread, NULL, worker_main, NULL);
}

static void join_worker(void) {
    pthread_join(worker_thread, NULL);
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

typedef struct {
    link_packet_t result;
    uint32_t size;
    int failed_packet;          // -1 if none
} leader_result_t;

// Like run_transfer in src/save_mode.c
static leader_result_t leader_transfer(bool restore) {
    leader_result_t r = { LINK_PACKET_OK, 0, -1 };
    if (!leader_sync(100)) {
        r.result = LINK_PACKET_ERROR_TIMEOUT;
        return r;
    }
    link_header_t own = leader_header(restore ? LINK_TRANSFER_MODE_RESTORE : LINK_TRANSFER_MODE_BACKUP);
    link_header_t worker = leader_exchange_header(&own);
    r.size = leader_save_size(&worker);
    pthread_mutex_lock(&mutex);
    exchange_count = 0;
    pthread_mutex_unlock(&mutex);
    link_transfer_t transfer = { .is_leader = true, .gap = leader_gap(), .receiving = !restore };
    for (uint32_t i = 0; i < r.size / LINK_PACKET_SIZE; ++i) {
        r.result = link_transfer_packet(&transfer, i, &leader_buffer[i * LINK_PACKET_SIZE]);
        if (r.result != LINK_PACKET_OK) {
            r.failed_packet = i;
            break;
        }
    }
    return r;
}

// Without an MBC, a backup is the 8kB of SRAM over and over, and a restore
// leaves the last 8kB in it
static bool backup_matches(uint32_t size) {
    for (uint32_t i = 0; i < size; ++i) {
        if (leader_buffer[i] != gb_memory[SRAM + i % SRAM_BANK_SIZE]) {
            return false;
        }
    }
    return true;
}

static bool restore_matches(uint32_t size) {
    uint32_t bank = size > SRAM_BANK_SIZE ? size - SRAM_BANK_SIZE : 0;
    uint32_t length = size < SRAM_BANK_SIZE ? size : SRAM_BANK_SIZE;
    return memcmp(&gb_memory[SRAM], &leader_buffer[bank], length) == 0;
}

typedef struct {
    const char *name;
    uint8_t mbc;
    uint8_t sram_size;
    uint32_t size;
} cartridge_t;

static const cartridge_t cartridges[] = {
    { "MBC1 8kB",           0x03, 2, 0x2000 },
    { "MBC1 no SRAM",       0x01, 0, 0 },
    { "MBC1 2kB",           0x03, 1, 0 },
    { "MBC2 512B",          0x06, 0, 0x200 },
    { "MBC3 32kB",          0x13, 3, 0x8000 },
    { "MBC3+RTC 32kB",      0x10, 3, 0x8000 },
    { "MBC5 128kB",         0x1B, 4, 0x20000 },
    { "MBC5 64kB",          0x1B, 5, 0x10000 },
    { "MBC5 rumble 32kB",   0x1E, 3, 0x8000 },
    { "GB Camera 128kB",    0xFC, 4, 0x20000 },
    { "ROM only",           0x00, 0, 0 },
    { "MBC6 (unsupported)", 0x20, 4, 0 },
};

static void test_transfers(void) {
    for (size_t c = 0; c < sizeof(cartridges) / sizeof(*cartridges); ++c) {
        const cartridge_t *cart = &cartridges[c];

        printf("backup  %s\n", cart->name);
        start_worker(cart->mbc, cart->sram_size, 1 + c);
        memset(leader_buffer, 0, SAVE_SIZE);
        leader_result_t r = leader_transfer(false);
        join_worker();
        CHECK(r.result == LINK_PACKET_OK, "result %d at packet %d", r.result, r.failed_packet);
        CHECK(r.size == cart->size, "size %u, want %u", r.size, cart->size);
        CHECK(backup_matches(r.size), "data differs");
        CHECK(worker_ok, "worker failed");

        printf("restore %s\n", cart->name);
        start_worker(cart->mbc, cart->sram_size, 100 + c);
        srand(200 + c);
        for (int i = 0; i < SAVE_SIZE; ++i) {
            leader_buffer[i] = rand() & 0xFF;
        }
        r = leader_transfer(true);
        join_worker();
        CHECK(r.result == LINK_PACKET_OK, "result %d at packet %d", r.result, r.failed_packet);
        CHECK(r.size == cart->size, "size %u, want %u", r.size, cart->size);
        CHECK(restore_matches(r.size), "data differs");
        CHECK(worker_ok, "worker failed");
    }
}

#define EXCHANGES_PER_PACKET    (2 + LINK_PACKET_SIZE + 1)
// Third data byte of packet 3
#define PACKET_3                (3 * EXCHANGES_PER_PACKET + 1)
#define PACKET_3_DATA           (PACKET_3 + 2 + 2)

static void test_errors(void) {
    printf("backup  data corrupted on its way to leader\n");
    start_worker(0x03, 2, 7);
    corrupt_to_leader = PACKET_3_DATA;
    leader_result_t r = leader_transfer(false);
    join_worker();
    CHECK(r.result == LINK_PACKET_ERROR_CHECKSUM && r.failed_packet == 3,
          "result %d at packet %d", r.result, r.failed_packet);
    CHECK(!worker_ok, "worker did not fail");

    printf("restore data corrupted on its way to worker\n");
    start_worker(0x03, 2, 8);
    corrupt_to_worker = PACKET_3_DATA;
    r = leader_transfer(true);
    join_worker();
    CHECK(r.result == LINK_PACKET_ERROR_CHECKSUM && r.failed_packet == 3,
          "result %d at packet %d", r.result, r.failed_packet);
    CHECK(!worker_ok, "worker did not fail");

    printf("restore packet number corrupted on its way to worker\n");
    start_worker(0x03, 2, 9);
    corrupt_to_worker = PACKET_3;
    r = leader_transfer(true);
    join_worker();
    CHECK(r.result != LINK_PACKET_OK && r.failed_packet == 3,
          "result %d at packet %d", r.result, r.failed_packet);
    CHECK(!worker_ok, "worker did not fail");

    printf("backup  packet number corrupted on its way to leader\n");
    start_worker(0x03, 2, 10);
    corrupt_to_leader = PACKET_3 + 1;
    r = leader_transfer(false);
    join_worker();
    CHECK(r.result == LINK_PACKET_ERROR_NUMBER && r.failed_packet == 3,
          "result %d at packet %d", r.result, r.failed_packet);
    CHECK(!worker_ok, "worker did not fail");

    printf("sync    worker not answering\n");
    reset_link();
    CHECK(!leader_sync(3), "sync succeeded");
    CHECK(exchange_count == 3, "exchanges %u", exchange_count);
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
