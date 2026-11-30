#include <stdbool.h>
#include <stddef.h>
#include "gb_mode.h"
#include "hardware.h"
#include "flash.h"
#include "ui.h"
#include "input.h"
#include "multiboot.h"
#include "gb_link.h"
#include "gb_protocol.h"
#include "gb_companion_mb_bin.h"

// Frames between looking for a 2nd GBA that waits for multiboot. This goes on
// once gb-companion has a cartridge: gb-companion can see the cartridge and
// answer just before the 2nd GBA reboots from inserting it. The probe words
// (6200h) can not be mistaken for the AAh or 55h sync bytes of gb-companion,
// whatever bit they are received from. It pauses while gb-companion answers
// without cartridge: the BIOS can not be waiting then, and gb-companion would
// read the probe words and show the link as lost.
#define MULTIBOOT_PROBE_INTERVAL    5

// Frames in a row gb-companion must answer before its cartridge counts as
// ready, so an insert that ends in a reboot is not taken for a ready one
#define COMPANION_READY_FRAMES      30

// Frames in a row without answer before gb-companion counts as gone. Without
// cartridge it answers about once per screen update, and with a cartridge
// single missed answers are allowed while it is busy.
#define COMPANION_LOST_FRAMES       30

// Bytes sent to wait for gb-companion when starting a transfer. One byte
// takes about one gap (~1ms), so this is ~2s.
#define SYNC_ATTEMPTS               2000

// gb-companion draws its screen after the header, before it is ready for
// the first packet. The leader GB waits ~120ms plus its own drawing.
#define FRAMES_BEFORE_TRANSFER      30

// Last probe replies and send count are shown here, for debugging the link
#define DEBUG_X                     120

// Grey line with details on errors (chip ID, link words, cartridge type)
#define DETAIL_Y                    UI_ERROR_Y

#define INFO_Y                      UI_PROMPT_Y
#define PROGRESS_Y                  (UI_PROMPT_Y + 3 * LINE_HEIGHT)

// The whole save is kept here: received completely before writing it to
// save memory, and read completely from save memory before sending it.
// FLASH erase and write times can then never delay the link.
static uint8_t save_buffer[GB_MAX_SAVE_SIZE] __attribute__((section(".ewram_bss"), aligned(4)));

typedef enum {
    ACTION_CANCEL,
    ACTION_BACKUP,
    ACTION_RESTORE,
} action_t;

// Shown once the GB cartridge is ready
static const char *const action_labels[] = { "Backup SAVE", "Restore SAVE" };
static const action_t action_choices[] = { ACTION_BACKUP, ACTION_RESTORE };
#define ACTION_COUNT                2

static const char *const multiboot_errors[] = {
    [MULTIBOOT_ERROR_IMAGE]         = "Image",
    [MULTIBOOT_ERROR_CLIENTS]       = "Client",
    [MULTIBOOT_ERROR_HEADER]        = "Header",
    [MULTIBOOT_ERROR_HEADER_DONE]   = "Header done",
    [MULTIBOOT_ERROR_RECONFIRM]     = "Client again",
    [MULTIBOOT_ERROR_PALETTE]       = "Palette",
    [MULTIBOOT_ERROR_HANDSHAKE]     = "Handshake",
    [MULTIBOOT_ERROR_TRANSFER]      = "Transfer",
};

// Start a grey detail line. Returns the x position to continue at.
static int detail(const char *text) {
    ui_clear_lines(DETAIL_Y, 1);
    return screen_draw_text(UI_MARGIN_X, DETAIL_Y, text, COLOR_TEXT_DISABLED);
}

static int detail_text(int x, const char *text) {
    return screen_draw_text(x, DETAIL_Y, text, COLOR_TEXT_DISABLED);
}

static int detail_hex(int x, uint32_t value, int digits) {
    return screen_draw_hex(x, DETAIL_Y, value, digits, COLOR_TEXT_DISABLED);
}

// "MB" is the last reply to a multiboot probe (7202 = BIOS waiting for an image),
// "GB" the last reply to a gb-companion probe (AA or 55 = gb-companion ready,
// C3 = gb-companion without cartridge),
// "#" the number of times gb-companion was sent.
static void draw_debug(uint16_t multiboot_reply, uint8_t gb_reply, int send_count) {
    screen_fill_rect(DEBUG_X, UI_HELP_Y, SCREEN_WIDTH - DEBUG_X, LINE_HEIGHT, COLOR_BACKGROUND);
    int x = screen_draw_text(DEBUG_X, UI_HELP_Y, "MB ", COLOR_TEXT_DISABLED);
    x = screen_draw_hex(x, UI_HELP_Y, multiboot_reply, 4, COLOR_TEXT_DISABLED);
    x = screen_draw_text(x, UI_HELP_Y, " GB ", COLOR_TEXT_DISABLED);
    x = screen_draw_hex(x, UI_HELP_Y, gb_reply, 2, COLOR_TEXT_DISABLED);
    x = screen_draw_text(x, UI_HELP_Y, " #", COLOR_TEXT_DISABLED);
    screen_draw_dec(x, UI_HELP_Y, send_count, COLOR_TEXT_DISABLED);
}

// E.g. "Header: 6200 > 7202, got FFFF" (sent > expected, received)
static void draw_multiboot_error(multiboot_result_t result, const multiboot_error_t *error) {
    int x = detail(multiboot_errors[result]);
    if (result != MULTIBOOT_ERROR_IMAGE && result != MULTIBOOT_ERROR_TRANSFER) {
        x = detail_text(x, ": ");
        x = detail_hex(x, error->sent, 4);
        x = detail_text(x, " > ");
        x = detail_hex(x, error->expected, 4);
        x = detail_text(x, ", got ");
        detail_hex(x, error->received, 4);
    }
}

// What the leader knows about the 2nd GBA, shown as a check list like the
// state lines in gb-companion. Only replies tell the leader anything:
//   link       The BIOS answered a multiboot probe, or gb-companion answered
//   companion  gb-companion was sent or answered (and has not been lost since)
//   cartridge  gb-companion answered that it has a cartridge
// gb-companion is lost when it stops answering, but only once it has answered
// after being sent: it is silent while it starts. It is also silent until the
// GB/GBC switch in the cartridge slot of the 2nd GBA is pressed: in GBC mode
// the link port of a GBA only works while it is (seen on hardware). So the
// answer without cartridge shows up only while the cartridge goes in.
typedef struct {
    bool link;
    bool companion;
    bool cartridge;
} checklist_t;

#define CHECK_X                     (UI_MARGIN_X + 60)

static void draw_check(int row, const char *label, bool ok) {
    int y = UI_PROMPT_Y + row * LINE_HEIGHT;
    ui_clear_lines(y, 1);
    screen_draw_text(UI_MARGIN_X, y, label, COLOR_TEXT);
    screen_draw_text(CHECK_X, y, ok ? TEXT_CHECK : TEXT_CROSS, COLOR_TEXT);
}

static void draw_checklist(const checklist_t *checks) {
    draw_check(0, "Link Cable:", checks->link);
    draw_check(1, "2nd GBA:", checks->companion);
    draw_check(2, "Cartridge:", checks->cartridge);
}

// Send gb-companion to the 2nd GBA and wait until it has a GB cartridge.
// Inserting the cartridge often reboots the 2nd GBA, so whenever its BIOS
// waits for multiboot again, gb-companion is sent again without asking.
// Returns what the user chose once the cartridge is ready.
static action_t wait_for_worker(void) {
    checklist_t checks = { false, false, false };
    ui_title("GB / GBC cartridge");
    draw_checklist(&checks);
    ui_help("B: Back");
    ui_status("Connect link cable, turn on", "2nd GBA without cartridge");

    int send_count = 0;
    int probe_timer = 0;
    int selected = 0;
    int frames_with_cartridge = 0;
    int frames_without_reply = 0;
    bool companion_answered = false;
    uint16_t multiboot_reply = 0;
    uint8_t gb_reply = 0;

    input_update();
    while (true) {
        screen_wait_vblank();
        uint16_t pressed = input_update();
        if (pressed & KEY_B) {
            return ACTION_CANCEL;
        }
        if (checks.cartridge) {
            if (ui_menu_move(pressed, &selected, ACTION_COUNT)) {
                ui_menu(UI_STATUS_Y, action_labels, NULL, ACTION_COUNT, selected);
            }
            if (pressed & KEY_A) {
                return action_choices[selected];
            }
        }

        // gb-companion answering means the link works, also when it was sent
        // before this screen (e.g. a restore was cancelled)
        gb_link_state_t state = gb_link_probe(&gb_reply);
        if (state == GB_LINK_NO_ANSWER) {
            frames_with_cartridge = 0;
            if (companion_answered && ++frames_without_reply >= COMPANION_LOST_FRAMES) {
                // Turned off, or rebooted. A reboot with the cartridge in
                // starts the GB game, which can not be multibooted.
                companion_answered = false;
                checks.companion = false;
                checks.cartridge = false;
                draw_checklist(&checks);
                ui_clear_error();
                ui_help("B: Back");
                ui_status("Remove cartridge, restart 2nd GBA", "");
            }
        } else {
            companion_answered = true;
            frames_without_reply = 0;
        }

        if (state == GB_LINK_NO_CARTRIDGE) {
            frames_with_cartridge = 0;
            if (!checks.companion || checks.cartridge) {
                // Also when the cartridge was removed without a reboot
                checks = (checklist_t) { true, true, false };
                draw_checklist(&checks);
                ui_clear_error();
                ui_help("B: Back");
                ui_status("Insert GB cartridge in 2nd GBA", "");
            }
        }

        if (state == GB_LINK_CARTRIDGE && !checks.cartridge &&
            ++frames_with_cartridge >= COMPANION_READY_FRAMES) {
            checks = (checklist_t) { true, true, true };
            draw_checklist(&checks);
            ui_clear_error();
            ui_menu(UI_STATUS_Y, action_labels, NULL, ACTION_COUNT, selected);
            ui_help("A: Select  B: Back");
        }

        if (++probe_timer < MULTIBOOT_PROBE_INTERVAL) {
            continue;
        }
        probe_timer = 0;
        bool bios_waiting = false;
        if (!companion_answered || checks.cartridge) {
            bios_waiting = multiboot_probe(&multiboot_reply);
        }
        draw_debug(multiboot_reply, gb_reply, send_count);
        if (!bios_waiting) {
            continue;
        }

        // The 2nd GBA (re)booted and waits for gb-companion
        checks = (checklist_t) { true, false, false };
        frames_with_cartridge = 0;
        companion_answered = false;
        draw_checklist(&checks);
        ui_help("B: Back");
        ui_status("Sending...", "");
        multiboot_error_t error;
        multiboot_result_t result = multiboot_send(gb_companion_mb, gb_companion_mb_length, &error);
        if (result == MULTIBOOT_OK) {
            send_count++;
            checks.companion = true;
            draw_checklist(&checks);
            ui_clear_error();
            ui_status("Insert GB cartridge in 2nd GBA", "");
        } else {
            draw_multiboot_error(result, &error);
            ui_status("Send failed, retrying", "");
        }
    }
}

// Show a failure and wait for B. Details may already be on the grey line.
static void fail(const char *text) {
    ui_status(text, "");
    ui_help("B: Back");
    ui_wait_key(KEY_B);
}

// The save memory of this flash cart must be 128kB FLASH (see main.c)
static bool check_save_memory(const char *title) {
    ui_title(title);
    if (flash_init() == FLASH_SIZE_128K) {
        return true;
    }
    int x = detail("Save memory ID ");
    detail_hex(x, flash_id(), 4);
    fail("Save type must be FLASH 128K");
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
    flash_read(0, save_buffer, GB_MAX_SAVE_SIZE);
    ui_line(UI_PROMPT_Y, "Overwrite SAVE on cartridge?");
    if (is_empty(save_buffer, GB_MAX_SAVE_SIZE)) {
        ui_line(UI_PROMPT_Y + LINE_HEIGHT, "Warning: SAVE is empty!");
    }
    ui_help("A: Restore  B: Cancel");
    return ui_wait_key(KEY_A | KEY_B) == KEY_A;
}

static void draw_cartridge_info(const gb_header_t *worker, uint32_t size) {
    ui_clear_lines(INFO_Y, 2);
    int x = screen_draw_text(UI_MARGIN_X, INFO_Y, "SAVE size: ", COLOR_TEXT);
    if (size >= 1024) {
        x = screen_draw_dec(x, INFO_Y, size / 1024, COLOR_TEXT);
        screen_draw_text(x, INFO_Y, " kB", COLOR_TEXT);
    } else {
        x = screen_draw_dec(x, INFO_Y, size, COLOR_TEXT);
        screen_draw_text(x, INFO_Y, " bytes", COLOR_TEXT);
    }
    x = detail("Cartridge type ");
    x = detail_hex(x, worker->mbc, 2);
    x = detail_text(x, ", RAM size ");
    detail_hex(x, worker->sram_size, 2);
}

// The time between bytes can be changed during the transfer, to find out
// how fast gb-companion can go on real hardware
static void draw_gap(void) {
    ui_clear_lines(UI_HELP_Y, 1);
    int x = screen_draw_text(UI_MARGIN_X, UI_HELP_Y, "L/R speed: ", COLOR_TEXT_DISABLED);
    x = screen_draw_dec(x, UI_HELP_Y, gb_link_gap() * 61, COLOR_TEXT_DISABLED);
    screen_draw_text(x, UI_HELP_Y, "us per byte", COLOR_TEXT_DISABLED);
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
    ui_status("Connecting...", "");
    gb_link_set_gap(GB_LINK_GAP_DEFAULT);
    if (!gb_sync(SYNC_ATTEMPTS)) {
        fail("No answer from 2nd GBA");
        return;
    }

    gb_header_t leader = gb_leader_header(mode);
    gb_header_t worker = gb_exchange_header(&leader);
    uint16_t packets = gb_packet_count(&worker);
    uint32_t size = packets * GB_PACKET_SIZE;
    draw_cartridge_info(&worker, size);
    if (packets == 0) {
        fail("No SAVE, or unsupported cartridge");
        return;
    }

    ui_status(restore ? "Restoring SAVE..." : "Backing up SAVE...", "");
    for (int i = 0; i < FRAMES_BEFORE_TRANSFER; ++i) {
        screen_wait_vblank();
    }

    draw_gap();
    input_update();
    ui_progress(PROGRESS_Y, 0, packets);
    // Show progress while waiting between bytes, without ever waiting for the
    // screen: gb-companion is waiting for us
    gb_link_set_idle(screen_present_if_vblank);
    for (uint16_t packet = 0; packet < packets; ++packet) {
        gb_packet_result_t result = gb_transfer_packet(
            packet, &save_buffer[packet * GB_PACKET_SIZE], restore);
        if (result != GB_PACKET_OK) {
            int x = detail(result == GB_PACKET_ERROR_CHECKSUM ? "Checksum" : "Packet number");
            x = detail_text(x, " differs at packet ");
            screen_draw_dec(x, DETAIL_Y, packet, COLOR_TEXT_DISABLED);
            gb_link_set_idle(NULL);
            fail("Transfer failed");
            return;
        }
        ui_progress(PROGRESS_Y, packet + 1, packets);
        handle_gap_keys();
    }
    gb_link_set_idle(NULL);
    ui_help("");

    if (!restore) {
        ui_status("Writing SAVE...", "");
        if (!flash_erase()) {
            detail("Erase failed");
            fail("Writing SAVE failed");
            return;
        }
        if (!flash_write(0, save_buffer, size)) {
            detail("Write failed");
            fail("Writing SAVE failed");
            return;
        }
        int32_t mismatch = flash_verify(0, save_buffer, size);
        if (mismatch >= 0) {
            int x = detail("Differs at ");
            detail_hex(x, mismatch, 5);
            fail("Writing SAVE failed");
            return;
        }
        ui_status("Backup done!", "Start another game before using SAVE");
    } else {
        ui_status("Restore done!", "");
    }
    ui_help("B: Back");
    ui_wait_key(KEY_B);
}

void run_gb_mode(void) {
    while (true) {
        action_t action = wait_for_worker();
        if (action == ACTION_CANCEL) {
            return;
        }
        if (!check_save_memory(action == ACTION_RESTORE ? "Restore SAVE" : "Backup SAVE")) {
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
