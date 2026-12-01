#ifndef TYPES_H
#define TYPES_H

// gb-common/types.h for compiling gb-companion's transfer code on a computer
// (test_gb_protocol.c): the computer's own types, and GB addresses as places
// in gb_memory, the 64kB the GB sees.

#include <stdbool.h>
#include <stdint.h>

extern uint8_t gb_memory[0x10000];

#define as_u8_ptr(v) (&gb_memory[(uint16_t)(v)])

#endif // TYPES_H
