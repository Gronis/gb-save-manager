#include <stdbool.h>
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

void ui_error(const char *line1, const char *line2) {
    ui_line(UI_ERROR_Y, line1);
    ui_line(UI_ERROR_Y + LINE_HEIGHT, line2);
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
