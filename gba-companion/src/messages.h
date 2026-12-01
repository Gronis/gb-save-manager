#ifndef MESSAGES_H
#define MESSAGES_H

// The screens of gb-companion (gb-companion/src/messages.c), drawn with the
// font its text images were made with, at the same places. The screen is
// zoomed in 2x (see screen_init_zoomed), so one pixel here is one GB pixel
// there.

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int16_t x;
    int16_t y;
    const char *text;       // NULL ends a message
} message_t;

extern const message_t message_header[];
extern const message_t message_cartridge_state_ok[];
extern const message_t message_cartridge_state_error[];
extern const message_t message_link_cable_state_ok[];
extern const message_t message_link_cable_state_error[];
extern const message_t message_insert_gba_cartridge[];
extern const message_t message_insert_gbc_link_cable[];
extern const message_t message_checking_cartridge[];
extern const message_t message_waiting_for_leader[];
extern const message_t message_restoring_save[];
extern const message_t message_backing_up_save[];
extern const message_t message_writing_save[];
extern const message_t message_transfer_done[];
extern const message_t message_transfer_error[];

// Draws over what was there, like tiles on the GB
void render_message(const message_t *message);

// "8 kB file" etc. below the progress bar
void render_save_size(uint32_t size);
void clear_save_size(void);

// Progress bar like gb-companion's: 8 tiles that fill in 8 steps each
void render_progress_bar(void);
void render_progress(uint32_t done, uint32_t total);

// 8 bytes of data as a tile next to SAVE, like gb-companion shows the last
// byte transferred
void render_data_tile(const uint8_t rows[8]);

// Same areas as clear_message_from_row in gb-companion/src/graphics.c
void clear_message(void);
void clear_message_below_first_row(void);

#endif // MESSAGES_H
