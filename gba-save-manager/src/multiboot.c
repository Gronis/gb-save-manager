// Multiboot master in normal mode (32-bit), which works over a GBC link cable.
//
// Based on multiboot_handler.c from Pokemon Gen3 to Gen X by Lorenzooone
// (MIT license): https://github.com/Lorenzooone/Pokemon-Gen3-to-Gen-X
// Protocol: https://problemkaputt.de/gbatek.htm#biosmultibootsinglegamepak

#include "multiboot.h"
#include "hardware.h"
#include "bios.h"

#define HEADER_SIZE             0xC0
#define MIN_DATA_SIZE           0x100
#define MAX_DATA_SIZE           0x3FF40

// In normal mode there is only one client, client 1
#define CLIENT_BIT              0x02

// Boot screen palette shown on the client: color 0, direction 0, speed 0
#define PALETTE_DATA            0x81

#define DETECT_ATTEMPTS         15
#define PALETTE_ATTEMPTS        128

// Commands sent by the master. The low byte holds a parameter.
#define CMD_DETECT              0x6200
#define CMD_CONFIRM_CLIENTS     0x6100
#define CMD_PALETTE             0x6300
#define CMD_HANDSHAKE           0x6400

// Replies from the client. The low byte holds data or the client bit.
#define REPLY_READY             0x7200
#define REPLY_ACK               0x7300
#define REPLY_HIGH_BYTE         0xFF00

// GBATEK: "After each transfer, master should wait for Start bit cleared in
// SIOCNT register, followed by a 36us delay." Two changes of VCOUNT is at
// least one full scanline, which is 73us.
static void wait_after_transfer(void) {
    for (int i = 0; i < 2; ++i) {
        uint16_t line = REG_VCOUNT;
        while (REG_VCOUNT == line);
    }
}

static void init_normal_mode_32bit(void) {
    REG_RCNT = R_NORMAL;
    REG_SIOCNT = SIO_32BIT | SIO_CLK_INT;
}

// Send 16 bits and return the client's reply. In normal mode the master sends
// 32 bits with the upper half zero, and the reply is in the upper half.
static uint16_t transfer(uint16_t data) {
    REG_SIODATA32 = data;
    REG_SIOCNT |= SIO_START;
    while (REG_SIOCNT & SIO_START);
    uint16_t reply = REG_SIODATA32 >> 16;
    wait_after_transfer();
    return reply;
}

static bool exchange(uint16_t data, uint16_t expected, multiboot_error_t *error) {
    uint16_t reply = transfer(data);
    if (reply != expected) {
        error->sent = data;
        error->expected = expected;
        error->received = reply;
        return false;
    }
    return true;
}

// The client BIOS replies FFFFh until it is in normal mode, then 0000h, then
// 7202h when ready. GBATEK: send up to 15 times, then "delay 1/16s and
// restart", which the caller does by calling again later.
bool multiboot_probe(uint16_t *reply) {
    init_normal_mode_32bit();
    // Other transfers may have just ended (e.g. gb_link_probe), so also wait
    // before the first one, like the reference implementation does
    wait_after_transfer();
    for (int i = 0; i < DETECT_ATTEMPTS; ++i) {
        *reply = transfer(CMD_DETECT);
        if (*reply == (REPLY_READY | CLIENT_BIT)) {
            return true;
        }
    }
    return false;
}

multiboot_result_t multiboot_send(const uint8_t *image, uint32_t size,
                                  multiboot_error_t *error) {
    uint32_t data_size = size - HEADER_SIZE;
    if (((uintptr_t)image & 3) != 0 || size < HEADER_SIZE ||
        data_size < MIN_DATA_SIZE || data_size > MAX_DATA_SIZE ||
        (data_size & 0xF) != 0) {
        return MULTIBOOT_ERROR_IMAGE;
    }

    init_normal_mode_32bit();

    if (!exchange(CMD_CONFIRM_CLIENTS | CLIENT_BIT, REPLY_READY | CLIENT_BIT, error)) {
        return MULTIBOOT_ERROR_CLIENTS;
    }

    // Header is sent in 16-bit units, even in 32-bit normal mode. The client
    // counts down the remaining units in the high byte of its reply.
    const uint16_t *header = (const uint16_t *)image;
    for (int i = 0; i < HEADER_SIZE / 2; ++i) {
        uint16_t remaining = HEADER_SIZE / 2 - i;
        if (!exchange(header[i], (remaining << 8) | CLIENT_BIT, error)) {
            return MULTIBOOT_ERROR_HEADER;
        }
    }

    if (!exchange(CMD_DETECT, CLIENT_BIT, error)) {
        return MULTIBOOT_ERROR_HEADER_DONE;
    }
    if (!exchange(CMD_DETECT | CLIENT_BIT, REPLY_READY | CLIENT_BIT, error)) {
        return MULTIBOOT_ERROR_RECONFIRM;
    }

    // Send palette until the client replies 73cc, with cc being random data
    // used for encrypting the transfer
    uint16_t reply = 0;
    for (int i = 0; i < PALETTE_ATTEMPTS; ++i) {
        reply = transfer(CMD_PALETTE | PALETTE_DATA);
        if ((reply & REPLY_HIGH_BYTE) == REPLY_ACK) {
            break;
        }
    }
    if ((reply & REPLY_HIGH_BYTE) != REPLY_ACK) {
        error->sent = CMD_PALETTE | PALETTE_DATA;
        error->expected = REPLY_ACK;
        error->received = reply;
        return MULTIBOOT_ERROR_PALETTE;
    }

    // Clients 2 and 3 do not exist in normal mode and count as FFh
    uint8_t client_data = reply & 0xFF;
    uint8_t handshake = 0x11 + client_data + 0xFF + 0xFF;
    reply = transfer(CMD_HANDSHAKE | handshake);
    if ((reply & REPLY_HIGH_BYTE) != REPLY_ACK) {
        error->sent = CMD_HANDSHAKE | handshake;
        error->expected = REPLY_ACK;
        error->received = reply;
        return MULTIBOOT_ERROR_HANDSHAKE;
    }

    // GBATEK: "In Normal mode [...] SIOMULTI2-3 should be forced to FFFFh"
    REG_SIOMULTI2 = 0xFFFF;
    REG_SIOMULTI3 = 0xFFFF;

    multiboot_param_t param = {
        .handshake_data = handshake,
        .client_data = { client_data, 0xFF, 0xFF },
        .palette_data = PALETTE_DATA,
        .client_bit = CLIENT_BIT,
        .boot_srcp = image + HEADER_SIZE,
        .boot_endp = image + size,
    };
    if (bios_multiboot(&param, MULTIBOOT_MODE_NORMAL_256KHZ) != 0) {
        return MULTIBOOT_ERROR_TRANSFER;
    }
    return MULTIBOOT_OK;
}
