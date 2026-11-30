#ifndef GBA_BIOS_H
#define GBA_BIOS_H

// GBA BIOS functions (software interrupts).
//
// GBA hardware docs: https://problemkaputt.de/gbatek.htm

#include <stddef.h>
#include <stdint.h>

// The SWI number is encoded differently in thumb and arm instructions
#if defined(__thumb__)
#define BIOS_SWI(number)        "swi " #number
#else
#define BIOS_SWI(number)        "swi " #number " << 16"
#endif

// Parameters for SWI 25h MultiBoot. Layout as in Nintendo's SDK (and libgba),
// 4Ch bytes. GBATEK documents the fields marked "in": the rest is used by the
// BIOS as work memory.
typedef struct {
    uint32_t        reserved1[5];
    uint8_t         handshake_data;     // in: 11h + sum of client_data
    uint8_t         padding;
    uint16_t        handshake_timeout;
    uint8_t         probe_count;
    uint8_t         client_data[3];     // in: random data from client 1-3, FFh if none
    uint8_t         palette_data;       // in: same as sent to the clients
    uint8_t         response_bit;
    uint8_t         client_bit;         // in: bit 1-3 set if client 1-3 is connected
    uint8_t         reserved2;
    const uint8_t  *boot_srcp;          // in: image start, after the C0h byte header
    const uint8_t  *boot_endp;          // in: image end
    const uint8_t  *masterp;
    const uint8_t  *reserved3[3];
    uint32_t        system_work2[4];
    uint8_t         sendflag;
    uint8_t         probe_target_bit;
    uint8_t         check_wait;
    uint8_t         server_type;
} multiboot_param_t;

_Static_assert(offsetof(multiboot_param_t, handshake_data) == 0x14, "MultiBoot layout");
_Static_assert(offsetof(multiboot_param_t, client_data)    == 0x19, "MultiBoot layout");
_Static_assert(offsetof(multiboot_param_t, palette_data)   == 0x1C, "MultiBoot layout");
_Static_assert(offsetof(multiboot_param_t, client_bit)     == 0x1E, "MultiBoot layout");
_Static_assert(offsetof(multiboot_param_t, boot_srcp)      == 0x20, "MultiBoot layout");
_Static_assert(offsetof(multiboot_param_t, boot_endp)      == 0x24, "MultiBoot layout");
_Static_assert(sizeof(multiboot_param_t)                   == 0x4C, "MultiBoot layout");

// Transfer modes for bios_multiboot
#define MULTIBOOT_MODE_NORMAL_256KHZ    0
#define MULTIBOOT_MODE_MULTIPLAY        1
#define MULTIBOOT_MODE_NORMAL_2MHZ      2

// SWI 25h: Send the image to the clients, after the handshake is done.
// Returns 0 on success, 1 on failure.
static inline uint32_t bios_multiboot(const multiboot_param_t *param, uint32_t mode) {
    register uint32_t param_ asm("r0") = (uint32_t)param;
    register uint32_t mode_ asm("r1") = mode;
    asm volatile(
        BIOS_SWI(0x25) :
        "+r"(param_), "+r"(mode_) :
        :
        "r2", "r3", "r12", "memory", "cc"
    );
    return param_;
}

#endif // GBA_BIOS_H
