###############################################################################
# Shared build of the GBA projects made of C files in src/, gba-common/ and
# common/ (code the GB builds share):
# gba-save-manager (the leader) and gba-companion. Builds
# $(BUILD_DIR)/$(PROJECTNAME).gba, with the font of gba-common/screen.c.
#
# Include this from a project Makefile, after setting:
#
#   PROJECTNAME         name of the image and of its folder in OUTPUT
#   OUTPUT              where the build folders go
#   GBA_TARGET, GBA_TITLE, GBA_GAME_CODE, GBA_MAKER_CODE (see gba.mk)
#   GEN_HEADERS         (optional) headers built by the project's own rules,
#                       which the objects need first
#
# Then add the project's own rules. The default goal is all.
###############################################################################

GBA_COMMON_DIR		:=	$(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))
COMMON_DIR			:=	$(GBA_COMMON_DIR)/../common

###############################################################################
# 	Options/flags for tools
###############################################################################
ARCH				:=	-mthumb -mthumb-interwork

CFLAGS				:=	-g -Wall -save-temps -Oz\
						-mcpu=arm7tdmi -mtune=arm7tdmi\
						-fomit-frame-pointer\
						-ffast-math \
						-fno-tree-loop-distribute-patterns \
						$(ARCH)

LDFLAGS				:=	-g $(ARCH)

###############################################################################
#   Files used to build
###############################################################################
# All of gba-common and common: the linker drops what a project does not use
SOURCES				:=	$(wildcard src/*.c) \
						$(filter-out %/libc.c,$(wildcard $(GBA_COMMON_DIR)/*.c)) \
						$(wildcard $(COMMON_DIR)/*.c)
HEADERS				:=	$(wildcard src/*.h) $(wildcard $(COMMON_DIR)/*.h)

BIN 				:=	$(PROJECTNAME).gba
BUILD_DIR			:=	$(OUTPUT)/$(PROJECTNAME)

OFILES				:=	$(foreach file,$(SOURCES:.c=.o), $(BUILD_DIR)/$(notdir $(file)))
FONT_HEADER			:=	$(BUILD_DIR)/font_bin.h

INCLUDES			:=	-Isrc -I$(GBA_COMMON_DIR) -I$(COMMON_DIR) -I$(BUILD_DIR)

include $(GBA_COMMON_DIR)/gba.mk

###############################################################################
# 	Build rules
###############################################################################
.DEFAULT_GOAL		:=	all

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/$(PROJECTNAME).elf: $(GBA_CRT0) $(GBA_LIBC) $(OFILES) $(GBA_LDSCRIPT) $(GBA_COMMON)/debug_sections.ld
	$(LD) $(LDFLAGS) $(GBA_LDFLAGS) $(GBA_CRT0) $(OFILES) $(GBA_LIBS) -Wl,-Map,$(BUILD_DIR)/$(notdir $@).map -o $@

$(OFILES): $(HEADERS) $(GBA_HEADERS) $(FONT_HEADER) $(GEN_HEADERS) | $(BUILD_DIR)

$(BUILD_DIR)/%.o: src/%.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/%.o: $(GBA_COMMON_DIR)/%.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/%.o: $(COMMON_DIR)/%.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# The font, built into font_bin.h by the rules of assets.mk
$(BUILD_DIR)/font.png: $(GBA_COMMON_DIR)/../assets/font.png | $(BUILD_DIR)
	@cp $< $@

include $(COMMON_DIR)/assets.mk
