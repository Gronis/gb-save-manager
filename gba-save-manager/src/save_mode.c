#include <stdbool.h>
#include <stddef.h>
#include "save_mode.h"
#include "hardware.h"
#include "flash.h"
#include "save.h"
#include "link.h"
#include "ui.h"
#include "input.h"
#include "multiboot.h"
#include "leader_protocol.h"
#include "link_transfer.h"
#include "idle.h"
#include "text.h"
#include "timer.h"

// Frames between looking for a 2nd GBA that waits for multiboot. Only while
// the companion does not answer: the BIOS can not be waiting then. The probe
// words are 32 bits, so a companion that counts 8-bit bytes ends up in the
// middle of a byte. The probes after that are then received from the middle,
// and AAAAh read from the middle is 55h: the sync byte, which would start a
// transfer. gb-companion would also show the link as lost. A 2nd GBA that
// reboots once its cartridge is in is still found: the companion stops
// answering, and is lost after COMPANION_LOST_FRAMES.
#define MULTIBOOT_PROBE_INTERVAL    5

// Frames in a row the companion must answer before its cartridge counts as
// ready, so an insert that ends in a reboot is not taken for a ready one
#define COMPANION_READY_FRAMES      30

// Frames in a row without answer before the companion counts as gone.
// gb-companion without cartridge answers about once per screen update, and
// single missed answers are allowed while a companion is busy.
#define COMPANION_LOST_FRAMES       30

// Bytes sent to wait for the companion when starting a transfer. One byte
// takes about one gap (~1ms), so this is ~2s.
#define SYNC_ATTEMPTS               2000

// gb-companion draws its screen after the header, before it is ready for
// the first packet. The leader GB waits ~120ms plus its own drawing.
#define FRAMES_BEFORE_TRANSFER      30

// Polls (~1ms apart) while gba-companion reads the save before a backup,
// which takes up to ~250ms (128kB FLASH)
#define PREPARE_ATTEMPTS            3000

// Polls (~1ms apart) while gba-companion writes the save after a restore.
// 128kB FLASH takes a few seconds to erase and write, 8kB EEPROM ~10s.
#define DONE_ATTEMPTS               60000

// Last probe replies and send count are shown here, for debugging the link
#define DEBUG_X                     120

#define INFO_Y                      UI_PROMPT_Y
#define PROGRESS_Y                  (UI_PROMPT_Y + 3 * LINE_HEIGHT)

// The whole save is kept here: received completely before writing it to
// save memory, and read completely from save memory before sending it.
// FLASH erase and write times can then never delay the link.
static uint8_t save_buffer[SAVE_MAX_SIZE] __attribute__((section(".ewram_bss"), aligned(4)));

// The save memory of this flash cart (see check_save_memory)
static uint8_t own_type;

typedef enum {
    ACTION_CANCEL,
    ACTION_BACKUP,
    ACTION_RESTORE,
} action_t;

// Shown once the cartridge is ready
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

static const char *const save_type_names[SAVE_TYPE_COUNT] = {
    [SAVE_NONE]         = "none",
    [SAVE_SRAM_32K]     = "SRAM",
    [SAVE_FLASH_64K]    = "FLASH",
    [SAVE_FLASH_128K]   = "FLASH",
    [SAVE_EEPROM_512]   = "EEPROM",
    [SAVE_EEPROM_8K]    = "EEPROM",
};

// Why writing a save failed, on this flash cart or the cartridge
static const char *const save_errors[SAVE_RESULT_COUNT] = {
    [SAVE_OK]                   = "",
    [SAVE_ERROR_WRITE]          = "Save memory did not take the SAVE",
    [SAVE_ERROR_VERIFY]         = "SAVE reads back differently",
    [SAVE_ERROR_UNSUPPORTED]    = "Save type not supported",
};

// "MB" is the last reply to a multiboot probe (7202 = BIOS waiting for an
// image), "LINK" the last reply to a companion probe (AA or 55 = companion
// ready, C3 = companion without cartridge), "#" the number of times the
// companion was sent.
static void draw_debug(uint16_t multiboot_reply, uint8_t reply, int send_count) {
    screen_fill_rect(DEBUG_X, UI_HELP_Y, SCREEN_WIDTH - DEBUG_X, LINE_HEIGHT, COLOR_BACKGROUND);
    int x = screen_draw_text(DEBUG_X, UI_HELP_Y, "MB ", COLOR_TEXT_DISABLED);
    x = screen_draw_hex(x, UI_HELP_Y, multiboot_reply, 4, COLOR_TEXT_DISABLED);
    x = screen_draw_text(x, UI_HELP_Y, " LINK ", COLOR_TEXT_DISABLED);
    x = screen_draw_hex(x, UI_HELP_Y, reply, 2, COLOR_TEXT_DISABLED);
    x = screen_draw_text(x, UI_HELP_Y, " #", COLOR_TEXT_DISABLED);
    screen_draw_dec(x, UI_HELP_Y, send_count, COLOR_TEXT_DISABLED);
}

// E.g. "Header: 6200 > 7202, got FFFF" (sent > expected, received)
static void draw_multiboot_error(multiboot_result_t result, const multiboot_error_t *error) {
    int x = ui_detail(multiboot_errors[result]);
    if (result != MULTIBOOT_ERROR_IMAGE && result != MULTIBOOT_ERROR_TRANSFER) {
        x = ui_detail_text(x, ": ");
        x = ui_detail_hex(x, error->sent, 4);
        x = ui_detail_text(x, " > ");
        x = ui_detail_hex(x, error->expected, 4);
        x = ui_detail_text(x, ", got ");
        ui_detail_hex(x, error->received, 4);
    }
}

// What the leader knows about the 2nd GBA, shown as a check list like the
// state lines in the companions. Only replies tell the leader anything:
//   link       The BIOS answered a multiboot probe, or the companion answered
//   companion  The companion was sent or answered (and has not been lost since)
//   cartridge  The companion answered that it has a cartridge
// The companion is lost when it stops answering, but only once it has
// answered after being sent: it is silent while it starts. gb-companion is
// also silent until the GB/GBC switch in the cartridge slot of the 2nd GBA is
// pressed: in GBC mode the link port of a GBA only works while it is (seen on
// hardware). So its answer without cartridge shows up only while the
// cartridge goes in.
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

// Send the companion to the 2nd GBA and wait until it has a cartridge.
// Inserting the cartridge often reboots the 2nd GBA, so whenever its BIOS
// waits for multiboot again, the companion is sent again without asking.
// Returns what the user chose once the cartridge is ready.
static action_t wait_for_worker(const companion_t *companion) {
    checklist_t checks = { false, false, false };
    ui_title(companion->title);
    draw_checklist(&checks);
    ui_help("B: Back");
    ui_status(companion->connect_text[0], companion->connect_text[1]);

    int send_count = 0;
    int probe_timer = 0;
    int selected = 0;
    int frames_with_cartridge = 0;
    int frames_without_reply = 0;
    bool companion_answered = false;
    // Whether insert_text is shown, rather than sent_text
    bool insert_shown = false;
    uint16_t multiboot_reply = 0;
    uint8_t reply = 0;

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

        // The companion answering means the link works, also when it was
        // sent before this screen (e.g. a restore was cancelled)
        leader_probe_t state = leader_probe(&reply);
        if (state == LEADER_NO_ANSWER) {
            frames_with_cartridge = 0;
            if (companion_answered && ++frames_without_reply >= COMPANION_LOST_FRAMES) {
                // Turned off, or rebooted. A reboot with the cartridge in
                // starts the game, which can not be multibooted.
                companion_answered = false;
                checks.companion = false;
                checks.cartridge = false;
                draw_checklist(&checks);
                ui_clear_error();
                ui_help("B: Back");
                ui_status(companion->restart_text, "");
            }
        } else {
            companion_answered = true;
            frames_without_reply = 0;
        }

        if (state == LEADER_NO_CARTRIDGE) {
            frames_with_cartridge = 0;
            if (!checks.companion || checks.cartridge || !insert_shown) {
                // Also when the cartridge was removed without a reboot
                insert_shown = true;
                checks = (checklist_t) { true, true, false };
                draw_checklist(&checks);
                ui_clear_error();
                ui_help("B: Back");
                ui_status(companion->insert_text, "");
            }
        }

        if (state == LEADER_CARTRIDGE && !checks.cartridge &&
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
        if (!companion_answered) {
            bios_waiting = multiboot_probe(&multiboot_reply);
        }
        draw_debug(multiboot_reply, reply, send_count);
        if (!bios_waiting) {
            continue;
        }

        // The 2nd GBA (re)booted and waits for the companion
        checks = (checklist_t) { true, false, false };
        frames_with_cartridge = 0;
        companion_answered = false;
        draw_checklist(&checks);
        ui_help("B: Back");
        ui_status("Sending...", "");
        multiboot_error_t error;
        multiboot_result_t result = multiboot_send(companion->image, companion->image_length, &error);
        if (result == MULTIBOOT_OK) {
            send_count++;
            checks.companion = true;
            draw_checklist(&checks);
            ui_clear_error();
            insert_shown = companion->sent_text == NULL;
            ui_status(insert_shown ? companion->insert_text : companion->sent_text, "");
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

// The save memory this flash cart gives the ROM (see main.c)
static bool check_save_memory(const char *title) {
    ui_title(title);
    own_type = save_own_type();
    if (own_type != SAVE_NONE) {
        return true;
    }
    int x = ui_detail("Save memory ID ");
    ui_detail_hex(x, flash_id(), 4);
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
    save_read(own_type, save_buffer, save_size(own_type));
    ui_line(UI_PROMPT_Y, "Overwrite SAVE on cartridge?");
    if (is_empty(save_buffer, save_size(own_type))) {
        ui_line(UI_PROMPT_Y + LINE_HEIGHT, "Warning: SAVE is empty!");
    }
    ui_help("A: Restore  B: Cancel");
    return ui_wait_key(KEY_A | KEY_B) == KEY_A;
}

// Who made the FLASH chip, from its device type (see link_protocol.h), or
// NULL for an unknown chip. Atmel chips are written differently from the rest.
static const char *flash_maker(uint8_t device) {
    switch (device) {
        case FLASH_ID_SST >> 8:             return "SST";
        case FLASH_ID_MACRONIX_64K >> 8:
        case FLASH_ID_MACRONIX_128K >> 8:   return "Macronix";
        case FLASH_ID_PANASONIC >> 8:       return "Panasonic";
        case FLASH_ID_ATMEL >> 8:           return "Atmel";
        case FLASH_ID_SANYO >> 8:           return "Sanyo";
        default:                            return NULL;
    }
}

// The size, and on the grey line what the companion sent about the cartridge
static void draw_cartridge_info(const link_header_t *worker, uint32_t size) {
    ui_clear_lines(INFO_Y, 2);
    char size_text[TEXT_SIZE_LENGTH];
    text_size(size_text, size);
    int x = screen_draw_text(UI_MARGIN_X, INFO_Y, "SAVE size: ", COLOR_TEXT);
    screen_draw_text(x, INFO_Y, size_text, COLOR_TEXT);
    if (leader_is_gba_cartridge(worker)) {
        uint8_t type = worker->sram_size < SAVE_TYPE_COUNT ? worker->sram_size : SAVE_NONE;
        x = ui_detail("Save type ");
        x = ui_detail_text(x, save_type_names[type]);
        if (type == SAVE_FLASH_64K || type == SAVE_FLASH_128K) {
            const char *maker = flash_maker(worker->rom_size);
            x = ui_detail_text(x, " (");
            x = maker ? ui_detail_text(x, maker) : ui_detail_hex(x, worker->rom_size, 2);
            ui_detail_text(x, ")");
        }
    } else {
        x = ui_detail("Cartridge type ");
        x = ui_detail_hex(x, worker->mbc, 2);
        x = ui_detail_text(x, ", RAM size ");
        ui_detail_hex(x, worker->sram_size, 2);
    }
}

static void draw_save_error(uint8_t result) {
    if (result < SAVE_RESULT_COUNT) {
        ui_detail(save_errors[result]);
    } else {
        int x = ui_detail("Error ");
        ui_detail_hex(x, result, 2);
    }
}

// The time between bytes can be changed during the transfer, to find out
// how fast the companions can go on real hardware
static void draw_gap(void) {
    ui_clear_lines(UI_HELP_Y, 1);
    int x = screen_draw_text(UI_MARGIN_X, UI_HELP_Y, "L/R speed: ", COLOR_TEXT_DISABLED);
    x = screen_draw_dec(x, UI_HELP_Y, leader_gap() * TIMER_TICK_US, COLOR_TEXT_DISABLED);
    screen_draw_text(x, UI_HELP_Y, "us per byte", COLOR_TEXT_DISABLED);
}

static void handle_gap_keys(void) {
    uint16_t pressed = input_update();
    uint16_t gap = leader_gap();
    if ((pressed & KEY_L) && gap < LEADER_GAP_MAX) {
        leader_set_gap(gap + 1);
        draw_gap();
    }
    if ((pressed & KEY_R) && gap > LEADER_GAP_MIN) {
        leader_set_gap(gap - 1);
        draw_gap();
    }
}

// Only gba-companion polls: it reads and writes the whole save at once
static bool poll(uint8_t tag, uint32_t attempts, uint8_t *value) {
    leader_set_gap(LEADER_GAP_DEFAULT);
    idle_set(screen_present_if_vblank);
    bool answered = leader_poll(tag, attempts, value);
    idle_set(NULL);
    return answered;
}

static void run_transfer(action_t action) {
    bool restore = action == ACTION_RESTORE;
    uint8_t mode = restore ? LINK_TRANSFER_MODE_RESTORE : LINK_TRANSFER_MODE_BACKUP;

    ui_clear_lines(UI_PROMPT_Y, 5);
    ui_clear_error();
    ui_help("");
    ui_status("Connecting...", "");
    leader_set_gap(LEADER_GAP_DEFAULT);
    if (!leader_sync(SYNC_ATTEMPTS)) {
        fail("No answer from 2nd GBA");
        return;
    }

    link_header_t leader = leader_header(mode);
    link_header_t worker = leader_exchange_header(&leader);
    bool gba_cartridge = leader_is_gba_cartridge(&worker);
    // The save type may change: some EEPROM sizes are only found out now
    if (gba_cartridge && !poll(LINK_PREPARED, PREPARE_ATTEMPTS, &worker.sram_size)) {
        fail("No answer from 2nd GBA");
        return;
    }
    uint32_t size = leader_save_size(&worker);
    draw_cartridge_info(&worker, size);
    if (size == 0) {
        fail("No SAVE, or unsupported cartridge");
        return;
    }
    // The flash cart gave less save memory than the ROM asks for (see main.c)
    if (size > save_size(own_type)) {
        ui_detail("Set its save type to FLASH 128K (1M)");
        fail("SAVE too big for flash cart");
        return;
    }
    uint16_t packets = size / LINK_PACKET_SIZE;

    ui_status(restore ? "Restoring SAVE..." : "Backing up SAVE...", "");
    if (!gba_cartridge) {
        for (int i = 0; i < FRAMES_BEFORE_TRANSFER; ++i) {
            screen_wait_vblank();
        }
    }

    leader_set_gap(gba_cartridge ? LEADER_GAP_GBA_CARTRIDGE : LEADER_GAP_DEFAULT);
    draw_gap();
    input_update();
    ui_progress(PROGRESS_Y, 0, packets);
    // Show progress while waiting between bytes, without ever waiting for the
    // screen: the companion is waiting for us
    idle_set(screen_present_if_vblank);
    link_transfer_t transfer = { .is_leader = true, .receiving = !restore };
    for (uint16_t packet = 0; packet < packets; ++packet) {
        transfer.gap = leader_gap();
        link_packet_t result = link_transfer_packet(&transfer, packet,
                                                    &save_buffer[packet * LINK_PACKET_SIZE]);
        if (result != LINK_PACKET_OK) {
            int x = ui_detail(result == LINK_PACKET_ERROR_CHECKSUM ? "Checksum" : "Packet number");
            x = ui_detail_text(x, " differs at packet ");
            ui_detail_dec(x, packet);
            idle_set(NULL);
            fail("Transfer failed");
            return;
        }
        ui_progress(PROGRESS_Y, packet + 1, packets);
        handle_gap_keys();
    }
    idle_set(NULL);
    ui_help("");

    uint8_t result = SAVE_OK;
    if (restore && gba_cartridge) {
        ui_status("Writing SAVE on cartridge...", "");
        if (!poll(LINK_DONE, DONE_ATTEMPTS, &result)) {
            fail("No answer from 2nd GBA");
            return;
        }
    } else if (!restore) {
        ui_status("Writing SAVE...", "");
        result = save_write(own_type, save_buffer, size);
    }
    if (result != SAVE_OK) {
        draw_save_error(result);
        fail("Writing SAVE failed");
        return;
    }

    if (restore) {
        ui_status("Restore done!", "");
    } else {
        ui_status("Backup done!", "Start another game before using SAVE");
    }
    ui_help("B: Back");
    ui_wait_key(KEY_B);
}

void run_save_mode(const companion_t *companion) {
    while (true) {
        action_t action = wait_for_worker(companion);
        if (action == ACTION_CANCEL) {
            return;
        }
        if (!check_save_memory(action == ACTION_RESTORE ? "Restore SAVE" : "Backup SAVE")) {
            return;
        }
        // The companions keep waiting for the leader, so going back to
        // waiting is fine if the restore is not confirmed
        if (action == ACTION_RESTORE && !confirm_restore()) {
            continue;
        }
        run_transfer(action);
        return;
    }
}
