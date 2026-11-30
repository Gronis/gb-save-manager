#include <stdbool.h>
#include "hardware.h"
#include "screen.h"
#include "input.h"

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

static void draw_status(const char *text) {
    screen_fill_rect(0, STATUS_Y, SCREEN_WIDTH, LINE_HEIGHT, COLOR_BACKGROUND);
    screen_draw_text(MARGIN_X, STATUS_Y, text, COLOR_TEXT);
}

int main(void) {
    screen_init();
    screen_draw_text(MARGIN_X, TITLE_Y, "GBA Save Manager", COLOR_TEXT);
    screen_draw_text(MARGIN_X, PROMPT_Y, "Choose cartridge type:", COLOR_TEXT);
    screen_draw_text(MARGIN_X, HELP_Y, "A: Select", COLOR_TEXT);

    int selected = MODE_GB;
    draw_menu(selected);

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
            draw_status("");
        }

        if (pressed & KEY_A) {
            if (!mode_available[selected]) {
                draw_status("Not available yet");
            } else {
                // Sending gb-companion over multiboot comes next
                draw_status("Multiboot not implemented yet");
            }
        }
    }
}
