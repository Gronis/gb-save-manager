#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>
#include "hardware.h"

// Read the keypad once per frame. Returns the keys (KEY_A, KEY_UP, ...) that
// were pressed since the previous call.
uint16_t input_update(void);

#endif // INPUT_H
