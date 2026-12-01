###############################################################################
# 	Project Constants
###############################################################################
VRAM_ROM   			:= "no VRAM_ROM project defined, set using make VRAM_ROM=<project>"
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
BNFLAGS				:= 	-Z -s 0xFFFF -o $(CODE_LOC)
FXFLAGS				:= 	-C -p 0 -r 0 -t GBCSAVEMANAGER -v

###############################################################################
#   Files used to build
###############################################################################
SOURCES				:= $(wildcard src/*.c)
HEADERS				:= $(wildcard src/*.h)
ASSEMBLY 			:= $(wildcard src/*.asm)

###############################################################################
#	Derived variables
###############################################################################
GBC_PROJECT			:=	$(basename $(VRAM_ROM))
BIN 				:=	$(GBC_PROJECT)_mb.gba
ELF 				:=	$(GBC_PROJECT)_mb.elf
GBC_BUILD_DIR		:=	$(OUTPUT)/$(GBC_PROJECT)
BUILD_DIR			:=	$(OUTPUT)/$(GBC_PROJECT)_mb

OFILES				:=	$(SOURCES:.c=.o) $(ASSEMBLY:.asm=.o)
OFILES				:=	$(foreach file,$(OFILES), $(BUILD_DIR)/$(notdir $(file)))

INCLUDES			:=	-Isrc -I../gba-common -I$(BUILD_DIR) -I$(GBC_BUILD_DIR)

VRAM_PAYLOAD 		:=	$(subst -,_,$(basename $(VRAM_ROM)))
VRAM_PAYLOAD_HEADER	:=	$(GBC_PROJECT)_gbc.h
VRAM_PAYLOAD_LENGTH	:=	$(VRAM_PAYLOAD)_length
WRAM_PAYLOAD 		:=	$(subst -,_,$(basename $(WRAM_ROM)))
WRAM_PAYLOAD_HEADER	:=	$(basename $(WRAM_ROM))_gbc.h
WRAM_PAYLOAD_LENGTH	:=	$(WRAM_PAYLOAD)_length

DEFINES				:= 	-DVRAM_PAYLOAD_HEADER=\"$(VRAM_PAYLOAD_HEADER)\" \
						-DVRAM_PAYLOAD=$(VRAM_PAYLOAD) \
						-DVRAM_PAYLOAD_LENGTH=$(VRAM_PAYLOAD_LENGTH) \
						-DWRAM_PAYLOAD_HEADER=\"$(WRAM_PAYLOAD_HEADER)\" \
						-DWRAM_PAYLOAD=$(WRAM_PAYLOAD) \
						-DWRAM_PAYLOAD_LENGTH=$(WRAM_PAYLOAD_LENGTH)

###############################################################################
# 	GBA image setup
###############################################################################
GBA_TARGET			:=	mb
# Same header fields as the devkitARM build had (from devkitARM's gbafix)
GBA_TITLE			:=	build
GBA_GAME_CODE		:=	0000
GBA_MAKER_CODE		:=	00

include ../gba-common/gba.mk

###############################################################################
# 	Build rules
###############################################################################

all: $(BUILD_DIR) $(BUILD_DIR)/$(BIN)

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/$(ELF): $(GBA_CRT0) $(GBA_LIBC) $(OFILES) $(GBA_LDSCRIPT) $(GBA_COMMON)/debug_sections.ld
	$(LD) $(LDFLAGS) $(GBA_LDFLAGS) $(GBA_CRT0) $(OFILES) $(GBA_LIBS) -Wl,-Map,$(BUILD_DIR)/$(notdir $@).map -o $@

$(BUILD_DIR)/$(BIN): $(BUILD_DIR)/vram_code.checked

# enter_gbc_mode is copied to VRAM and runs from there. It must not call
# anything outside of itself, since a relative call (bl) would then land
# outside the copied code. main jumps into the copy with "adds r1, #1; bx r1"
# directly after SWI CpuSet, which relies on r1 still holding VRAM_CODE_ADDR.
# Both depend on how the compiler builds the code, so check them every build.
$(BUILD_DIR)/vram_code.checked: $(BUILD_DIR)/$(ELF)
	$(OBJDUMP) -d --no-show-raw-insn $< > $(BUILD_DIR)/$(ELF).dis
	@awk -F'\t' '/<enter_gbc_mode>:/ { f = 1; found = 1; next } /^$$/ { f = 0 } \
		f && $$2 ~ /^blx?$$/ { bad = 1; print "error: enter_gbc_mode calls outside itself: " $$0 } \
		END { if (!found) print "error: enter_gbc_mode not found"; exit bad || !found }' \
		$(BUILD_DIR)/$(ELF).dis
	@awk -F'\t' '/<main>:/ { f = 1; next } /^$$/ { f = 0 } \
		f { i = $$2 " " $$3; if (p2 == "svc 11" && p1 == "adds r1, #1" && i == "bx r1") ok = 1; p2 = p1; p1 = i } \
		END { if (!ok) print "error: main does not jump to VRAM with \"svc 11; adds r1, #1; bx r1\""; exit !ok }' \
		$(BUILD_DIR)/$(ELF).dis
	@touch $@

$(OFILES): $(HEADERS) $(GBA_HEADERS) $(GBC_BUILD_DIR)/$(VRAM_PAYLOAD_HEADER) $(GBC_BUILD_DIR)/$(WRAM_PAYLOAD_HEADER)

$(BUILD_DIR)/%.o: src/%.c
	$(CC) $(CFLAGS) $(INCLUDES) $(DEFINES) -c $< -o $@

# -s: as in common/assets.mk
%_gbc.h: %.gbc
	bin2c -s $< $(notdir $(basename $<)) > $(basename $@).h

$(GBC_BUILD_DIR)/$(VRAM_ROM): ../$(GBC_PROJECT)/* ../$(GBC_PROJECT)/*/*
	@(cd ../$(GBC_PROJECT) && make OUTPUT=$(OUTPUT))
