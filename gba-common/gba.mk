###############################################################################
# Shared build setup for GBA images. Replaces devkitARM's gba_rules and
# gba.specs / gba_mb.specs. Only needs an arm-none-eabi gcc toolchain and the
# gbaheader tool (docker/gbaheader).
#
# Include this from a project Makefile, after setting:
#
#   GBA_TARGET      mb (runs from EWRAM, multiboot) or cart (runs from ROM)
#   BUILD_DIR       where boot.o and libc.o are built
#   GBA_TITLE       (optional) header title, up to 12 characters
#   GBA_GAME_CODE   (optional) header game code, up to 4 characters
#   GBA_MAKER_CODE  (optional) header maker code, up to 2 characters
#
# Then link with:
#
#   $(LD) $(LDFLAGS) $(GBA_LDFLAGS) $(GBA_CRT0) <objects> $(GBA_LIBS) -o $@
#
# with $(GBA_CRT0) and $(GBA_LIBC) as dependencies of the linked file.
###############################################################################

GBA_COMMON			:=	$(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))

# Headers shared by all GBA projects. Add to the dependencies of objects.
GBA_HEADERS			:=	$(wildcard $(GBA_COMMON)/*.h)

###############################################################################
# 	Tools
###############################################################################
PREFIX				:=	arm-none-eabi-
CC					:=	$(PREFIX)gcc
LD					:=	$(PREFIX)gcc
OBJCOPY				:=	$(PREFIX)objcopy
OBJDUMP				:=	$(PREFIX)objdump
HEADER				:=	gbaheader

###############################################################################
# 	Link setup
###############################################################################
GBA_TARGET			?=	mb
GBA_LDSCRIPT		:=	$(GBA_COMMON)/$(GBA_TARGET).ld
GBA_CRT0			:=	$(BUILD_DIR)/boot.o
GBA_LIBC			:=	$(BUILD_DIR)/libc.o

# -nostdlib: no C library or startup files, boot.S is the startup code.
# libgcc is still linked, for compiler helpers like integer division. libc.o
# has the few C library functions GCC may call by itself (memset etc).
GBA_LDFLAGS			:=	-nostdlib -L$(GBA_COMMON) -T $(GBA_LDSCRIPT) \
						-Wl,--gc-sections \
						-Wl,--orphan-handling=error \
						-Wl,--no-warn-rwx-segments
GBA_LIBS			:=	$(GBA_LIBC) -lgcc

GBA_HEADER_FLAGS	:=	$(if $(GBA_TITLE),-t $(GBA_TITLE)) \
						$(if $(GBA_GAME_CODE),-c $(GBA_GAME_CODE)) \
						$(if $(GBA_MAKER_CODE),-m $(GBA_MAKER_CODE))

###############################################################################
# 	Rules
###############################################################################
# The rules below must not become the default goal of the including Makefile
GBA_DEFAULT_GOAL	:=	$(.DEFAULT_GOAL)

$(GBA_CRT0): $(GBA_COMMON)/boot.S $(GBA_COMMON)/gba.mk
	@mkdir -p $(dir $@)
	$(CC) -mcpu=arm7tdmi -c $< -o $@

# Built with the project's CFLAGS, so it uses the same instruction set. Each
# function in its own section, so the linker drops the ones not used.
$(GBA_LIBC): $(GBA_COMMON)/libc.c $(GBA_COMMON)/gba.mk
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -ffreestanding -ffunction-sections -fno-tree-loop-distribute-patterns -c $< -o $@

%.gba: %.elf
	$(OBJCOPY) -O binary $< $@
	$(HEADER) $(GBA_HEADER_FLAGS) $@

# Empty means the next rule in the including Makefile becomes the default goal
.DEFAULT_GOAL		:=	$(GBA_DEFAULT_GOAL)
