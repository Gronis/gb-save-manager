#ifndef GBA_LINK_PROTOCOL_H
#define GBA_LINK_PROTOCOL_H

// The protocol of gb-companion (gb-companion/src/transfer.c), spoken by the
// leader (gba-save-manager) with both companions: gb-companion for GB
// cartridges and gba-companion for GBA cartridges. Values are the same as in
// gb-companion/src/transfer.h.
//
// One byte at a time, full duplex, clocked by the leader:
//   - Probe: the leader sends AAh. A worker with a cartridge answers AAh or
//     55h, a worker without one answers C3h.
//   - Sync: the leader sends 55h until the worker answers AAh.
//   - Header: both send link_header_t, byte by byte.
//   - Packets: packet number (low, high byte), LINK_PACKET_SIZE data bytes,
//     then the XOR checksum of the data.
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

#include <stdint.h>

#define LINK_MAGIC_BYTE_SYNC            0xAA
// Answer of a worker without cartridge, so the leader can see that the
// worker is running. Not AAh or 55h, which mean a ready worker.
#define LINK_MAGIC_BYTE_NO_CARTRIDGE    0xC3

#define LINK_DEVICE_MODE_GB             0
#define LINK_DEVICE_MODE_CGB            1
#define LINK_DEVICE_MODE_AGB            2

#define LINK_TRANSFER_MODE_NO_ACTION    0
#define LINK_TRANSFER_MODE_BACKUP       1
#define LINK_TRANSFER_MODE_RESTORE      2

#define LINK_PACKET_SIZE                64

// Header exchanged before a transfer. Same order as send_recv_header in
// gb-companion/src/transfer.c. gb-companion sends the bytes at 0147h-0149h of
// its cartridge header in mbc, rom_size and sram_size.
typedef struct {
    uint8_t device_mode;
    uint8_t transfer_mode;
    uint8_t mbc;
    uint8_t rom_size;
    uint8_t sram_size;
} link_header_t;

// gba-companion sends this in mbc, and the save type (SAVE_* of save.h) in
// sram_size. No GB cartridge type has this value.
#define LINK_MBC_GBA_CARTRIDGE          0xA0

#define LINK_POLL_BYTE                  0x00
#define LINK_TAG_MASK                   0xF0
#define LINK_PREPARED                   0xE0
#define LINK_DONE                       0xD0

#endif // GBA_LINK_PROTOCOL_H
