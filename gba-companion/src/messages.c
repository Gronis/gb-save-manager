#include <stdbool.h>
#include <stddef.h>
#include "messages.h"
#include "screen.h"

// Pixel position of tile x, y of gb-companion's UI (get_tile_position in
// gb-companion/src/graphics.h), in the zoomed in screen
#define TILE                    8
#define TX(x)                   ((x) * TILE)
#define TY(y)                   (4 + (y) * TILE)

// Texts start where the ink of gb-companion's text images starts, which is a
// few pixels into their first tile for some. The check mark and cross are
// whole tiles, the same in the font.
const message_t message_header[] = {
    { TX(2), TY(0), "Role: Worker" },
    { TX(2), TY(1), "Cartridge" },      { TX(8), TY(1), "State:" },
    { TX(2), TY(2), "Link Cable" },     { TX(8), TY(2), "State:" },
    { TX(12), TY(1), TEXT_CROSS },
    { TX(12), TY(2), TEXT_CROSS },
    { 0, 0, NULL },
};

const message_t message_cartridge_state_ok[] = {
    { TX(12), TY(1), TEXT_CHECK },
    { 0, 0, NULL },
};

const message_t message_cartridge_state_error[] = {
    { TX(12), TY(1), TEXT_CROSS },
    { 0, 0, NULL },
};

const message_t message_link_cable_state_ok[] = {
    { TX(12), TY(2), TEXT_CHECK },
    { 0, 0, NULL },
};

const message_t message_link_cable_state_error[] = {
    { TX(12), TY(2), TEXT_CROSS },
    { 0, 0, NULL },
};

// gb-companion says "Insert GB/GBC Cartridge" from TX(1). This is shorter,
// so it starts a bit further in to stay centered.
const message_t message_insert_gba_cartridge[] = {
    { TX(1) + 7, TY(5), "Insert GBA Cartridge" },
    { 0, 0, NULL },
};

const message_t message_insert_gbc_link_cable[] = {
    { TX(1) + 1, TY(5), "Connect GBC Link Cable" },
    { 0, 0, NULL },
};

const message_t message_waiting_for_leader[] = {
    { TX(2), TY(5), "Waiting for Leader" },
    { 0, 0, NULL },
};

const message_t message_restoring_save[] = {
    { TX(3) + 5, TY(4), "Restoring SAVE" },
    { 0, 0, NULL },
};

const message_t message_backing_up_save[] = {
    { TX(2) + 5, TY(4), "Backing up SAVE" },
    { 0, 0, NULL },
};

const message_t message_transfer_done[] = {
    { TX(12), TY(4), TEXT_CHECK },
    { 0, 0, NULL },
};

const message_t message_transfer_error[] = {
    { TX(12), TY(4), TEXT_CROSS },
    { 0, 0, NULL },
};

// Clears behind the text first, like tiles on the GB replace what was there
// (e.g. a cross by a check mark)
void render_message(const message_t *message) {
    for (; message->text != NULL; ++message) {
        screen_fill_rect(message->x, message->y, screen_text_width(message->text), TILE,
                         COLOR_BACKGROUND);
        screen_draw_text(message->x, message->y, message->text, COLOR_TEXT);
    }
}

static void clear_tiles(int x_start, int x_end, int y_start, int y_end) {
    screen_fill_rect(TX(x_start), TY(y_start), TX(x_end - x_start),
                     TILE * (y_end - y_start + 1), COLOR_BACKGROUND);
}

void clear_message(void) {
    clear_tiles(1, 15, 4, 7);
}

// clear_message_from_row(2) in gb-companion: its rows count 2 per tile row
void clear_message_below_first_row(void) {
    clear_tiles(1, 15, 5, 7);
}

void clear_save_size(void) {
    clear_tiles(0, 15, 8, 8);
}

void render_save_size(uint32_t size) {
    // E.g. "128 kB file" or "512 B file"
    char text[16];
    bool kilobytes = size >= 1024;
    uint32_t value = kilobytes ? size / 1024 : size;
    const char *unit = kilobytes ? " kB file" : " B file";
    int i = 0;
    for (uint32_t digit = 1000; digit > 0; digit /= 10) {
        if (value >= digit || digit == 1) {
            text[i++] = '0' + value / digit % 10;
        }
    }
    while (*unit != 0) {
        text[i++] = *unit++;
    }
    text[i] = 0;
    int x = (SCREEN_ZOOMED_WIDTH - screen_text_width(text)) / 2;
    screen_draw_text(x, TY(8), text, COLOR_TEXT);
}

// tile_pb_* of gb-companion: lines on rows 2 and 5 of the tiles, filled
// between them, and an end on the tile after
#define BAR_X                   TX(4)
#define BAR_Y                   (TY(6) + 2)
#define BAR_WIDTH               (8 * TILE)
#define BAR_HEIGHT              4

void render_progress_bar(void) {
    screen_fill_rect(BAR_X, BAR_Y, BAR_WIDTH, 1, COLOR_TEXT);
    screen_fill_rect(BAR_X, BAR_Y + BAR_HEIGHT - 1, BAR_WIDTH, 1, COLOR_TEXT);
    screen_fill_rect(BAR_X + BAR_WIDTH, BAR_Y, 1, BAR_HEIGHT, COLOR_TEXT);
    render_progress(0, 1);
}

// Like try_update_progress_bar in gb-companion, which counts up to 63 and
// starts with the first column filled. Fills only the new columns: it runs
// between bytes of a transfer.
static uint32_t filled;

void render_progress(uint32_t done, uint32_t total) {
    uint32_t columns = done * 63 / total + 1;
    if (done == 0) {
        filled = 0;
    }
    screen_fill_rect(BAR_X + filled, BAR_Y + 1, columns - filled, BAR_HEIGHT - 2, COLOR_TEXT);
    filled = columns;
}

void render_data_tile(const uint8_t rows[8]) {
    screen_fill_rect(TX(12), TY(4), TILE, TILE, COLOR_BACKGROUND);
    screen_draw_bits(TX(12), TY(4), rows, COLOR_TEXT);
}
