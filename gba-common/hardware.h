#ifndef GBA_HARDWARE_H
#define GBA_HARDWARE_H

// GBA hardware definitions.
//
// Only what this project uses is defined here. Names follow libgba so code
// that used <gba.h> keeps working unchanged. Access widths and signedness
// match what libgba expands to, since that decides which load/store
// instructions the compiler emits.
//
// GBA hardware docs: https://problemkaputt.de/gbatek.htm

#include <stdint.h>

#define REG_BASE                0x04000000

// Display
#define REG_VCOUNT              (*(volatile uint16_t *)(REG_BASE + 0x06))

// Background control
#define REG_BG0CNT              (*(volatile uint16_t *)(REG_BASE + 0x08))
#define REG_BG1CNT              (*(volatile uint16_t *)(REG_BASE + 0x0A))
#define REG_BG2CNT              (*(volatile uint16_t *)(REG_BASE + 0x0C))
#define REG_BG3CNT              (*(volatile uint16_t *)(REG_BASE + 0x0E))

#define BG_MOSAIC               0x0040

// Background 2 affine parameters
#define REG_BG2PA               (*(volatile int16_t *)(REG_BASE + 0x20))
#define REG_BG2PB               (*(volatile int16_t *)(REG_BASE + 0x22))
#define REG_BG2PC               (*(volatile int16_t *)(REG_BASE + 0x24))
#define REG_BG2PD               (*(volatile int16_t *)(REG_BASE + 0x26))
#define REG_BG2X                (*(volatile int32_t *)(REG_BASE + 0x28))
#define REG_BG2Y                (*(volatile int32_t *)(REG_BASE + 0x2C))

// Windows
#define REG_WIN0H               (*(volatile uint16_t *)(REG_BASE + 0x40))
#define REG_WIN1H               (*(volatile uint16_t *)(REG_BASE + 0x42))
#define REG_WIN0V               (*(volatile uint16_t *)(REG_BASE + 0x44))
#define REG_WIN1V               (*(volatile uint16_t *)(REG_BASE + 0x46))
#define REG_WININ               (*(volatile uint16_t *)(REG_BASE + 0x48))
#define REG_WINOUT              (*(volatile uint16_t *)(REG_BASE + 0x4A))

// Special effects
#define REG_MOSAIC              (*(volatile uint16_t *)(REG_BASE + 0x4C))
#define REG_BLDCNT              (*(volatile uint16_t *)(REG_BASE + 0x50))
#define REG_BLDALPHA            (*(volatile uint16_t *)(REG_BASE + 0x52))
#define REG_BLDY                (*(volatile uint16_t *)(REG_BASE + 0x54))

#endif // GBA_HARDWARE_H
