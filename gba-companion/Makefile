###############################################################################
# 	gba-companion: the worker for GBA cartridges, sent to a 2nd GBA by
# 	gba-save-manager with multiboot
###############################################################################
PROJECTNAME			:= gba-companion_mb
OUTPUT 				:= .

###############################################################################
# 	GBA image setup
###############################################################################
GBA_TARGET			:=	mb
GBA_TITLE			:=	GBACOMPANION
GBA_GAME_CODE		:=	0000
GBA_MAKER_CODE		:=	00

include ../gba-common/project.mk

###############################################################################
# 	Build rules
###############################################################################

all: $(BUILD_DIR) $(BUILD_DIR)/$(BIN)

.PHONY: all
