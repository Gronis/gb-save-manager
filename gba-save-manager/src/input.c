#include "input.h"

static uint16_t keys_held;

uint16_t input_update(void) {
    uint16_t keys = ~REG_KEYINPUT & KEY_MASK;
    uint16_t pressed = keys & ~keys_held;
    keys_held = keys;
    return pressed;
}
