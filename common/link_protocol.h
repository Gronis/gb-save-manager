#ifndef COMMON_LINK_PROTOCOL_H
#define COMMON_LINK_PROTOCOL_H

// The protocol over the GBC link cable, between a leader and a worker:
//   - gb-companion (gb-companion/src/transfer.c) as either, between two GBs
//   - gba-save-manager as the leader, with gb-companion or gba-companion as
//     the worker (gba-common/link_transfer.c)
//
// One byte at a time, full duplex, clocked by the leader:
//   - Probe: the leader sends AAh. A worker with a cartridge answers AAh or
//     55h, a worker without one answers C3h.
//   - Sync: the leader sends 55h until the worker answers AAh.
//   - Header: both send link_header_t, byte by byte, in field order.
//   - Packets: packet number (low, high byte), LINK_PACKET_SIZE data bytes,
//     then the XOR checksum of the data. While receiving, a side sends back
//     the last byte it received.
//
// gba-companion adds two steps, since GBA saves can not be read or written
// one byte at a time while the leader sends them (EEPROM takes ~7ms per 8
// bytes, FLASH must be erased first). The leader polls with LINK_POLL_BYTE
// until the answer has the expected tag in its high nibble:
//   - After the header: LINK_PREPARED | save type, once the save is read (or,
//     before a restore, its size is known).
//   - After the last packet of a restore: LINK_DONE | save result, once the
//     save is written.
// Until then gba-companion does not answer, and the leader gets FFh.

#include "stdtypes.h"

#define LINK_MAGIC_BYTE_SYNC            0xAA
// Answer of a worker without cartridge, so the leader can see that the
// worker is running. Not AAh or 55h, which mean a ready worker.
#define LINK_MAGIC_BYTE_NO_CARTRIDGE    0xC3

#define LINK_DEVICE_MODE_GB             0
#define LINK_DEVICE_MODE_CGB            1
#define LINK_DEVICE_MODE_AGB            2

// The worker sends NO_ACTION, the leader what to do. Each side ORs both.
#define LINK_TRANSFER_MODE_NO_ACTION    0
#define LINK_TRANSFER_MODE_BACKUP       1
#define LINK_TRANSFER_MODE_RESTORE      2

#define LINK_PACKET_SIZE                64

// Header exchanged before a transfer, in this order. GB sides send the bytes
// at 0147h-0149h of their cartridge header in mbc, rom_size and sram_size.
// gb-companion keeps the fields in separate variables (rDevice_mode etc. in its
// transfer.h) and sends them in this order (send_recv_header).
typedef struct {
    uint8_t device_mode;
    uint8_t transfer_mode;
    uint8_t mbc;
    uint8_t rom_size;
    uint8_t sram_size;
} link_header_t;

// gba-companion sends this in mbc, and the save type (SAVE_* of
// gba-common/save.h) in sram_size. No GB cartridge type has this value. For
// FLASH it sends the chip's device type in rom_size: the high byte of its ID
// (FLASH_ID_* of gba-common/flash.h), which tells the chips apart.
#define LINK_MBC_GBA_CARTRIDGE          0xA0

#define LINK_POLL_BYTE                  0x00
#define LINK_TAG_MASK                   0xF0
#define LINK_PREPARED                   0xE0
#define LINK_DONE                       0xD0

#endif // COMMON_LINK_PROTOCOL_H
