#
# General notes for the build process:
# ===================================
#
# This is just a wrapper around gb-companion that has both VRAM and RAM
# versions and chooses which one to start depending on if we are running
# on GBA or non-GBA hardware
#

###############################################################################
#	Project Constants
###############################################################################
PROJECTNAME		:=	gb-save-manager
STACK_PTR		:=  0xFFFB
VRAM_ROM		:=  gb-companion.gbc
WRAM_ROM		:=	gb-companion_ram.gbc
OUTPUT			:=	.

###############################################################################
#	Cartridge Header data
###############################################################################
# = so it takes LEADER_TITLE from gb.mk
TITLE			=	$(LEADER_TITLE)
# MBC				:=  0x10	# MBC3 + RAM + BATTERY + TIMER
MBC				:=  0x1B	# MBC5 + RAM + BATTERY
# RAM_SIZE		:=	3		# 32kB
RAM_SIZE		:=	4		# 128kB Need this size for big saves (GB Camera)

###############################################################################
#	Files used to build
###############################################################################
VRAM_PROJ		:=	$(basename $(VRAM_ROM))
WRAM_PROJ		:=	$(basename $(WRAM_ROM))
GEN_HEADERS		:=	$(OUTPUT)/$(VRAM_PROJ)/$(VRAM_PROJ)_gbc.h				\
					$(OUTPUT)/$(WRAM_PROJ)/$(WRAM_PROJ)_gbc.h

include ../gb-common/gb.mk

###############################################################################
#	Options/flags for tools
###############################################################################
CFLAGS			+=	-I$(OUTPUT)/$(VRAM_PROJ) -I$(OUTPUT)/$(WRAM_PROJ)

LDFLAGS			:=	-mjwx -m 												\
					-b _ENTRYPOINT=0x100 									\
					-b _CODE=0x150 											\
					-g _STACK_PTR=$(STACK_PTR)

###############################################################################
#	Build rules
###############################################################################

all: $(BUILD_DIR) $(BUILD_DIR)/$(PROJECTNAME).fixed.gbc $(GEN_HEADERS)

$(BUILD_DIR)/$(PROJECTNAME).gbc: $(BUILD_DIR)/$(PROJECTNAME).ihx
	$(BN) -Z $< $@

$(BUILD_DIR)/$(PROJECTNAME).ihx: $(OBJS)
	$(LD) $(LDFLAGS) -i $@ $^ -e

$(OUTPUT)/$(VRAM_PROJ)/$(VRAM_ROM):
	@(cd .. && make $(VRAM_PROJ) OUTPUT=$(OUTPUT))

$(OUTPUT)/$(WRAM_PROJ)/$(WRAM_ROM):
	@(cd .. && make $(WRAM_PROJ) OUTPUT=$(OUTPUT))
