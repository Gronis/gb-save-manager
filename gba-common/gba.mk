###############################################################################
# Shared build setup for GBA images. Replaces devkitARM's gba_rules and
# gba.specs / gba_mb.specs. Only needs an arm-none-eabi gcc toolchain and the
# gbaheader tool (docker/gbaheader).
#
# Include this from a project Makefile, after setting:
#
#   GBA_TARGET      mb (runs from EWRAM, multiboot) or cart (runs from ROM)
#   BUILD_DIR       where boot.o is built
#   GBA_TITLE       (optional) header title, up to 12 characters
#   GBA_GAME_CODE   (optional) header game code, up to 4 characters
#   GBA_MAKER_CODE  (optional) header maker code, up to 2 characters
#
# Then link with:
#
#   $(LD) $(LDFLAGS) $(GBA_LDFLAGS) $(GBA_CRT0) <objects> $(GBA_LIBS) -o $@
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

# -nostdlib: no C library or startup files, boot.S is the startup code.
# libgcc is still linked, for compiler helpers like integer division.
GBA_LDFLAGS			:=	-nostdlib -L$(GBA_COMMON) -T $(GBA_LDSCRIPT) \
						-Wl,--gc-sections \
						-Wl,--orphan-handling=error \
						-Wl,--no-warn-rwx-segments
GBA_LIBS			:=	-lgcc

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

%.gba: %.elf
	$(OBJCOPY) -O binary $< $@
	$(HEADER) $(GBA_HEADER_FLAGS) $@

# Empty means the next rule in the including Makefile becomes the default goal
.DEFAULT_GOAL		:=	$(GBA_DEFAULT_GOAL)
