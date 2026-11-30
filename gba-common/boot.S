@ GBA startup code (crt0) for both cartridge and multiboot images.
@
@ Replaces devkitARM's gba_crt0. Which kind of image is built is decided by
@ the linker script (cart.ld or mb.ld), not by this file:
@
@   cart.ld:  code runs from ROM (0x08000000).
@   mb.ld:    code runs from EWRAM (0x02000000). The BIOS puts it there when
@             receiving it over the link cable. If the image is started from a
@             cartridge instead, it copies itself to EWRAM first.
@
@ The header fields left as zero (title, game code, maker code, complement
@ check) are filled in after linking by the gbaheader tool.
@
@ GBA hardware docs: https://problemkaputt.de/gbatek.htm

    .syntax unified
    .arm
    .section .crt0, "ax", %progbits

@##############################################################################
@ Cartridge header (0x00 - 0xBF)
@##############################################################################
    .global _start
_start:
    b       multiboot_entry                 @ 0x00: Entry point from cartridge

    @ 0x04: Nintendo logo. The BIOS refuses to boot without it.
    .byte   0x24, 0xFF, 0xAE, 0x51, 0x69, 0x9A, 0xA2, 0x21
    .byte   0x3D, 0x84, 0x82, 0x0A, 0x84, 0xE4, 0x09, 0xAD
    .byte   0x11, 0x24, 0x8B, 0x98, 0xC0, 0x81, 0x7F, 0x21
    .byte   0xA3, 0x52, 0xBE, 0x19, 0x93, 0x09, 0xCE, 0x20
    .byte   0x10, 0x46, 0x4A, 0x4A, 0xF8, 0x27, 0x31, 0xEC
    .byte   0x58, 0xC7, 0xE8, 0x33, 0x82, 0xE3, 0xCE, 0xBF
    .byte   0x85, 0xF4, 0xDF, 0x94, 0xCE, 0x4B, 0x09, 0xC1
    .byte   0x94, 0x56, 0x8A, 0xC0, 0x13, 0x72, 0xA7, 0xFC
    .byte   0x9F, 0x84, 0x4D, 0x73, 0xA3, 0xCA, 0x9A, 0x61
    .byte   0x58, 0x97, 0xA3, 0x27, 0xFC, 0x03, 0x98, 0x76
    .byte   0x23, 0x1D, 0xC7, 0x61, 0x03, 0x04, 0xAE, 0x56
    .byte   0xBF, 0x38, 0x84, 0x00, 0x40, 0xA7, 0x0E, 0xFD
    .byte   0xFF, 0x52, 0xFE, 0x03, 0x6F, 0x95, 0x30, 0xF1
    .byte   0x97, 0xFB, 0xC0, 0x85, 0x60, 0xD6, 0x80, 0x25
    .byte   0xA9, 0x63, 0xBE, 0x03, 0x01, 0x4E, 0x38, 0xE2
    .byte   0xF9, 0xA2, 0x34, 0xFF, 0xBB, 0x3E, 0x03, 0x44
    .byte   0x78, 0x00, 0x90, 0xCB, 0x88, 0x11, 0x3A, 0x94
    .byte   0x65, 0xC0, 0x7C, 0x63, 0x87, 0xF0, 0x3C, 0xAF
    .byte   0xD6, 0x25, 0xE4, 0x8B, 0x38, 0x0A, 0xAC, 0x72
    .byte   0x21, 0xD4, 0xF8, 0x07

    .space  12                              @ 0xA0: Game title
    .space  4                               @ 0xAC: Game code
    .space  2                               @ 0xB0: Maker code
    .byte   0x96                            @ 0xB2: Fixed value
    .byte   0x00                            @ 0xB3: Main unit code
    .byte   0x00                            @ 0xB4: Device type
    .space  7                               @ 0xB5: Reserved
    .byte   0x00                            @ 0xBC: Software version
    .byte   0x00                            @ 0xBD: Complement check
    .space  2                               @ 0xBE: Reserved

@##############################################################################
@ Multiboot header (0xC0 - 0xDF)
@##############################################################################
multiboot_entry:
    b       start_vector                    @ 0xC0: Entry point from multiboot

    .global __boot_method
__boot_method:
    .byte   0                               @ 0xC4: Written by BIOS
    .global __slave_number
__slave_number:
    .byte   0                               @ 0xC5: Written by BIOS
    .space  26                              @ 0xC6: Not used

@##############################################################################
@ Startup (0xE0)
@##############################################################################
start_vector:
    @ Disable interrupts (REG_IME = 0). Only bit 0 matters.
    mov     r0, #0x04000000
    str     r0, [r0, #0x208]

    @ Same stack setup as devkitARM. gb-companion_mb depends on the system
    @ mode stack pointer being 0x03007F00 (see gba-switch2gbc).
    mov     r0, #0x12                       @ IRQ mode
    msr     cpsr_fc, r0
    ldr     sp, =0x03007FA0
    mov     r0, #0x1F                       @ System mode
    msr     cpsr_fc, r0
    ldr     sp, =0x03007F00

    @ If linked to run from EWRAM but started from a cartridge, copy the
    @ image from ROM to EWRAM and start over from there. Bit 27 of pc tells
    @ ROM (0x08000000) apart from EWRAM (0x02000000).
    ldr     r0, =_start
    eor     r0, r0, pc
    tst     r0, #0x08000000
    beq     init_memory
    ldr     r1, =0x08000000                 @ Source
    ldr     r2, =__image_start              @ Destination
    ldr     r3, =__image_end
    bl      copy_words
    ldr     r0, =_start
    bx      r0

init_memory:
    @ Copy IWRAM code and data
    ldr     r1, =__iwram_lma
    ldr     r2, =__iwram_start
    ldr     r3, =__iwram_end
    bl      copy_words

    @ Copy EWRAM code and data. Does nothing for multiboot images since
    @ they are already in EWRAM.
    ldr     r1, =__ewram_lma
    ldr     r2, =__ewram_start
    ldr     r3, =__ewram_end
    cmp     r1, r2
    blne    copy_words

    @ Clear zero-initialized data in IWRAM and EWRAM
    ldr     r2, =__bss_start
    ldr     r3, =__bss_end
    bl      clear_words
    ldr     r2, =__ewram_bss_start
    ldr     r3, =__ewram_bss_end
    bl      clear_words

    @ Call main (may be thumb code)
    ldr     r0, =main
    mov     lr, pc
    bx      r0

    @ main returned, restart
    swi     0x000000                        @ SoftReset

@ Copy words from r1 to r2 until r2 reaches r3. All must be word aligned.
copy_words:
    cmp     r2, r3
    ldrlo   r0, [r1], #4
    strlo   r0, [r2], #4
    blo     copy_words
    bx      lr

@ Clear words from r2 until r2 reaches r3. All must be word aligned.
clear_words:
    mov     r0, #0
clear_words_loop:
    cmp     r2, r3
    strlo   r0, [r2], #4
    blo     clear_words_loop
    bx      lr

    .ltorg
