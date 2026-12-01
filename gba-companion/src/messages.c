#include <stdbool.h>
#include <stddef.h>
#include "messages.h"
#include "screen.h"
#include "text.h"

// Pixel position of tile x, y of gb-companion's UI (get_tile_position in
// gb-companion/src/graphics.h), in the zoomed in screen
#define TILE                    8
#define TX(x)                   ((x) * TILE)
#define TY(y)                   (4 + (y) * TILE)

// Where a message puts each text, like pos in gb-companion/src/messages.c. Some
// of gb-companion's images of a text start a few pixels into the tile: those
// texts start with a space here (4 pixels). The check mark and cross are whole
// tiles, the same in the font.
#define pos(x, y)               TX(x), TY(y)

const message_t message_header[] = {
    { pos(2, 0), "Role: Worker" },
    { pos(2, 1), "Cartridge" },      { pos(8, 1), "State:" },
    { pos(2, 2), "Link Cable" },     { pos(8, 2), "State:" },
    { pos(12, 1), TEXT_CROSS },
    { pos(12, 2), TEXT_CROSS },
    { 0, 0, NULL },
};

const message_t message_cartridge_state_ok[] = {
    { pos(12, 1), TEXT_CHECK },
    { 0, 0, NULL },
};

const message_t message_cartridge_state_error[] = {
    { pos(12, 1), TEXT_CROSS },
    { 0, 0, NULL },
};

const message_t message_link_cable_state_ok[] = {
    { pos(12, 2), TEXT_CHECK },
    { 0, 0, NULL },
};

const message_t message_link_cable_state_error[] = {
    { pos(12, 2), TEXT_CROSS },
    { 0, 0, NULL },
};

// gb-companion says "Insert GB/GBC Cartridge" here. This is shorter, so it
// starts two spaces in to stay centered.
const message_t message_insert_gba_cartridge[] = {
    { pos(1, 5), "  Insert GBA Cartridge" },
    { 0, 0, NULL },
};

const message_t message_insert_gbc_link_cable[] = {
    { pos(1, 5), "Connect GBC Link Cable" },
    { 0, 0, NULL },
};

// Not in gb-companion, which sees the cartridge right away. Finding the save
// type of a GBA cartridge can take seconds (see save_detect).
const message_t message_checking_cartridge[] = {
    { pos(2, 5), "Checking Cartridge..." },
    { 0, 0, NULL },
};

const message_t message_waiting_for_leader[] = {
    { pos(2, 5), "Waiting for Leader" },
    { 0, 0, NULL },
};

const message_t message_restoring_save[] = {
    { pos(3, 4), " Restoring SAVE" },
    { 0, 0, NULL },
};

const message_t message_backing_up_save[] = {
    { pos(2, 4), " Backing up SAVE" },
    { 0, 0, NULL },
};

// Not in gb-companion, which writes the save while it receives it. In place of
// the progress bar, until the done or error mark.
const message_t message_writing_save[] = {
    { pos(1, 6), " Writing to Cartridge..." },
    { 0, 0, NULL },
};

const message_t message_transfer_done[] = {
    { pos(12, 4), TEXT_CHECK },
    { 0, 0, NULL },
};

const message_t message_transfer_error[] = {
    { pos(12, 4), TEXT_CROSS },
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
    char text[TEXT_SIZE_LENGTH + sizeof(" file")];
    text_copy(text_size(text, size), " file");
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
