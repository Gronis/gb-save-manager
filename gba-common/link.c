#include "link.h"
#include "hardware.h"
#include "idle.h"
#include "timer.h"

// TIMER_LINK counts the time since the last exchange: for the leader to keep
// the gap, and for the worker to give up waiting
#define WORKER_TIMEOUT          TIMER_MS(2000)

#define WORKER_MODE             (SIO_8BIT | SIO_SO_HIGH)

// After ~4s without exchanges the timer wraps around to 0, which at worst
// waits one extra gap
ALWAYS_INLINE void wait_since_last_exchange(uint16_t gap) {
    if (timer_started(TIMER_LINK)) {
        while (timer_ticks(TIMER_LINK) < gap) {
            idle();
        }
    }
}

void link_wait(uint16_t gap) {
    wait_since_last_exchange(gap);
}

IWRAM_CODE uint32_t link_exchange(uint32_t data, int bits, uint16_t gap) {
    wait_since_last_exchange(gap);
    REG_RCNT = R_NORMAL;
    REG_SIOCNT = (bits == 32 ? SIO_32BIT : SIO_8BIT) | SIO_CLK_INT;
    if (bits == 32) {
        REG_SIODATA32 = data;
    } else {
        REG_SIODATA8 = data;
    }
    REG_SIOCNT |= SIO_START;
    while (REG_SIOCNT & SIO_START);
    uint32_t reply = bits == 32 ? REG_SIODATA32 : (uint8_t)REG_SIODATA8;
    timer_restart(TIMER_LINK);
    return reply;
}

IWRAM_CODE void link_worker_init(void) {
    REG_RCNT = R_NORMAL;
    REG_SIOCNT = WORKER_MODE;
}

IWRAM_CODE void link_send(uint8_t byte) {
    REG_SIOCNT = WORKER_MODE;
    REG_SIODATA8 = byte;
    REG_SIOCNT = WORKER_MODE | SIO_START;
}

IWRAM_CODE bool link_done(void) {
    return !(REG_SIOCNT & SIO_START);
}

IWRAM_CODE uint8_t link_received(void) {
    return (uint8_t)REG_SIODATA8;
}

IWRAM_CODE bool link_receive(uint8_t *byte) {
    timer_restart(TIMER_LINK);
    while (!link_done()) {
        if (timer_ticks(TIMER_LINK) >= WORKER_TIMEOUT) {
            return false;
        }
    }
    *byte = link_received();
    return true;
}
