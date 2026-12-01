#ifndef TRANSFER_H
#define TRANSFER_H

#include "version.h"
#include "types.h"
#include "cartridges.h"
#include "tiles.h"
#include "link_protocol.h"

#define ROLE_WORKER                     0
#define ROLE_LEADER                     1

// Store metadata at the end of RAM. The header (link_header_t) is sent in the
// order of its fields, see send_recv_header. Fixed addresses are written from
// the memory regions of hardware.h (_ROM, _RAMBANK).
#define rRole                           (_RAMBANK - 1)
#define rDevice_mode                    (_RAMBANK - 2)
#define rDevice_mode_remote             (_RAMBANK - 3)
#define rTransfer_mode                  (_RAMBANK - 4)
#define rTransfer_mode_remote           (_RAMBANK - 5)

#define rMBC_mode                       (_ROM     + 0x0147)
#define rMBC_mode_remote                (_RAMBANK - 6)
#define rROM_size                       (_ROM     + 0x0148)
#define rROM_size_remote                (_RAMBANK - 7)
#define rSRAM_size                      (_ROM     + 0x0149)
#define rSRAM_size_remote               (_RAMBANK - 8)

#define rTransferError                  (_RAMBANK - 9)

#define as_addr(addr) as_u8_ptr(((uint16_t)(addr)) << 8)

void ram_fn_enable_cartridge_sram (void);
void ram_fn_disable_cartridge_sram (void);
uint16_t ram_fn_get_number_of_pkts_sram (bool is_leader);

void ram_fn_transfer_header(void);
void ram_fn_perform_transfer(void);

bool send_detect_link_cable_packet(bool use_internal_clock, bool has_cartridge);

#endif // TRANSFER_H
