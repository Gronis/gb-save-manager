#ifndef HARDWARE_H
#define HARDWARE_H

// gb-common/hardware.h for compiling gb-companion's transfer code on a
// computer (test_gb_protocol.c): what that code uses, in gb_memory. The serial
// control register is read through a function, which is where the model of
// the link cable exchanges a byte once the GB waits for it.

#include "types.h"

#define _ROM                    as_u8_ptr(0x0000)
#define _VRAM                   as_u8_ptr(0x8000)
#define _SCRN1                  0x9C00      // Only used as a number
#define _RAMBANK                as_u8_ptr(0xD000)

#define rSB                     as_u8_ptr(0xFF01)
#define rSC                     (gb_serial_control())
#define rLY                     as_u8_ptr(0xFF44)

#define SCF_START               0x80

volatile uint8_t *gb_serial_control(void);

#endif // HARDWARE_H
