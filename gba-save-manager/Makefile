###############################################################################
# 	Project Constants
###############################################################################
PROJECTNAME			:= gba-save-manager
GB_MB_ROM   		:= gb-companion_mb.gba
OUTPUT 				:= .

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
SOURCES				:= $(wildcard src/*.c)
HEADERS				:= $(wildcard src/*.h)
ASSEMBLY 			:= $(wildcard src/*.asm)
# Shared with other GBA projects
COMMON_SOURCES		:= ../gba-common/flash.c

###############################################################################
#	Derived variables
###############################################################################
BIN 				:=	$(PROJECTNAME).gba
BUILD_DIR			:=	$(OUTPUT)/$(PROJECTNAME)

OFILES				:=	$(SOURCES:.c=.o) $(ASSEMBLY:.asm=.o) $(COMMON_SOURCES:.c=.o)
OFILES				:=	$(foreach file,$(OFILES), $(BUILD_DIR)/$(notdir $(file)))

GB_MB_PROJ			:=	$(basename $(GB_MB_ROM))
GB_MB_BUILD_DIR		:=	$(OUTPUT)/$(GB_MB_PROJ)
PAYLOAD_GB			:=	$(BUILD_DIR)/gb_companion_mb.bin
PAYLOAD_GB_HEADER	:=	$(BUILD_DIR)/gb_companion_mb_bin.h
FONT_HEADER			:=	$(BUILD_DIR)/font_bin.h

INCLUDES			:=	-Isrc -I../gba-common -I$(BUILD_DIR)


DEFINES				:= 	

###############################################################################
# 	GBA image setup
###############################################################################
# This is the leader ROM the user boots from a flash cartridge
GBA_TARGET			:=	cart
GBA_TITLE			:=	GBASAVEMANA
# EverDrive GBA picks the save type of ROMs not in its database from the
# first character of the game code: 4 is FLASH 128kB. Other flash carts
# search the ROM for the save type string instead (see src/main.c).
GBA_GAME_CODE		:=	4GSM

include ../gba-common/gba.mk

###############################################################################
# 	Build rules
###############################################################################

all: $(BUILD_DIR) $(BUILD_DIR)/$(BIN) $(BUILD_DIR)/save_type.checked

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/$(PROJECTNAME).elf: $(GBA_CRT0) $(GBA_LIBC) $(OFILES) $(GBA_LDSCRIPT) $(GBA_COMMON)/debug_sections.ld
	$(LD) $(LDFLAGS) $(GBA_LDFLAGS) $(GBA_CRT0) $(OFILES) $(GBA_LIBS) -Wl,-Map,$(BUILD_DIR)/$(notdir $@).map -o $@

$(OFILES): $(HEADERS) $(GBA_HEADERS) $(PAYLOAD_GB_HEADER) $(FONT_HEADER)

$(BUILD_DIR)/%.o: src/%.c
	$(CC) $(CFLAGS) $(INCLUDES) $(DEFINES) -c $< -o $@

$(BUILD_DIR)/%.o: ../gba-common/%.c
	$(CC) $(CFLAGS) $(INCLUDES) $(DEFINES) -c $< -o $@

# Flash carts pick the save type by searching the ROM for this string (main.c)
$(BUILD_DIR)/save_type.checked: $(BUILD_DIR)/$(BIN)
	@grep -q FLASH1M_V103 $< || (echo "error: save type string FLASH1M_V103 missing from $<"; false)
	@touch $@

# Assets (same steps as gb-companion)
$(BUILD_DIR)/%.png: ../assets/%.png
	@cp $< $@

%.bin: %.png
	png2bin $<

%_bin.h: %.bin
	bin2c $< $(notdir $(basename $<)) > $(basename $@).h

# Multiboot payloads, padded with zeros to a multiple of 16 bytes as required
# by multiboot. Zeros also survive bin2c, which strips trailing FFh bytes.
$(PAYLOAD_GB): $(GB_MB_BUILD_DIR)/$(GB_MB_ROM)
	cp $< $@
	truncate -s %16 $@

$(GB_MB_BUILD_DIR)/$(GB_MB_ROM): ../$(GB_MB_PROJ:_mb=)/* ../$(GB_MB_PROJ:_mb=)/*/*
	@(cd .. && make $(GB_MB_PROJ) OUTPUT=$(OUTPUT))
