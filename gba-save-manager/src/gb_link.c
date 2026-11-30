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
uint8_t gb_link_exchange(uint8_t data) {
    if (REG_TM0CNT_H & TIMER_START) {
        while (REG_TM0CNT_L < gap) {
            if (idle_function != NULL) {
                idle_function();
            }
        }
    }
    uint8_t reply = gb_link_transfer(data);
    REG_TM0CNT_H = 0;
    REG_TM0CNT_L = 0;
    REG_TM0CNT_H = TIMER_START | TIMER_PRESCALER_1024;
    return reply;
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

gb_link_state_t gb_link_probe(uint8_t *reply) {
    *reply = gb_link_transfer(GB_LINK_MAGIC_BYTE_SYNC);
    if (*reply == GB_LINK_MAGIC_BYTE_NO_CARTRIDGE) {
        return GB_LINK_NO_CARTRIDGE;
    }
    if (*reply == GB_LINK_MAGIC_BYTE_SYNC ||
        *reply == (uint8_t)~GB_LINK_MAGIC_BYTE_SYNC) {
        return GB_LINK_CARTRIDGE;
    }
    return GB_LINK_NO_ANSWER;
}
