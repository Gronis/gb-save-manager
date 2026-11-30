/*
 * Linker script for multiboot images. Everything runs from EWRAM, where the
 * BIOS puts the image when receiving it over the link cable (max 256kB).
 *
 * Sections not listed here are an error (--orphan-handling=error), so nothing
 * is silently dropped or placed somewhere unexpected.
 */

OUTPUT_ARCH(arm)
ENTRY(_start)

MEMORY {
    ewram (rwx) : ORIGIN = 0x02000000, LENGTH = 256K
    iwram (rwx) : ORIGIN = 0x03000000, LENGTH = 32K
}

SECTIONS
{
    .text : {
        __image_start = .;
        KEEP(*(.crt0))
        *(.text .text.*)
        *(.glue_7 .glue_7t .vfp11_veneer .v4_bx)
        . = ALIGN(4);
    } > ewram

    .rodata : {
        KEEP(*(.rodata.keep))
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > ewram

    /* Created by the linker for GNU indirect functions, never used here */
    .iplt       : { *(.iplt) }      > ewram
    .rel.iplt   : { *(.rel.iplt) }  > ewram
    .igot.plt   : { *(.igot.plt) }  > ewram
    ASSERT(SIZEOF(.iplt) + SIZEOF(.rel.iplt) + SIZEOF(.igot.plt) == 0,
           "GNU indirect functions are not supported")

    /* Already in EWRAM, nothing to copy at startup */
    .ewram : {
        __ewram_start = .;
        *(.ewram .ewram.*)
        . = ALIGN(4);
        __ewram_end = .;
    } > ewram
    __ewram_lma = LOADADDR(.ewram);

    /* Code and data copied to IWRAM at startup */
    .iwram : {
        __iwram_start = .;
        *(.iwram .iwram.*)
        *(.data .data.*)
        . = ALIGN(4);
        __iwram_end = .;
    } > iwram AT > ewram
    __iwram_lma = LOADADDR(.iwram);
    __image_end = __iwram_lma + SIZEOF(.iwram);

    .bss (NOLOAD) : {
        __bss_start = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > iwram

    .ewram_bss __image_end (NOLOAD) : {
        __ewram_bss_start = .;
        *(.ewram_bss .ewram_bss.*)
        . = ALIGN(4);
        __ewram_bss_end = .;
    } > ewram

    /* Nothing uses unwinding or exceptions */
    /DISCARD/ : {
        *(.ARM.exidx .ARM.exidx.* .ARM.extab .ARM.extab.*)
    }

    INCLUDE debug_sections.ld
}
