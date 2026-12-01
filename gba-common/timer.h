#ifndef GBA_TIMER_H
#define GBA_TIMER_H

// Timers that count the time since they were restarted, in ticks of 1024 CPU
// cycles: 16384 ticks per second, ~61us each, up to 65535 ticks (4s). Each
// user has its own timer, so their waits never get in each other's way.
//
// The ticks of all timers come from one clock that runs all the time, so the
// first tick after a restart comes 1 to 1024 cycles later: waiting for n ticks
// lasts more than n - 1 and at most n ticks.

#include <stdbool.h>
#include <stdint.h>
#include "hardware.h"
#include "iwram.h"

#define TIMER_LINK              0   // link.c: time since the last exchange
#define TIMER_SAVE              1   // flash.c, eeprom.c: timeouts and delays

#define TIMER_TICKS_PER_SECOND  16384
#define TIMER_TICK_US           61
// Ticks of a time in ms, rounded down
#define TIMER_MS(ms)            ((ms) * TIMER_TICKS_PER_SECOND / 1000)

// Inlined, since the drivers that use them run from IWRAM
ALWAYS_INLINE void timer_restart(int timer) {
    REG_TMCNT_H(timer) = 0;
    REG_TMCNT_L(timer) = 0;
    REG_TMCNT_H(timer) = TIMER_START | TIMER_PRESCALER_1024;
}

ALWAYS_INLINE uint16_t timer_ticks(int timer) {
    return REG_TMCNT_L(timer);
}

// False until the timer was restarted the first time
ALWAYS_INLINE bool timer_started(int timer) {
    return (REG_TMCNT_H(timer) & TIMER_START) != 0;
}

#endif // GBA_TIMER_H
