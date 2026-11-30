#include <stdbool.h>
#include "hardware.h"
#include "screen.h"
#include "input.h"
#include "multiboot.h"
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

static bool is_cancel_pressed(void) {
    return (~REG_KEYINPUT & KEY_B) != 0;
}

static void draw_multiboot_error(multiboot_result_t result, const multiboot_error_t *error) {
    int y = STATUS_Y;
    int x = screen_draw_text(MARGIN_X, y, "Failed: ", COLOR_TEXT);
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

// Send gb-companion to the second GBA. It switches to GB mode by itself and
// waits for a GB cartridge.
static void run_gb_mode(void) {
    clear_screen();
    screen_draw_text(MARGIN_X, TITLE_Y, "GB / GBC cartridge", COLOR_TEXT);
    draw_line(PROMPT_Y, "Connect a GBC link cable to a 2nd");
    draw_line(PROMPT_Y + LINE_HEIGHT, "GBA. Turn it on without cartridge.");

    while (true) {
        screen_fill_rect(0, STATUS_Y, SCREEN_WIDTH, HELP_Y - STATUS_Y, COLOR_BACKGROUND);
        draw_line(STATUS_Y, "Waiting for 2nd GBA...");
        draw_line(HELP_Y, "B: Cancel");

        multiboot_error_t error;
        multiboot_result_t result = multiboot_send(gb_companion_mb, gb_companion_mb_length,
                                                   is_cancel_pressed, &error);
        if (result == MULTIBOOT_CANCELED) {
            return;
        }

        screen_fill_rect(0, STATUS_Y, SCREEN_WIDTH, HELP_Y - STATUS_Y, COLOR_BACKGROUND);
        if (result == MULTIBOOT_OK) {
            draw_line(STATUS_Y, "Sent! Insert the GB cartridge");
            draw_line(STATUS_Y + LINE_HEIGHT, "into the 2nd GBA.");
            draw_line(HELP_Y, "B: Back");
        } else {
            draw_multiboot_error(result, &error);
            draw_line(HELP_Y, "A: Retry  B: Back");
        }

        // Wait for a key. Ignore keys still held from before.
        input_update();
        while (true) {
            screen_wait_vblank();
            uint16_t pressed = input_update();
            if (pressed & KEY_B) {
                return;
            }
            if ((pressed & KEY_A) && result != MULTIBOOT_OK) {
                break;
            }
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
