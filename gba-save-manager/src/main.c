#include <stddef.h>
#include "hardware.h"
#include "screen.h"
#include "input.h"
#include "ui.h"
#include "save_mode.h"

// Flash carts decide which save memory to give a ROM by searching it for the
// ID strings found in Nintendo's save libraries. FLASH1M (128kB) fits both
// 128kB GB saves (Gameboy Camera) and every GBA save type. A flash cart that
// gives other save memory still works for the saves that fit (see
// save_own_type). The linker scripts
// keep .rodata.keep even though no code reads it. EverDrive GBA does not
// search for it, but uses the game code in the header instead (see Makefile).
__attribute__((section(".rodata.keep"), aligned(4), used))
const char save_type_id[16] = "FLASH1M_V103";

#define MENU_Y                  56

#define MODE_COUNT              2

static const char *const mode_labels[MODE_COUNT] = { "GB / GBC", "GBA" };
static const companion_t *const mode_companions[MODE_COUNT] = { &gb_companion, &gba_companion };

static void draw_main_screen(int selected) {
    ui_title("GBA Save Manager");
    ui_line(UI_PROMPT_Y, "Cartridge type:");
    ui_help("A: Select");
    ui_menu(MENU_Y, mode_labels, NULL, MODE_COUNT, selected);
}

int main(void) {
    screen_init();

    int selected = 0;
    draw_main_screen(selected);

    while (true) {
        screen_wait_vblank();
        uint16_t pressed = input_update();

        if (ui_menu_move(pressed, &selected, MODE_COUNT)) {
            ui_menu(MENU_Y, mode_labels, NULL, MODE_COUNT, selected);
        }

        if (pressed & KEY_A) {
            run_save_mode(mode_companions[selected]);
            input_update();
            draw_main_screen(selected);
        }
    }
}
