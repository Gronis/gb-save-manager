#include "gb_link.h"
#include "hardware.h"

uint8_t gb_link_transfer(uint8_t data) {
    REG_RCNT = R_NORMAL;
    REG_SIOCNT = SIO_8BIT | SIO_CLK_INT;
    REG_SIODATA8 = data;
    REG_SIOCNT |= SIO_START;
    while (REG_SIOCNT & SIO_START);
    return (uint8_t)REG_SIODATA8;
}

bool gb_link_probe(uint8_t *reply) {
    *reply = gb_link_transfer(GB_LINK_MAGIC_BYTE_SYNC);
    return *reply == GB_LINK_MAGIC_BYTE_SYNC ||
           *reply == (uint8_t)~GB_LINK_MAGIC_BYTE_SYNC;
}
