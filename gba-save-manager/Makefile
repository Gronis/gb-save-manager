###############################################################################
# 	gba-save-manager: the leader ROM, booted from a GBA flash cartridge
###############################################################################
PROJECTNAME			:= gba-save-manager
OUTPUT 				:= .

# The companions it sends to the 2nd GBA by multiboot, built by other projects
COMPANIONS			:= gb-companion_mb gba-companion_mb

###############################################################################
# 	GBA image setup
###############################################################################
GBA_TARGET			:=	cart
GBA_TITLE			:=	GBASAVEMANA
# EverDrive GBA picks the save type of ROMs not in its database from the
# first character of the game code: 4 is FLASH 128kB. Other flash carts
# search the ROM for the save type string instead (see src/main.c).
GBA_GAME_CODE		:=	4GSM

# Multiboot images, as headers for src/payload.c
PAYLOADS			:=	$(foreach companion,$(COMPANIONS),$(OUTPUT)/$(PROJECTNAME)/$(subst -,_,$(companion)).bin)
GENERATED_HEADERS	:=	$(PAYLOADS:.bin=_bin.h)

include ../gba-common/project.mk

###############################################################################
# 	Build rules
###############################################################################

all: $(BUILD_DIR) $(BUILD_DIR)/$(BIN) $(BUILD_DIR)/save_type.checked

# Flash carts pick the save type by searching the ROM for this string (main.c)
$(BUILD_DIR)/save_type.checked: $(BUILD_DIR)/$(BIN)
	@grep -q FLASH1M_V103 $< || (echo "error: save type string FLASH1M_V103 missing from $<"; false)
	@touch $@

# Multiboot images, padded with zeros to a multiple of 16 bytes as required
# by multiboot. Zeros also survive bin2c, which strips trailing FFh bytes.
$(BUILD_DIR)/gb_companion_mb.bin: $(OUTPUT)/gb-companion_mb/gb-companion_mb.gba | $(BUILD_DIR)
	cp $< $@
	truncate -s %16 $@

$(BUILD_DIR)/gba_companion_mb.bin: $(OUTPUT)/gba-companion_mb/gba-companion_mb.gba | $(BUILD_DIR)
	cp $< $@
	truncate -s %16 $@

$(OUTPUT)/gb-companion_mb/gb-companion_mb.gba: ../gb-companion/* ../gb-companion/*/*
	@(cd .. && make gb-companion_mb OUTPUT=$(OUTPUT))

$(OUTPUT)/gba-companion_mb/gba-companion_mb.gba: ../gba-companion/* ../gba-companion/*/* ../gba-common/* ../assets/*
	@(cd .. && make gba-companion_mb OUTPUT=$(OUTPUT))

.PHONY: all
