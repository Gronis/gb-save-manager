#include <stddef.h>
#include "gb_link.h"
#include "hardware.h"

static uint16_t gap = GB_LINK_GAP_DEFAULT;
static void (*idle_function)(void) = NULL;

uint8_t gb_link_transfer(uint8_t data) {
    REG_RCNT = R_NORMAL;
    REG_SIOCNT = SIO_8BIT | SIO_CLK_INT;
    REG_SIODATA8 = data;
    REG_SIOCNT |= SIO_START;
    while (REG_SIOCNT & SIO_START);
    return (uint8_t)REG_SIODATA8;
}

// Timer 0 counts the time since the last exchange ended. After ~4s without
// exchanges it wraps around to 0, which at worst waits one extra gap.
static void wait_since_last_exchange(uint16_t ticks) {
    if (REG_TM0CNT_H & TIMER_START) {
        while (REG_TM0CNT_L < ticks) {
            if (idle_function != NULL) {
                idle_function();
            }
        }
    }
}

static uint8_t exchange(uint8_t data, uint16_t ticks) {
    wait_since_last_exchange(ticks);
    uint8_t reply = gb_link_transfer(data);
    REG_TM0CNT_H = 0;
    REG_TM0CNT_L = 0;
    REG_TM0CNT_H = TIMER_START | TIMER_PRESCALER_1024;
    return reply;
}

uint8_t gb_link_exchange(uint8_t data) {
    return exchange(data, gap);
}

void gb_link_set_idle(void (*idle)(void)) {
    idle_function = idle;
}

void gb_link_set_gap(uint16_t ticks) {
    gap = ticks;
}

uint16_t gb_link_gap(void) {
    return gap;
}

static gb_link_state_t state_of(uint8_t reply) {
    if (reply == GB_LINK_MAGIC_BYTE_NO_CARTRIDGE) {
        return GB_LINK_NO_CARTRIDGE;
    }
    if (reply == GB_LINK_MAGIC_BYTE_SYNC ||
        reply == (uint8_t)~GB_LINK_MAGIC_BYTE_SYNC) {
        return GB_LINK_CARTRIDGE;
    }
    return GB_LINK_NO_ANSWER;
}

// gb-companion answers once per screen update when it has no cartridge, so its
// answer can be in any of the bytes. That answer counts over an echo of AAh.
gb_link_state_t gb_link_probe(uint8_t *reply) {
    gb_link_state_t state = GB_LINK_NO_ANSWER;
    for (int i = 0; i < GB_LINK_PROBE_BYTES; ++i) {
        uint8_t byte = exchange(GB_LINK_MAGIC_BYTE_SYNC, GB_LINK_GAP_DEFAULT);
        gb_link_state_t byte_state = state_of(byte);
        bool counts = byte_state == GB_LINK_NO_CARTRIDGE || state == GB_LINK_NO_ANSWER;
        if (i == 0 || (counts && byte_state != state)) {
            *reply = byte;
        }
        if (counts) {
            state = byte_state;
        }
    }
    return state;
}
