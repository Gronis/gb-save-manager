/*
 * Non-loaded sections (debug info, tool metadata). Shared by cart.ld and
 * mb.ld. Listed explicitly because the build uses --orphan-handling=error.
 * Taken from the binutils default linker script.
 */

.comment            0 : { *(.comment) }
.ARM.attributes     0 : { KEEP(*(.ARM.attributes)) KEEP(*(.gnu.attributes)) }

/* DWARF 2 to 4 */
.debug_aranges      0 : { *(.debug_aranges) }
.debug_pubnames     0 : { *(.debug_pubnames) }
.debug_info         0 : { *(.debug_info .gnu.linkonce.wi.*) }
.debug_abbrev       0 : { *(.debug_abbrev) }
.debug_line         0 : { *(.debug_line .debug_line.* .debug_line_end) }
.debug_frame        0 : { *(.debug_frame) }
.debug_str          0 : { *(.debug_str) }
.debug_loc          0 : { *(.debug_loc) }
.debug_macinfo      0 : { *(.debug_macinfo) }
.debug_pubtypes     0 : { *(.debug_pubtypes) }
.debug_ranges       0 : { *(.debug_ranges) }

/* DWARF 5 */
.debug_addr         0 : { *(.debug_addr) }
.debug_line_str     0 : { *(.debug_line_str) }
.debug_loclists     0 : { *(.debug_loclists) }
.debug_macro        0 : { *(.debug_macro) }
.debug_names        0 : { *(.debug_names) }
.debug_rnglists     0 : { *(.debug_rnglists) }
.debug_str_offsets  0 : { *(.debug_str_offsets) }
