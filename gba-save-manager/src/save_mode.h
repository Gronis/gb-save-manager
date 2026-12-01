#ifndef SAVE_MODE_H
#define SAVE_MODE_H

#include "companion.h"

// Back up or restore the save of a cartridge in a 2nd GBA: send the companion
// to it over multiboot, wait for the cartridge, then transfer the save between
// the cartridge and this flash cart's save memory. Same screens for every
// cartridge type, only the companion differs.
void run_save_mode(const companion_t *companion);

#endif // SAVE_MODE_H
