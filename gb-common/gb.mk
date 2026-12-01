###############################################################################
# Shared build of the GB projects: gb-companion and gb-save-manager. C and
# assembly files in src/, built with SDCC for the SM83 CPU, and the image
# finished with rgbfix. The GB counterpart of gba-common/project.mk.
#
# Include this from a project Makefile, after setting:
#
#   PROJECTNAME         name of the image and of its folder in OUTPUT
#   OUTPUT              where the build folders go
#   TITLE, MBC, RAM_SIZE
#                       cartridge header, see
#                       https://gbdev.io/pandocs/The_Cartridge_Header.html
#   COMMON_SOURCES      (optional) files of common/ the project uses. SDCC's
#                       linker keeps all code it is given, so only these.
#   GEN_HEADERS         (optional) headers built by the project's own rules,
#                       which the objects need first
#
# Then add to CFLAGS and add the project's own rules: linking differs, since
# the projects run from different addresses. The default goal is all.
###############################################################################

GB_COMMON_DIR		:=	$(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))
COMMON_DIR			:=	$(GB_COMMON_DIR)/../common

# Cartridge title of gb-save-manager. gb-companion runs as the leader in a
# cartridge with this title (see its main.c).
LEADER_TITLE		:=	GBSAVEMANAG

###############################################################################
#	Tools
###############################################################################
CC					:=	sdcc
AS					:=	sdasgb
LD					:=	sdldgb
BN					:=	makebin
FX					:=	rgbfix

###############################################################################
#	Files used to build
###############################################################################
BUILD_DIR			:=	$(OUTPUT)/$(PROJECTNAME)

# src/ sorted alphabetically, then COMMON_SOURCES: code is placed in link
# order, which the memory layout relies on
SOURCES				:=	$(sort $(wildcard src/*.c)) $(addprefix $(COMMON_DIR)/,$(COMMON_SOURCES))
ASSEMBLY			:=	$(wildcard src/*.asm)
HEADERS				:=	$(wildcard src/*.h) $(wildcard $(GB_COMMON_DIR)/*.h) \
						$(wildcard $(COMMON_DIR)/*.h)
OBJS				:=	$(foreach file,$(SOURCES:.c=.rel) $(ASSEMBLY:.asm=.rel), \
							$(BUILD_DIR)/$(notdir $(file)))

###############################################################################
#	Options/flags for tools
###############################################################################
CFLAGS				:=	--verbose --std-c99 -msm83 --opt-code-size --peep-asm \
						--peep-return -Wa-l -Wl-m \
						-Isrc -I$(GB_COMMON_DIR) -I$(COMMON_DIR) -I$(BUILD_DIR)

ASFLAGS				:=	-l -plosgffw -Isrc -I$(GB_COMMON_DIR) -I$(BUILD_DIR)

FXFLAGS				:=	-C -p 0 -v -m $(MBC) -O -r $(RAM_SIZE) -t $(TITLE)

###############################################################################
#	Build rules
###############################################################################
.DEFAULT_GOAL		:=	all

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/%.rel: src/%.c $(HEADERS) $(GEN_HEADERS) Makefile | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.rel: $(COMMON_DIR)/%.c $(HEADERS) $(GEN_HEADERS) Makefile | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.rel: src/%.asm $(GEN_HEADERS) Makefile | $(BUILD_DIR)
	$(AS) $(ASFLAGS) $@ $<

%.fixed.gbc: %.gbc
	@cp $< $@
	$(FX) $(FXFLAGS) $@

include $(COMMON_DIR)/assets.mk
