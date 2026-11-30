#ifndef GB_MODE_H
#define GB_MODE_H

// Back up or restore the save of a GB cartridge in a 2nd GBA: send
// gb-companion to it over multiboot, wait for the cartridge, then transfer
// the save between the cartridge and this flash cart's save memory.
void run_gb_mode(void);

#endif // GB_MODE_H
