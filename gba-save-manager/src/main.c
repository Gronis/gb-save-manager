#include <stdbool.h>
#include "hardware.h"
#include "screen.h"
#include "input.h"
#include "ui.h"
#include "gb_mode.h"

// Flash carts decide which save memory to give a ROM by searching it for the
// ID strings found in Nintendo's save libraries. FLASH1M (128kB) fits both
// 128kB GB saves (Gameboy Camera) and every GBA save type. The linker scripts
// keep .rodata.keep even though no code reads it. EverDrive GBA does not
// search for it, but uses the game code in the header instead (see Makefile).
__attribute__((section(".rodata.keep"), aligned(4), used))
const char save_type_id[16] = "FLASH1M_V103";

#define MENU_Y                  56
#define MENU_CURSOR_X           UI_MARGIN_X
#define MENU_LABEL_X            (UI_MARGIN_X + 10)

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

static void draw_menu(int selected) {
    ui_clear_lines(MENU_Y, MODE_COUNT);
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
    ui_title("GBA Save Manager");
    ui_line(UI_PROMPT_Y, "Choose cartridge type:");
    ui_help("A: Select");
    draw_menu(selected);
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
            ui_clear_lines(UI_STATUS_Y, 1);
        }

        if (pressed & KEY_A) {
            if (!mode_available[selected]) {
                ui_line(UI_STATUS_Y, "Not available yet");
            } else {
                run_gb_mode();
                input_update();
                draw_main_screen(selected);
            }
        }
    }
}
