#include <stdbool.h>
#include "gb_mode.h"
#include "hardware.h"
#include "flash.h"
#include "ui.h"
#include "input.h"
#include "multiboot.h"
#include "gb_link.h"
#include "gb_protocol.h"
#include "gb_companion_mb_bin.h"

// Frames between looking for a 2nd GBA that waits for multiboot. This never
// stops while waiting, also not while gb-companion answers: gb-companion can
// see the cartridge and answer just before the 2nd GBA reboots from
// inserting it. The probe words (6200h) can not be mistaken for the AAh or
// 55h sync bytes of gb-companion, whatever bit they are received from.
#define MULTIBOOT_PROBE_INTERVAL    5

// Frames in a row gb-companion must answer before its cartridge counts as
// ready, so an insert that ends in a reboot is not taken for a ready one
#define COMPANION_READY_FRAMES      30

// Frames in a row without answer before a ready gb-companion counts as gone.
// Single missed answers are allowed while gb-companion is busy.
#define COMPANION_LOST_FRAMES       30

// Bytes sent to wait for gb-companion when starting a transfer. One byte
// takes about one gap (~1ms), so this is ~2s.
#define SYNC_ATTEMPTS               2000

// gb-companion draws its screen after the header, before it is ready for
// the first packet. The leader GB waits ~120ms plus its own drawing.
#define FRAMES_BEFORE_TRANSFER      30

// Last probe replies are shown here, for debugging the link
#define DEBUG_X                     120

#define INFO_Y                      UI_PROMPT_Y
#define PROGRESS_Y                  (UI_PROMPT_Y + 3 * LINE_HEIGHT)
#define PACKET_Y                    (PROGRESS_Y + LINE_HEIGHT + 2)

// The whole save is kept here: received completely before writing it to
// save memory, and read completely from save memory before sending it.
// FLASH erase and write times can then never delay the link.
static uint8_t save_buffer[GB_MAX_SAVE_SIZE] __attribute__((section(".ewram_bss"), aligned(4)));

typedef enum {
    ACTION_CANCEL,
    ACTION_BACKUP,
    ACTION_RESTORE,
} action_t;

static const char *const multiboot_errors[] = {
    [MULTIBOOT_ERROR_IMAGE]         = "Bad image",
    [MULTIBOOT_ERROR_CLIENTS]       = "Confirm client",
    [MULTIBOOT_ERROR_HEADER]        = "Send header",
    [MULTIBOOT_ERROR_HEADER_DONE]   = "Header done",
    [MULTIBOOT_ERROR_RECONFIRM]     = "Confirm client again",
    [MULTIBOOT_ERROR_PALETTE]       = "Palette",
    [MULTIBOOT_ERROR_HANDSHAKE]     = "Handshake",
    [MULTIBOOT_ERROR_TRANSFER]      = "Transfer",
};

// "MB" is the last reply to a multiboot probe (7202 = BIOS waiting for an image),
// "GB" the last reply to a gb-companion probe (AA or 55 = gb-companion ready).
static void draw_debug(uint16_t multiboot_reply, uint8_t gb_reply) {
    screen_fill_rect(DEBUG_X, UI_HELP_Y, SCREEN_WIDTH - DEBUG_X, LINE_HEIGHT, COLOR_BACKGROUND);
    int x = screen_draw_text(DEBUG_X, UI_HELP_Y, "MB ", COLOR_TEXT_DISABLED);
    x = screen_draw_hex(x, UI_HELP_Y, multiboot_reply, 4, COLOR_TEXT_DISABLED);
    x = screen_draw_text(x, UI_HELP_Y, " GB ", COLOR_TEXT_DISABLED);
    screen_draw_hex(x, UI_HELP_Y, gb_reply, 2, COLOR_TEXT_DISABLED);
}

static void draw_multiboot_error(multiboot_result_t result, const multiboot_error_t *error) {
    ui_clear_error();
    int y = UI_ERROR_Y;
    int x = screen_draw_text(UI_MARGIN_X, y, "Last error: ", COLOR_TEXT);
    screen_draw_text(x, y, multiboot_errors[result], COLOR_TEXT);
    if (result != MULTIBOOT_ERROR_IMAGE && result != MULTIBOOT_ERROR_TRANSFER) {
        y += LINE_HEIGHT;
        x = screen_draw_text(UI_MARGIN_X, y, "Sent ", COLOR_TEXT);
        x = screen_draw_hex(x, y, error->sent, 4, COLOR_TEXT);
        x = screen_draw_text(x, y, " Want ", COLOR_TEXT);
        x = screen_draw_hex(x, y, error->expected, 4, COLOR_TEXT);
        x = screen_draw_text(x, y, " Got ", COLOR_TEXT);
        screen_draw_hex(x, y, error->received, 4, COLOR_TEXT);
    }
}

// Send gb-companion to the 2nd GBA and wait until it has a GB cartridge.
// Inserting the cartridge often reboots the 2nd GBA, so whenever its BIOS
// waits for multiboot again, gb-companion is sent again without asking.
// Returns what the user chose once the cartridge is ready.
static action_t wait_for_worker(void) {
    ui_title("GB / GBC cartridge");
    ui_line(UI_PROMPT_Y, "Connect a GBC link cable to a 2nd");
    ui_line(UI_PROMPT_Y + LINE_HEIGHT, "GBA. Turn it on without cartridge.");
    ui_line(UI_PROMPT_Y + 2 * LINE_HEIGHT, "Insert the GB cartridge when the");
    ui_line(UI_PROMPT_Y + 3 * LINE_HEIGHT, "2nd GBA shows its screen.");
    ui_help("B: Cancel");
    ui_status("Waiting for 2nd GBA...", "");

    int send_count = 0;
    int probe_timer = 0;
    bool companion_ready = false;
    int frames_with_reply = 0;
    int frames_without_reply = 0;
    uint16_t multiboot_reply = 0;
    uint8_t gb_reply = 0;

    input_update();
    while (true) {
        screen_wait_vblank();
        uint16_t pressed = input_update();
        if (pressed & KEY_B) {
            return ACTION_CANCEL;
        }
        if (companion_ready && (pressed & KEY_A)) {
            return ACTION_BACKUP;
        }
        if (companion_ready && (pressed & KEY_START)) {
            return ACTION_RESTORE;
        }

        if (gb_link_probe(&gb_reply)) {
            frames_without_reply = 0;
            if (!companion_ready && ++frames_with_reply >= COMPANION_READY_FRAMES) {
                companion_ready = true;
                ui_clear_error();
                ui_status("GB cartridge ready!", "A: Backup save   Start: Restore save");
            }
        } else {
            frames_with_reply = 0;
            if (companion_ready && ++frames_without_reply >= COMPANION_LOST_FRAMES) {
                // A reboot with the cartridge in starts the GB game, which
                // can not be multibooted
                companion_ready = false;
                ui_status("Lost the 2nd GBA. If it runs the GB",
                          "game, remove it and restart the GBA.");
            }
        }

        if (++probe_timer < MULTIBOOT_PROBE_INTERVAL) {
            continue;
        }
        probe_timer = 0;
        bool bios_waiting = multiboot_probe(&multiboot_reply);
        draw_debug(multiboot_reply, gb_reply);
        if (!bios_waiting) {
            continue;
        }

        companion_ready = false;
        frames_with_reply = 0;
        ui_status("Sending...", "");
        multiboot_error_t error;
        multiboot_result_t result = multiboot_send(gb_companion_mb, gb_companion_mb_length, &error);
        if (result == MULTIBOOT_OK) {
            send_count++;
            ui_clear_error();
            ui_status("Sent! Insert the GB cartridge.", "");
            int x = screen_draw_text(UI_MARGIN_X, UI_STATUS_Y + LINE_HEIGHT, "Times sent: ", COLOR_TEXT);
            screen_draw_hex(x, UI_STATUS_Y + LINE_HEIGHT, send_count, 2, COLOR_TEXT);
        } else {
            ui_status("Send failed, retrying...", "");
            draw_multiboot_error(result, &error);
        }
    }
}

// Show a failure and wait for B
static void fail(const char *line1, const char *line2) {
    ui_status(line1, line2);
    ui_help("B: Back to menu");
    ui_wait_key(KEY_B);
}

// The save memory of this flash cart must be 128kB FLASH (see main.c)
static bool check_save_memory(const char *title) {
    ui_title(title);
    ui_status("Checking save memory...", "");
    if (flash_init() == FLASH_SIZE_128K) {
        return true;
    }
    ui_line(UI_PROMPT_Y, "The save memory of this flash cart");
    ui_line(UI_PROMPT_Y + LINE_HEIGHT, "is not 128kB FLASH. Set the save");
    ui_line(UI_PROMPT_Y + 2 * LINE_HEIGHT, "type of this ROM to FLASH 128K/1M.");
    ui_clear_lines(UI_STATUS_Y, 2);
    int x = screen_draw_text(UI_MARGIN_X, UI_STATUS_Y, "Save memory ID: ", COLOR_TEXT);
    screen_draw_hex(x, UI_STATUS_Y, flash_id(), 4, COLOR_TEXT);
    ui_help("B: Back to menu");
    ui_wait_key(KEY_B);
    return false;
}

static bool is_empty(const uint8_t *data, uint32_t len) {
    for (uint32_t i = 0; i < len; ++i) {
        if (data[i] != 0xFF) {
            return false;
        }
    }
    return true;
}

// Read the save to restore, and ask before overwriting the cartridge save
static bool confirm_restore(void) {
    ui_status("Reading save memory...", "");
    flash_read(0, save_buffer, GB_MAX_SAVE_SIZE);

    ui_line(UI_PROMPT_Y, "The save on the GB cartridge will be");
    ui_line(UI_PROMPT_Y + LINE_HEIGHT, "replaced with the save of this ROM");
    ui_line(UI_PROMPT_Y + 2 * LINE_HEIGHT, "on the flash cart.");
    ui_clear_lines(UI_STATUS_Y, 2);
    if (is_empty(save_buffer, GB_MAX_SAVE_SIZE)) {
        ui_error("Warning: the save of this ROM is", "empty! The cartridge save is lost.");
    }
    ui_help("A: Restore   B: Cancel");
    return ui_wait_key(KEY_A | KEY_B) == KEY_A;
}

static void draw_size(int x, int y, uint32_t size) {
    if (size >= 1024) {
        x = screen_draw_dec(x, y, size / 1024, COLOR_TEXT);
        screen_draw_text(x, y, " kB", COLOR_TEXT);
    } else {
        x = screen_draw_dec(x, y, size, COLOR_TEXT);
        screen_draw_text(x, y, " bytes", COLOR_TEXT);
    }
}

static void draw_cartridge_info(const gb_header_t *worker, uint32_t size) {
    ui_clear_lines(INFO_Y, 2);
    int x = screen_draw_text(UI_MARGIN_X, INFO_Y, "Cartridge type ", COLOR_TEXT);
    x = screen_draw_hex(x, INFO_Y, worker->mbc, 2, COLOR_TEXT);
    x = screen_draw_text(x, INFO_Y, ", RAM size ", COLOR_TEXT);
    screen_draw_hex(x, INFO_Y, worker->sram_size, 2, COLOR_TEXT);
    x = screen_draw_text(UI_MARGIN_X, INFO_Y + LINE_HEIGHT, "Save size: ", COLOR_TEXT);
    draw_size(x, INFO_Y + LINE_HEIGHT, size);
}

static void draw_packet(uint16_t packet, uint16_t packets) {
    ui_clear_lines(PACKET_Y, 1);
    int x = screen_draw_text(UI_MARGIN_X, PACKET_Y, "Packet ", COLOR_TEXT);
    x = screen_draw_dec(x, PACKET_Y, packet, COLOR_TEXT);
    x = screen_draw_text(x, PACKET_Y, " of ", COLOR_TEXT);
    screen_draw_dec(x, PACKET_Y, packets, COLOR_TEXT);
}

// The time between bytes can be changed during the transfer, to find out
// how fast gb-companion can go on real hardware
static void draw_gap(void) {
    ui_clear_lines(UI_HELP_Y, 1);
    int x = screen_draw_text(UI_MARGIN_X, UI_HELP_Y, "L/R: Slower/faster, gap ", COLOR_TEXT);
    x = screen_draw_dec(x, UI_HELP_Y, gb_link_gap() * 61, COLOR_TEXT);
    screen_draw_text(x, UI_HELP_Y, "us", COLOR_TEXT);
}

static void handle_gap_keys(void) {
    uint16_t pressed = input_update();
    uint16_t gap = gb_link_gap();
    if ((pressed & KEY_L) && gap < GB_LINK_GAP_MAX) {
        gb_link_set_gap(gap + 1);
        draw_gap();
    }
    if ((pressed & KEY_R) && gap > GB_LINK_GAP_MIN) {
        gb_link_set_gap(gap - 1);
        draw_gap();
    }
}

static void run_transfer(action_t action) {
    bool restore = action == ACTION_RESTORE;
    uint8_t mode = restore ? GB_TRANSFER_MODE_RESTORE : GB_TRANSFER_MODE_BACKUP;

    ui_clear_lines(UI_PROMPT_Y, 5);
    ui_clear_error();
    ui_help("");
    ui_status("Connecting to the 2nd GBA...", "");
    gb_link_set_gap(GB_LINK_GAP_DEFAULT);
    if (!gb_sync(SYNC_ATTEMPTS)) {
        fail("The 2nd GBA did not answer.", "Restart it and try again.");
        return;
    }

    gb_header_t leader = gb_leader_header(mode);
    gb_header_t worker = gb_exchange_header(&leader);
    uint16_t packets = gb_packet_count(&worker);
    uint32_t size = packets * GB_PACKET_SIZE;
    draw_cartridge_info(&worker, size);
    if (packets == 0) {
        fail("This cartridge has no save, or its", "type is not supported.");
        return;
    }

    ui_status(restore ? "Restoring save..." : "Backing up save...", "");
    for (int i = 0; i < FRAMES_BEFORE_TRANSFER; ++i) {
        screen_wait_vblank();
    }

    draw_gap();
    input_update();
    ui_progress(PROGRESS_Y, 0, packets);
    for (uint16_t packet = 0; packet < packets; ++packet) {
        gb_packet_result_t result = gb_transfer_packet(
            packet, &save_buffer[packet * GB_PACKET_SIZE], restore);
        if (result != GB_PACKET_OK) {
            ui_help("");
            int x = screen_draw_text(UI_MARGIN_X, UI_ERROR_Y, "Failed at packet ", COLOR_TEXT);
            screen_draw_dec(x, UI_ERROR_Y, packet, COLOR_TEXT);
            fail("Transfer failed: the data did not",
                 result == GB_PACKET_ERROR_CHECKSUM ? "match (checksum)." : "match (packet number).");
            return;
        }
        ui_progress(PROGRESS_Y, packet + 1, packets);
        draw_packet(packet + 1, packets);
        handle_gap_keys();
        // Never wait for the screen here, gb-companion is waiting for us
        screen_present_if_vblank();
    }
    ui_help("");

    if (!restore) {
        ui_status("Erasing save memory...", "");
        if (!flash_erase()) {
            fail("Could not erase the save memory.", "");
            return;
        }
        ui_status("Writing save memory...", "");
        if (!flash_write(0, save_buffer, size)) {
            fail("Could not write the save memory.", "");
            return;
        }
        ui_status("Checking save memory...", "");
        int32_t mismatch = flash_verify(0, save_buffer, size);
        if (mismatch >= 0) {
            int x = screen_draw_text(UI_MARGIN_X, UI_ERROR_Y, "First difference at ", COLOR_TEXT);
            screen_draw_hex(x, UI_ERROR_Y, mismatch, 5, COLOR_TEXT);
            fail("The save memory does not match", "what was received.");
            return;
        }
        ui_status("Backup done!", "");
        ui_error("Start another game from the flash cart",
                 "before using the save file.");
    } else {
        ui_status("Restore done!", "");
    }
    ui_help("B: Back to menu");
    ui_wait_key(KEY_B);
}

void run_gb_mode(void) {
    while (true) {
        action_t action = wait_for_worker();
        if (action == ACTION_CANCEL) {
            return;
        }
        const char *title = action == ACTION_RESTORE ? "Restore GB save" : "Back up GB save";
        if (!check_save_memory(title)) {
            return;
        }
        // gb-companion keeps waiting for the leader, so going back to
        // waiting is fine if the restore is not confirmed
        if (action == ACTION_RESTORE && !confirm_restore()) {
            continue;
        }
        run_transfer(action);
        return;
    }
}
