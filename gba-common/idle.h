#ifndef GBA_IDLE_H
#define GBA_IDLE_H

// Something to do while waiting: one function for every wait that has time
// to spare (for the gap between link exchanges, for the screen, while
// searching a cartridge). The leader copies screen rows while it waits for
// the link; gba-companion answers the leader while it waits for the screen
// or searches. NULL (the default) for nothing.

#include <stddef.h>
#include "iwram.h"

void idle_set(void (*function)(void));

// Called by the waits. Inlined, since some of them run from IWRAM.
extern void (*idle_function)(void);

ALWAYS_INLINE void idle(void) {
    if (idle_function != NULL) {
        idle_function();
    }
}

#endif // GBA_IDLE_H
