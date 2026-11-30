#ifndef GB_PROTOCOL_H
#define GB_PROTOCOL_H

// Leader side of the save transfer protocol of gb-companion. Each function
// mirrors the leader path of gb-companion/src/transfer.c, so the two can be
// compared side by side. Uses gb_link_exchange for every byte, so it can be
// tested on a computer against a model of the worker (see test/).

#include <stdbool.h>
#include <stdint.h>

// From gb-companion/src/transfer.h
#define GB_DEVICE_MODE_AGB          2
#define GB_TRANSFER_MODE_BACKUP     1
#define GB_TRANSFER_MODE_RESTORE    2
#define GB_PACKET_SIZE              64

// Largest save: 128kB (Gameboy Camera, and the biggest MBC5 saves)
#define GB_MAX_SAVE_SIZE            0x20000

// Header exchanged before a transfer. Same order as send_recv_header in
// gb-companion/src/transfer.c.
typedef struct {
    uint8_t device_mode;
    uint8_t transfer_mode;
    uint8_t mbc;            // Cartridge header 0147h
    uint8_t rom_size;       // Cartridge header 0148h
    uint8_t sram_size;      // Cartridge header 0149h
} gb_header_t;

typedef enum {
    GB_PACKET_OK,
    GB_PACKET_ERROR_NUMBER,     // Worker is at another packet
    GB_PACKET_ERROR_CHECKSUM,   // Data was not the same on both sides
} gb_packet_result_t;

// Header to send as leader. Same as the leader GB, whose cartridge is
// gb-save-manager (MBC5, 128kB SRAM). The worker only uses transfer_mode.
gb_header_t gb_leader_header(uint8_t transfer_mode);

// Send 55h until the worker replies AAh, like wait_for_other_device.
// Returns false if it did not reply within the given number of attempts.
bool gb_sync(uint32_t attempts);

// Exchange headers, like send_recv_header
gb_header_t gb_exchange_header(const gb_header_t *leader);

// Number of packets the worker cartridge has, like
// ram_fn_get_number_of_pkts_sram. 0 for no save or unsupported cartridges.
uint16_t gb_packet_count(const gb_header_t *worker);

// Exchange one packet, like one iteration of ram_fn_perform_transfer: packet
// number, GB_PACKET_SIZE data bytes and checksum. When restoring the leader
// sends data; when backing up it receives into data.
gb_packet_result_t gb_transfer_packet(uint16_t number, uint8_t *data, bool leader_sends);

#endif // GB_PROTOCOL_H
