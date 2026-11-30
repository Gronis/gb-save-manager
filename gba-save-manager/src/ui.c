#include <stdbool.h>
#include <stddef.h>
#include "ui.h"
#include "input.h"

#define PROGRESS_HEIGHT         8

void ui_clear(void) {
    screen_fill_rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, COLOR_BACKGROUND);
}

void ui_title(const char *title) {
    ui_clear();
    screen_draw_text(UI_MARGIN_X, UI_TITLE_Y, title, COLOR_TEXT);
}

void ui_line(int y, const char *text) {
    screen_fill_rect(0, y, SCREEN_WIDTH, LINE_HEIGHT, COLOR_BACKGROUND);
    screen_draw_text(UI_MARGIN_X, y, text, COLOR_TEXT);
}

void ui_clear_lines(int y, int count) {
    screen_fill_rect(0, y, SCREEN_WIDTH, count * LINE_HEIGHT, COLOR_BACKGROUND);
}

void ui_status(const char *line1, const char *line2) {
    ui_line(UI_STATUS_Y, line1);
    ui_line(UI_STATUS_Y + LINE_HEIGHT, line2);
    // Status often comes right before something slow (sync, erase, send),
    // so make sure everything drawn so far is visible first
    screen_flush();
}

void ui_clear_error(void) {
    ui_clear_lines(UI_ERROR_Y, 2);
}

void ui_help(const char *text) {
    ui_line(UI_HELP_Y, text);
}

void ui_progress(int y, uint32_t done, uint32_t total) {
    uint32_t inner = SCREEN_WIDTH - 2 * UI_MARGIN_X - 2;
    uint32_t filled = total == 0 || done >= total ? inner : done * inner / total;
    if (done == 0) {
        // Outline with empty inside
        screen_fill_rect(UI_MARGIN_X, y, inner + 2, PROGRESS_HEIGHT, COLOR_TEXT);
        screen_fill_rect(UI_MARGIN_X + 1, y + 1, inner, PROGRESS_HEIGHT - 2, COLOR_BACKGROUND);
    }
    screen_fill_rect(UI_MARGIN_X + 1, y + 1, filled, PROGRESS_HEIGHT - 2, COLOR_TEXT);
}

uint16_t ui_wait_key(uint16_t mask) {
    input_update();
    while (true) {
        screen_wait_vblank();
        uint16_t pressed = input_update() & mask;
        if (pressed) {
            return pressed;
        }
    }
}

#define MENU_LABEL_X            (UI_MARGIN_X + 10)

void ui_menu(int y, const char *const *labels, const bool *enabled, int count, int selected) {
    ui_clear_lines(y, count);
    for (int i = 0; i < count; ++i) {
        int line_y = y + i * LINE_HEIGHT;
        if (i == selected) {
            screen_draw_text(UI_MARGIN_X, line_y, ">", COLOR_TEXT);
        }
        bool is_enabled = enabled == NULL || enabled[i];
        screen_draw_text(MENU_LABEL_X, line_y, labels[i],
                         is_enabled ? COLOR_TEXT : COLOR_TEXT_DISABLED);
    }
}

bool ui_menu_move(uint16_t pressed, int *selected, int count) {
    if (pressed & KEY_UP) {
        *selected = *selected == 0 ? count - 1 : *selected - 1;
        return true;
    }
    if (pressed & KEY_DOWN) {
        *selected = *selected == count - 1 ? 0 : *selected + 1;
        return true;
    }
    return false;
}
