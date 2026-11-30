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

enum {
    MODE_GB,
    MODE_GBA,
    MODE_COUNT
};

static const char *const mode_labels[MODE_COUNT] = {
    [MODE_GB]  = "GB / GBC",
    [MODE_GBA] = "GBA",
};

static const bool mode_available[MODE_COUNT] = {
    [MODE_GB]  = true,
    [MODE_GBA] = false,
};

static void draw_main_screen(int selected) {
    ui_title("GBA Save Manager");
    ui_line(UI_PROMPT_Y, "Cartridge type:");
    ui_help("A: Select");
    ui_menu(MENU_Y, mode_labels, mode_available, MODE_COUNT, selected);
}

int main(void) {
    screen_init();

    int selected = MODE_GB;
    draw_main_screen(selected);

    while (true) {
        screen_wait_vblank();
        uint16_t pressed = input_update();

        if (ui_menu_move(pressed, &selected, MODE_COUNT)) {
            ui_menu(MENU_Y, mode_labels, mode_available, MODE_COUNT, selected);
            ui_clear_lines(UI_STATUS_Y, 1);
        }

        if (pressed & KEY_A) {
            if (!mode_available[selected]) {
                ui_line(UI_STATUS_Y, "Coming soon");
            } else {
                run_gb_mode();
                input_update();
                draw_main_screen(selected);
            }
        }
    }
}
