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

// Memory
#define VRAM                    ((volatile uint16_t *)0x06000000)
// Cartridge save memory (SRAM or FLASH). 8-bit access only.
#define SAVE_MEMORY             ((volatile uint8_t *)0x0E000000)
// Cartridge ROM
#define ROM                     ((const volatile uint8_t *)0x08000000)
#define ROM_MAX_SIZE            0x02000000

// Display
#define REG_DISPCNT             (*(volatile uint16_t *)(REG_BASE + 0x00))
#define REG_VCOUNT              (*(volatile uint16_t *)(REG_BASE + 0x06))

#define MODE_3                  0x0003  // 240x160 bitmap, 15-bit colors
#define BG2_ON                  0x0400

#define SCREEN_WIDTH            240
#define SCREEN_HEIGHT           160

#define RGB5(r, g, b)           ((uint16_t)((r) | ((g) << 5) | ((b) << 10)))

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

// DMA channel 3. Writing CNT with DMA_ENABLE starts the copy right away; the
// CPU waits until it is done.
#define REG_DMA3SAD             (*(volatile uint32_t *)(REG_BASE + 0x0D4))
#define REG_DMA3DAD             (*(volatile uint32_t *)(REG_BASE + 0x0D8))
#define REG_DMA3CNT             (*(volatile uint32_t *)(REG_BASE + 0x0DC))

#define DMA_32BIT               0x04000000
#define DMA_ENABLE              0x80000000

// Timers. Reading CNT_L gives the counter, writing it sets the reload value.
#define REG_TM0CNT_L            (*(volatile uint16_t *)(REG_BASE + 0x100))
#define REG_TM0CNT_H            (*(volatile uint16_t *)(REG_BASE + 0x102))
#define REG_TM1CNT_L            (*(volatile uint16_t *)(REG_BASE + 0x104))
#define REG_TM1CNT_H            (*(volatile uint16_t *)(REG_BASE + 0x106))
#define REG_TM2CNT_L            (*(volatile uint16_t *)(REG_BASE + 0x108))
#define REG_TM2CNT_H            (*(volatile uint16_t *)(REG_BASE + 0x10A))

#define TIMER_PRESCALER_64      0x0002  // 262144Hz, one tick is ~3.8us
#define TIMER_PRESCALER_1024    0x0003  // 16384Hz, one tick is ~61us
#define TIMER_START             0x0080

// Serial communication (link port)
#define REG_SIODATA32           (*(volatile uint32_t *)(REG_BASE + 0x120))
#define REG_SIOMULTI2           (*(volatile uint16_t *)(REG_BASE + 0x124))
#define REG_SIOMULTI3           (*(volatile uint16_t *)(REG_BASE + 0x126))
#define REG_SIOCNT              (*(volatile uint16_t *)(REG_BASE + 0x128))
#define REG_SIODATA8            (*(volatile uint16_t *)(REG_BASE + 0x12A))
#define REG_RCNT                (*(volatile uint16_t *)(REG_BASE + 0x134))

// SIOCNT in normal mode
#define SIO_CLK_INT             0x0001  // Internal clock, this side is master
#define SIO_2MHZ                0x0002  // Internal clock at 2MHz instead of 256kHz
#define SIO_RDY                 0x0004  // SI input state (read only)
#define SIO_SO_HIGH             0x0008  // SO output when not transferring
#define SIO_START               0x0080  // Start transfer, cleared when done
#define SIO_8BIT                0x0000
#define SIO_32BIT               0x1000

// RCNT: let SIOCNT select the mode (normal, multiplayer or UART)
#define R_NORMAL                0x0000

// Keypad. Bits are 0 when the key is pressed.
#define REG_KEYINPUT            (*(volatile uint16_t *)(REG_BASE + 0x130))

#define KEY_A                   0x0001
#define KEY_B                   0x0002
#define KEY_SELECT              0x0004
#define KEY_START               0x0008
#define KEY_RIGHT               0x0010
#define KEY_LEFT                0x0020
#define KEY_UP                  0x0040
#define KEY_DOWN                0x0080
#define KEY_R                   0x0100
#define KEY_L                   0x0200
#define KEY_MASK                0x03FF

// Game Pak wait states
#define REG_WAITCNT             (*(volatile uint16_t *)(REG_BASE + 0x204))

#define WAITCNT_SRAM_MASK       0x0003
#define WAITCNT_SRAM_8          0x0003  // 8 cycles, needed for FLASH
// What most games use: SRAM 8 cycles, ROM 3/1 cycles, EEPROM (WS2) 8 cycles
// for the first access, and the prefetch buffer on
#define WAITCNT_GAME            0x4317

#endif // GBA_HARDWARE_H
