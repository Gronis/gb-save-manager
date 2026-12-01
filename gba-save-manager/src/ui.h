#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>
#include "screen.h"

// Screen layout
#define UI_MARGIN_X             16
#define UI_TITLE_Y              16
#define UI_PROMPT_Y             40
#define UI_STATUS_Y             100
#define UI_ERROR_Y              (UI_STATUS_Y + 2 * LINE_HEIGHT + 4)
#define UI_HELP_Y               (SCREEN_HEIGHT - 16)

void ui_clear(void);

// Clear the screen and draw a title
void ui_title(const char *title);

// Clear a line and draw text on it
void ui_line(int y, const char *text);

// Clear count lines starting at y
void ui_clear_lines(int y, int count);

// Two status lines at UI_STATUS_Y. Returns once everything drawn so far is
// visible, so it can be used right before something slow.
void ui_status(const char *line1, const char *line2);

// Clear the two lines at UI_ERROR_Y
void ui_clear_error(void);

// Help line at the bottom
void ui_help(const char *text);

// Grey line with details, e.g. on errors, at UI_DETAIL_Y. ui_detail clears
// the line and starts it, the others continue it at x. All return the x
// position after what they drew.
#define UI_DETAIL_Y             UI_ERROR_Y
int ui_detail(const char *text);
int ui_detail_text(int x, const char *text);
int ui_detail_hex(int x, uint32_t value, int digits);
int ui_detail_dec(int x, uint32_t value);

// Progress bar across the screen at y, filled done/total
void ui_progress(int y, uint32_t done, uint32_t total);

// Menu with one label per line from y, and a cursor at the selected one.
// Labels are grey where enabled is false. enabled may be NULL: all enabled.
void ui_menu(int y, const char *const *labels, const bool *enabled, int count, int selected);

// Move selected with the up and down keys in pressed, wrapping around.
// Returns true if it moved.
bool ui_menu_move(uint16_t pressed, int *selected, int count);

// Wait until one of the keys in mask is pressed, and return it
uint16_t ui_wait_key(uint16_t mask);

#endif // UI_H
