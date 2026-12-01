// Tests the leader protocol (src/leader_protocol.c) against gba-companion's
// worker side (gba-companion/src/worker_protocol.c), both as they are, on a
// computer.
//
// They run in two threads, joined by a model of the link: the worker loads a
// byte (link_send) and waits (link_receive); the leader's link_exchange swaps
// its byte with the loaded one. When the worker has not loaded a byte in time,
// the leader gets FFh and the worker never sees the byte, like on hardware.

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "leader_protocol.h"
#include "link.h"
#include "link_transfer.h"
#include "save.h"
#include "worker_protocol.h"

#define NOT_LOADED          0xFF

// How long the leader waits for the worker to load a byte before the
// exchange counts as missed. Long, so slow test machines do not miss bytes.
#define LOAD_WAIT_MS        200

///////////////////////////////////////////////////////////////////////////////
// Link model
///////////////////////////////////////////////////////////////////////////////

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static bool loaded;             // Worker loaded a byte that was not exchanged yet
static bool exchanged;          // The loaded byte was exchanged
static uint8_t worker_byte;
static uint8_t leader_byte;
static uint32_t exchange_count;
static uint32_t corrupt_to_leader;  // Exchange whose byte to the leader flips a bit, 0 = none
static uint32_t corrupt_to_worker;  // Exchange whose byte to the worker flips a bit, 0 = none
static uint32_t lost_exchange;      // Exchange the worker misses, 0 = none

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
    loaded = false;
    exchanged = false;
    exchange_count = 0;
    corrupt_to_leader = 0;
    corrupt_to_worker = 0;
    lost_exchange = 0;
    pthread_mutex_unlock(&mutex);
}

uint32_t link_exchange(uint32_t data, int bits, uint16_t gap) {
    (void)bits;
    (void)gap;
    struct timespec ts;
    deadline(&ts, LOAD_WAIT_MS);
    pthread_mutex_lock(&mutex);
    exchange_count++;
    while (!loaded) {
        if (pthread_cond_timedwait(&changed, &mutex, &ts) == ETIMEDOUT) {
            break;
        }
    }
    uint8_t reply = NOT_LOADED;
    if (loaded && exchange_count != lost_exchange) {
        reply = worker_byte;
        if (exchange_count == corrupt_to_leader) {
            reply ^= 0x01;
        }
        leader_byte = exchange_count == corrupt_to_worker ? data ^ 0x01 : data;
        loaded = false;
        exchanged = true;
        pthread_cond_broadcast(&changed);
    }
    pthread_mutex_unlock(&mutex);
    return reply;
}

void link_send(uint8_t byte) {
    pthread_mutex_lock(&mutex);
    worker_byte = byte;
    loaded = true;
    exchanged = false;
    pthread_cond_broadcast(&changed);
    pthread_mutex_unlock(&mutex);
}

bool link_done(void) {
    pthread_mutex_lock(&mutex);
    bool done = exchanged;
    pthread_mutex_unlock(&mutex);
    return done;
}

uint8_t link_received(void) {
    pthread_mutex_lock(&mutex);
    uint8_t byte = leader_byte;
    pthread_mutex_unlock(&mutex);
    return byte;
}

// Shorter than on hardware (~2s), to keep the tests fast
bool link_receive(uint8_t *byte) {
    struct timespec ts;
    deadline(&ts, 1000);
    pthread_mutex_lock(&mutex);
    while (!exchanged) {
        if (pthread_cond_timedwait(&changed, &mutex, &ts) == ETIMEDOUT) {
            pthread_mutex_unlock(&mutex);
            return false;
        }
    }
    *byte = leader_byte;
    pthread_mutex_unlock(&mutex);
    return true;
}

///////////////////////////////////////////////////////////////////////////////
// Worker, following serve_link and run_transfer of gba-companion/src/main.c
///////////////////////////////////////////////////////////////////////////////

typedef struct {
    bool has_cartridge;
    uint8_t save_type;              // Found while idle
    uint8_t restore_save_type;      // Found before a restore (EEPROM size)
    uint8_t write_result;           // Of writing the save
    int prepare_ms;                 // Time to read the save, or check it
    uint8_t cartridge[SAVE_MAX_SIZE];
    // Results
    bool transferred;
    link_packet_t result;
    uint8_t buffer[SAVE_MAX_SIZE];
} worker_t;

static worker_t worker;

// Returns true when done, false to go back to waiting
static bool worker_run_transfer(void) {
    link_header_t own = {
        .device_mode = LINK_DEVICE_MODE_AGB,
        .transfer_mode = LINK_TRANSFER_MODE_NO_ACTION,
        .mbc = LINK_MBC_GBA_CARTRIDGE,
        .rom_size = 0,
        .sram_size = worker.save_type,
    };
    link_header_t leader;
    if (!worker_exchange_header(&own, &leader)) {
        return false;
    }
    bool restore = (leader.transfer_mode & LINK_TRANSFER_MODE_RESTORE) != 0;
    uint8_t type = restore ? worker.restore_save_type : worker.save_type;
    uint32_t size = save_size(type);
    if (!restore) {
        memcpy(worker.buffer, worker.cartridge, size);
    }
    if (worker.prepare_ms > 0) {
        struct timespec ts = { 0, worker.prepare_ms * 1000000L };
        nanosleep(&ts, NULL);
    }
    if (!worker_answer_poll(LINK_PREPARED | type) || size == 0) {
        return false;
    }
    worker.transferred = true;
    link_transfer_t transfer = { .is_leader = false, .receiving = restore };
    worker.result = LINK_PACKET_OK;
    for (uint32_t i = 0; i < size / LINK_PACKET_SIZE && worker.result == LINK_PACKET_OK; ++i) {
        worker.result = link_transfer_packet(&transfer, i, &worker.buffer[i * LINK_PACKET_SIZE]);
    }
    if (restore && worker.result == LINK_PACKET_OK) {
        if (worker.write_result == SAVE_OK) {
            memcpy(worker.cartridge, worker.buffer, size);
        }
        worker_answer_poll(LINK_DONE | worker.write_result);
    }
    return true;
}

static void *worker_main(void *arg) {
    (void)arg;
    link_send(worker_idle_answer(worker.has_cartridge));
    while (true) {
        uint8_t byte;
        if (!link_receive(&byte)) {
            return NULL;    // Leader done
        }
        if (worker_is_sync(byte, worker.has_cartridge) && worker_run_transfer()) {
            return NULL;
        }
        link_send(worker_idle_answer(worker.has_cartridge));
    }
}

///////////////////////////////////////////////////////////////////////////////
// Tests
///////////////////////////////////////////////////////////////////////////////

static int failures;
static uint8_t leader_buffer[SAVE_MAX_SIZE];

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

static pthread_t worker_thread;

static void start_worker(bool has_cartridge, uint8_t type) {
    reset_link();
    memset(&worker, 0, sizeof(worker));
    worker.has_cartridge = has_cartridge;
    worker.save_type = type;
    worker.restore_save_type = type;
    worker.write_result = SAVE_OK;
    fill_random(worker.cartridge, sizeof(worker.cartridge), 1);
    pthread_create(&worker_thread, NULL, worker_main, NULL);
}

static void join_worker(void) {
    pthread_join(worker_thread, NULL);
}

typedef struct {
    int failed_packet;          // -1 if none
    link_packet_t result;
    uint32_t size;
    uint8_t save_type;
    uint8_t done;               // Result of writing the save
    bool answered;
} leader_result_t;

// Like run_transfer in src/save_mode.c
static leader_result_t leader_transfer(bool restore) {
    leader_result_t r = { -1, LINK_PACKET_OK, 0, SAVE_NONE, 0xEE, false };
    if (!leader_sync(100)) {
        return r;
    }
    link_header_t own = leader_header(restore ? LINK_TRANSFER_MODE_RESTORE : LINK_TRANSFER_MODE_BACKUP);
    link_header_t worker_header = leader_exchange_header(&own);
    if (!leader_is_gba_cartridge(&worker_header) ||
        !leader_poll(LINK_PREPARED, 100, &worker_header.sram_size)) {
        return r;
    }
    r.save_type = worker_header.sram_size;
    r.size = leader_save_size(&worker_header);
    for (uint32_t i = 0; i < r.size / LINK_PACKET_SIZE; ++i) {
        link_transfer_t transfer = { .is_leader = true, .gap = leader_gap(), .receiving = !restore };
        r.result = link_transfer_packet(&transfer, i, &leader_buffer[i * LINK_PACKET_SIZE]);
        if (r.result != LINK_PACKET_OK) {
            r.failed_packet = i;
            r.answered = true;
            return r;
        }
    }
    r.answered = !restore || leader_poll(LINK_DONE, 100, &r.done);
    return r;
}

static const uint8_t save_types[] = {
    SAVE_SRAM_32K, SAVE_FLASH_64K, SAVE_FLASH_128K, SAVE_EEPROM_512, SAVE_EEPROM_8K,
};

static void test_probe(void) {
    printf("probe\n");
    start_worker(false, SAVE_NONE);
    uint8_t reply;
    leader_probe_t state = leader_probe(&reply);
    CHECK(state == LEADER_NO_CARTRIDGE, "state %d reply %02X", state, reply);
    // No transfer without cartridge
    CHECK(!leader_sync(20), "synced without cartridge");
    join_worker();

    start_worker(true, SAVE_FLASH_64K);
    state = leader_probe(&reply);
    CHECK(state == LEADER_CARTRIDGE, "state %d reply %02X", state, reply);
    join_worker();
}

static void test_transfers(void) {
    for (size_t t = 0; t < sizeof(save_types); ++t) {
        for (int restore = 0; restore < 2; ++restore) {
            uint8_t save_type = save_types[t];
            uint32_t size = save_size(save_type);
            printf("%s type %d (%u bytes)\n", restore ? "restore" : "backup", save_type, size);
            fill_random(leader_buffer, sizeof(leader_buffer), 2);
            start_worker(true, save_type);
            uint8_t reply;
            leader_probe(&reply);
            leader_result_t r = leader_transfer(restore);
            join_worker();
            CHECK(r.failed_packet == -1 && r.answered, "failed at %d with %d", r.failed_packet, r.result);
            CHECK(r.save_type == save_type && r.size == size, "type %d size %u", r.save_type, r.size);
            CHECK(worker.transferred && worker.result == LINK_PACKET_OK, "worker result %d", worker.result);
            if (restore) {
                CHECK(r.done == SAVE_OK, "done result %d", r.done);
            }
            CHECK(memcmp(worker.cartridge, leader_buffer, size) == 0, "data differs");
        }
    }
}

static void test_slow_worker(void) {
    printf("worker slow to read the save\n");
    start_worker(true, SAVE_SRAM_32K);
    worker.prepare_ms = 3 * LOAD_WAIT_MS;
    leader_result_t r = leader_transfer(false);
    join_worker();
    CHECK(r.failed_packet == -1 && r.size == 0x8000, "failed at %d, size %u", r.failed_packet, r.size);
    CHECK(memcmp(worker.cartridge, leader_buffer, 0x8000) == 0, "backup differs");
}

static void test_eeprom_size_found_before_restore(void) {
    printf("EEPROM size found before restore\n");
    fill_random(leader_buffer, sizeof(leader_buffer), 3);
    start_worker(true, SAVE_EEPROM_512);
    worker.restore_save_type = SAVE_EEPROM_8K;
    leader_result_t r = leader_transfer(true);
    join_worker();
    CHECK(r.failed_packet == -1 && r.answered, "failed at %d", r.failed_packet);
    CHECK(r.save_type == SAVE_EEPROM_8K && r.size == 0x2000, "type %d size %u", r.save_type, r.size);
    CHECK(memcmp(worker.cartridge, leader_buffer, 0x2000) == 0, "cartridge differs");
}

// Exchanges before the first packet: sync, 5 header bytes, prepared poll
#define FIRST_PACKET_EXCHANGE   8
#define EXCHANGES_PER_PACKET    (2 + LINK_PACKET_SIZE + 1)

static void test_errors(void) {
    printf("write error\n");
    start_worker(true, SAVE_FLASH_64K);
    worker.write_result = SAVE_ERROR_VERIFY;
    leader_result_t r = leader_transfer(true);
    join_worker();
    CHECK(r.failed_packet == -1 && r.answered, "failed at %d", r.failed_packet);
    CHECK(r.done == SAVE_ERROR_VERIFY, "done result %d", r.done);

    printf("byte corrupted on its way to the leader\n");
    start_worker(true, SAVE_SRAM_32K);
    corrupt_to_leader = FIRST_PACKET_EXCHANGE + 5 * EXCHANGES_PER_PACKET + 2 + 10;
    r = leader_transfer(false);
    join_worker();
    CHECK(r.failed_packet == 5 && r.result == LINK_PACKET_ERROR_CHECKSUM,
          "failed at %d with %d", r.failed_packet, r.result);
    CHECK(worker.result == LINK_PACKET_ERROR_CHECKSUM, "worker result %d", worker.result);

    printf("byte corrupted on its way to the worker\n");
    start_worker(true, SAVE_SRAM_32K);
    fill_random(leader_buffer, sizeof(leader_buffer), 4);
    corrupt_to_worker = FIRST_PACKET_EXCHANGE + 5 * EXCHANGES_PER_PACKET + 2 + 10;
    r = leader_transfer(true);
    join_worker();
    CHECK(r.failed_packet == 5 && r.result == LINK_PACKET_ERROR_CHECKSUM,
          "failed at %d with %d", r.failed_packet, r.result);
    CHECK(worker.result == LINK_PACKET_ERROR_CHECKSUM, "worker result %d", worker.result);
    CHECK(memcmp(worker.cartridge, leader_buffer, 0x8000) != 0, "save written");

    printf("byte missed by the worker\n");
    start_worker(true, SAVE_SRAM_32K);
    lost_exchange = FIRST_PACKET_EXCHANGE + 7 * EXCHANGES_PER_PACKET + 30;
    r = leader_transfer(true);
    join_worker();
    CHECK(r.failed_packet == 7, "failed at %d", r.failed_packet);
    CHECK(worker.result != LINK_PACKET_OK, "worker result %d", worker.result);

    printf("no save\n");
    start_worker(true, SAVE_NONE);
    r = leader_transfer(false);
    CHECK(r.failed_packet == -1 && r.size == 0, "failed at %d, size %u", r.failed_packet, r.size);
    // The worker went back to waiting
    uint8_t reply;
    leader_probe_t state = leader_probe(&reply);
    CHECK(state == LEADER_CARTRIDGE, "state %d reply %02X", state, reply);
    join_worker();
    CHECK(!worker.transferred, "worker transferred");
}

int main(void) {
    test_probe();
    test_transfers();
    test_slow_worker();
    test_eeprom_size_found_before_restore();
    test_errors();
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("All tests passed\n");
    return 0;
}
