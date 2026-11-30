#include <stdbool.h>
#include "hardware.h"
#include "screen.h"
#include "input.h"
#include "multiboot.h"
#include "gb_link.h"
#include "gb_companion_mb_bin.h"

// Flash carts decide which save memory to give a ROM by searching it for the
// ID strings found in Nintendo's save libraries. FLASH1M (128kB) fits both
// 128kB GB saves (Gameboy Camera) and every GBA save type. The linker scripts
// keep .rodata.keep even though no code reads it.
__attribute__((section(".rodata.keep"), aligned(4), used))
const char save_type_id[16] = "FLASH1M_V103";

#define MARGIN_X                16
#define TITLE_Y                 16
#define PROMPT_Y                40
#define MENU_Y                  56
#define MENU_CURSOR_X           MARGIN_X
#define MENU_LABEL_X            (MARGIN_X + 10)
#define STATUS_Y                100
#define HELP_Y                  (SCREEN_HEIGHT - 16)

enum {
    MODE_GB,
    MODE_GBA,
    MODE_COUNT
};

static const char *const mode_labels[MODE_COUNT] = {
    [MODE_GB]  = "GB / GBC cartridge",
    [MODE_GBA] = "GBA cartridge",
};

static const bool mode_available[MODE_COUNT] = {
    [MODE_GB]  = true,
    [MODE_GBA] = false,
};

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

static void clear_screen(void) {
    screen_fill_rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, COLOR_BACKGROUND);
}

static void clear_line(int y) {
    screen_fill_rect(0, y, SCREEN_WIDTH, LINE_HEIGHT, COLOR_BACKGROUND);
}

static void draw_line(int y, const char *text) {
    clear_line(y);
    screen_draw_text(MARGIN_X, y, text, COLOR_TEXT);
}

static void draw_menu(int selected) {
    screen_fill_rect(0, MENU_Y, SCREEN_WIDTH, MODE_COUNT * LINE_HEIGHT, COLOR_BACKGROUND);
    for (int i = 0; i < MODE_COUNT; ++i) {
        int y = MENU_Y + i * LINE_HEIGHT;
        if (i == selected) {
            screen_draw_text(MENU_CURSOR_X, y, ">", COLOR_TEXT);
        }
        screen_draw_text(MENU_LABEL_X, y, mode_labels[i],
                         mode_available[i] ? COLOR_TEXT : COLOR_TEXT_DISABLED);
    }
}

static void draw_main_screen(int selected) {
    clear_screen();
    screen_draw_text(MARGIN_X, TITLE_Y, "GBA Save Manager", COLOR_TEXT);
    screen_draw_text(MARGIN_X, PROMPT_Y, "Choose cartridge type:", COLOR_TEXT);
    screen_draw_text(MARGIN_X, HELP_Y, "A: Select", COLOR_TEXT);
    draw_menu(selected);
}

// Frames between looking for a 2nd GBA that waits for multiboot. This never
// stops, also not while gb-companion answers: gb-companion can see the
// cartridge and answer just before the 2nd GBA reboots from inserting it.
// The probe words (6200h) can not be mistaken for the AAh or 55h sync bytes of
// gb-companion, whatever bit they are received from.
#define MULTIBOOT_PROBE_INTERVAL    5

// Frames in a row gb-companion must answer before its cartridge counts as
// ready, so an insert that ends in a reboot is not taken for a ready one
#define COMPANION_READY_FRAMES      30

// Frames in a row without answer before a ready gb-companion counts as gone.
// Single missed answers are allowed while gb-companion is busy.
#define COMPANION_LOST_FRAMES       30

#define ERROR_Y                     (STATUS_Y + 2 * LINE_HEIGHT + 4)

// Last probe replies are shown here, for debugging the link
#define DEBUG_X                     120

static void draw_status(const char *line1, const char *line2) {
    draw_line(STATUS_Y, line1);
    draw_line(STATUS_Y + LINE_HEIGHT, line2);
}

// "MB" is the last reply to a multiboot probe (7202 = BIOS waiting for an image),
// "GB" the last reply to a gb-companion probe (AA or 55 = gb-companion ready).
static void draw_debug(uint16_t multiboot_reply, uint8_t gb_reply) {
    screen_fill_rect(DEBUG_X, HELP_Y, SCREEN_WIDTH - DEBUG_X, LINE_HEIGHT, COLOR_BACKGROUND);
    int x = screen_draw_text(DEBUG_X, HELP_Y, "MB ", COLOR_TEXT_DISABLED);
    x = screen_draw_hex(x, HELP_Y, multiboot_reply, 4, COLOR_TEXT_DISABLED);
    x = screen_draw_text(x, HELP_Y, " GB ", COLOR_TEXT_DISABLED);
    screen_draw_hex(x, HELP_Y, gb_reply, 2, COLOR_TEXT_DISABLED);
}

static void clear_error(void) {
    screen_fill_rect(0, ERROR_Y, SCREEN_WIDTH, 2 * LINE_HEIGHT, COLOR_BACKGROUND);
}

static void draw_multiboot_error(multiboot_result_t result, const multiboot_error_t *error) {
    clear_error();
    int y = ERROR_Y;
    int x = screen_draw_text(MARGIN_X, y, "Last error: ", COLOR_TEXT);
    screen_draw_text(x, y, multiboot_errors[result], COLOR_TEXT);
    if (result != MULTIBOOT_ERROR_IMAGE && result != MULTIBOOT_ERROR_TRANSFER) {
        y += LINE_HEIGHT;
        x = screen_draw_text(MARGIN_X, y, "Sent ", COLOR_TEXT);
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
static void run_gb_mode(void) {
    clear_screen();
    screen_draw_text(MARGIN_X, TITLE_Y, "GB / GBC cartridge", COLOR_TEXT);
    draw_line(PROMPT_Y, "Connect a GBC link cable to a 2nd");
    draw_line(PROMPT_Y + LINE_HEIGHT, "GBA. Turn it on without cartridge.");
    draw_line(PROMPT_Y + 2 * LINE_HEIGHT, "Insert the GB cartridge when the");
    draw_line(PROMPT_Y + 3 * LINE_HEIGHT, "2nd GBA shows its screen.");
    draw_line(HELP_Y, "B: Cancel");
    draw_status("Waiting for 2nd GBA...", "");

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
        if (input_update() & KEY_B) {
            return;
        }

        if (gb_link_probe(&gb_reply)) {
            frames_without_reply = 0;
            if (!companion_ready && ++frames_with_reply >= COMPANION_READY_FRAMES) {
                companion_ready = true;
                clear_error();
                draw_status("GB cartridge ready!", "Backup / restore comes next");
            }
        } else {
            frames_with_reply = 0;
            if (companion_ready && ++frames_without_reply >= COMPANION_LOST_FRAMES) {
                // A reboot with the cartridge in starts the GB game, which
                // can not be multibooted
                companion_ready = false;
                draw_status("Lost the 2nd GBA. If it runs the GB",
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
        draw_status("Sending...", "");
        multiboot_error_t error;
        multiboot_result_t result = multiboot_send(gb_companion_mb, gb_companion_mb_length, &error);
        if (result == MULTIBOOT_OK) {
            send_count++;
            clear_error();
            draw_status("Sent! Insert the GB cartridge.", "");
            int x = screen_draw_text(MARGIN_X, STATUS_Y + LINE_HEIGHT, "Times sent: ", COLOR_TEXT);
            screen_draw_hex(x, STATUS_Y + LINE_HEIGHT, send_count, 2, COLOR_TEXT);
        } else {
            draw_status("Send failed, retrying...", "");
            draw_multiboot_error(result, &error);
        }
    }
}

int main(void) {
    screen_init();

    int selected = MODE_GB;
    draw_main_screen(selected);

    while (true) {
        screen_wait_vblank();
        uint16_t pressed = input_update();

        if (pressed & (KEY_UP | KEY_DOWN)) {
            if (pressed & KEY_UP) {
                selected = selected == 0 ? MODE_COUNT - 1 : selected - 1;
            } else {
                selected = selected == MODE_COUNT - 1 ? 0 : selected + 1;
            }
            draw_menu(selected);
            clear_line(STATUS_Y);
        }

        if (pressed & KEY_A) {
            if (!mode_available[selected]) {
                draw_line(STATUS_Y, "Not available yet");
            } else {
                run_gb_mode();
                input_update();
                draw_main_screen(selected);
            }
        }
    }
}
