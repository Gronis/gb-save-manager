// gba-companion: the worker for GBA cartridges. gba-save-manager (the leader)
// sends it to a 2nd GBA by multiboot. It backs up or restores the save of the
// GBA cartridge in that GBA, over a GBC link cable.
//
// It works, looks and talks like gb-companion (gb-companion/src/main.c) does
// as the worker, so the leader treats both the same way. The differences come
// from the cartridges: GBA saves have other types and sizes, and can only be
// read and written as a whole (see link_protocol.h).

#include <stdbool.h>
#include <stddef.h>
#include "hardware.h"
#include "screen.h"
#include "link.h"
#include "link_transfer.h"
#include "idle.h"
#include "flash.h"
#include "save.h"
#include "messages.h"
#include "worker_protocol.h"

// Frames the cartridge must be in with the same header before looking for
// its save type, as inserting it takes a moment
#define CARTRIDGE_STABLE_FRAMES     30

// The whole save is kept here: read completely before sending it, and
// received completely before writing it. Reading and writing the cartridge
// can then never delay the link.
static uint8_t save_buffer[SAVE_MAX_SIZE] __attribute__((section(".ewram_bss"), aligned(4)));

static bool has_cartridge;
static uint8_t save_type;
// Whether the last byte from the leader was a sync byte. Like gb-companion's
// link cable state, it only changes when a byte comes: the leader sends none
// while it shows another screen (e.g. asks before a restore).
static bool linked;
// Draw the messages again
static bool state_changed = true;

static void run_transfer(void);

// Answer the leader while idle, like gb-companion's main loop with
// send_detect_link_cable_packet and wait_for_other_device. The idle function
// (idle.h), so it runs over and over while waiting for the screen or searching
// the cartridge. Starts the transfer right away when the leader asks for it:
// the leader sends the header ~1ms later.
static void serve_link(void) {
    if (!link_done()) {
        return;
    }
    uint8_t received = link_received();
    linked = received == LINK_MAGIC_BYTE_SYNC || received == (uint8_t)~LINK_MAGIC_BYTE_SYNC;
    if (worker_is_sync(received, has_cartridge)) {
        run_transfer();
    }
    link_send(worker_idle_answer(has_cartridge));
}

static uint16_t packets;

// Progress before each packet but the first, and the last packet's data
static void render_packets_done(uint16_t done) {
    if (done > 0) {
        render_progress(done, packets);
        render_data_tile(&save_buffer[(done - 1) * LINK_PACKET_SIZE]);
    }
}

// Like the transfer part of gb-companion's main. Returns only if the leader
// stopped before the transfer started.
static void run_transfer(void) {
    link_header_t own = {
        .device_mode = LINK_DEVICE_MODE_AGB,
        .transfer_mode = LINK_TRANSFER_MODE_NO_ACTION,
        .mbc = LINK_MBC_GBA_CARTRIDGE,
        .rom_size = save_type == SAVE_FLASH_64K || save_type == SAVE_FLASH_128K ? flash_id() >> 8 : 0,
        .sram_size = save_type,
    };
    link_header_t leader;
    if (!worker_exchange_header(&own, &leader)) {
        return;
    }
    bool restore = (leader.transfer_mode & LINK_TRANSFER_MODE_RESTORE) != 0;
    bool backup = (leader.transfer_mode & LINK_TRANSFER_MODE_BACKUP) != 0;
    if (!restore && !backup) {
        return;
    }

    clear_message();
    render_message(restore ? message_restoring_save : message_backing_up_save);
    render_progress_bar();
    if (restore) {
        save_type = save_check_before_restore(save_type);
    }
    uint32_t size = save_size(save_type);
    if (backup) {
        save_read(save_type, save_buffer, size);
    }
    if (size != 0) {
        render_save_size(size);
    }
    if (!worker_answer_poll(LINK_PREPARED | save_type) || size == 0) {
        // Back to waiting, the leader shows why
        clear_save_size();
        state_changed = true;
        return;
    }

    // Like ram_fn_perform_transfer: stops at the first error
    link_transfer_t transfer = { .is_leader = false, .receiving = restore,
                                 .waiting = render_packets_done };
    packets = size / LINK_PACKET_SIZE;
    bool ok = true;
    for (uint16_t packet = 0; packet < packets && ok; ++packet) {
        ok = link_transfer_packet(&transfer, packet, &save_buffer[packet * LINK_PACKET_SIZE]) ==
             LINK_PACKET_OK;
    }
    if (ok) {
        render_packets_done(packets);
    }
    if (restore && ok) {
        // Takes up to ~10s (8kB EEPROM)
        clear_message_below_first_row();
        render_message(message_writing_save);
        uint8_t written = save_write(save_type, save_buffer, size);
        worker_answer_poll(LINK_DONE | written);
        ok = written == SAVE_OK;
    }

    clear_message_below_first_row();
    render_message(ok ? message_transfer_done : message_transfer_error);

    // User has to turn off console here
    while (true);
}

int main(void) {
    REG_WAITCNT = WAITCNT_GAME;
    screen_init_zoomed();
    render_message(message_header);
    link_worker_init();

    bool link_state = false;
    bool answering = false;
    uint32_t cartridge_id = 0;
    int stable_frames = 0;
    // A cartridge in already (the 2nd GBA started with START + SELECT held)
    // is checked right away, before answering the leader at all: the leader
    // would ask for a cartridge while there is one.
    bool booted_with_cartridge = save_cartridge_id() != 0;

    while (true) {
        screen_wait_vblank();

        // A cartridge counts once it was in for a while and its save type is
        // known. Removing it counts right away.
        uint32_t id = save_cartridge_id();
        if (id != cartridge_id) {
            cartridge_id = id;
            stable_frames = 0;
            if (has_cartridge) {
                has_cartridge = false;
                save_type = SAVE_NONE;
                state_changed = true;
                render_message(message_cartridge_state_error);
            }
        }
        if (id != 0 && !has_cartridge &&
            (booted_with_cartridge || ++stable_frames >= CARTRIDGE_STABLE_FRAMES)) {
            clear_message();
            render_message(message_checking_cartridge);
            state_changed = true;
            save_type = save_detect();
            if (save_cartridge_id() == id) {
                has_cartridge = true;
                render_message(message_cartridge_state_ok);
            }
        }
        booted_with_cartridge = false;
        if (!answering) {
            answering = true;
            link_send(worker_idle_answer(has_cartridge));
            idle_set(serve_link);
        }

        if (link_state != linked) {
            link_state = linked;
            state_changed = true;
            render_message(link_state ? message_link_cable_state_ok : message_link_cable_state_error);
        }

        if (state_changed) {
            state_changed = false;
            clear_message();
            if (!has_cartridge) {
                render_message(message_insert_gba_cartridge);
            } else if (!link_state) {
                render_message(message_insert_gbc_link_cable);
            } else {
                render_message(message_waiting_for_leader);
            }
        }
    }
}
