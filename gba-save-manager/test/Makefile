###############################################################################
# Tests that run on the computer (not the GBA), with its own C compiler:
#
#   make -C gba-save-manager/test
#
# test_gb_protocol runs gb-companion's code, which needs the tile headers of
# its build: run make (in the build container) first.
###############################################################################

CC					?=	cc
OUTPUT				:=	../../build/gba-save-manager-test
GBA_COMMON			:=	../../gba-common
COMMON				:=	../../common
COMPANION			:=	../../gba-companion/src
GB_COMPANION		:=	../../gb-companion/src
GB_COMPANION_BUILD	:=	../../build/gb-companion
CFLAGS				:=	-std=gnu17 -Wall -Wextra -I../src -I$(GBA_COMMON) -I$(COMMON)

# gb-companion's code, with the GB headers of gb/ in place of gb-common's.
# Its start.h declares the functions of start.asm volatile, which means
# nothing to other compilers.
GB_CFLAGS			:=	-std=gnu17 -Wall -Wextra -Wno-ignored-qualifiers -Wno-qualified-void-return-type \
						-Igb -I$(COMMON) -I$(GB_COMPANION_BUILD)

LEADER				:=	../src/leader_protocol.c ../src/leader_protocol.h \
						$(COMMON)/gb_cartridge.c $(COMMON)/gb_cartridge.h \
						$(GBA_COMMON)/link_transfer.c $(GBA_COMMON)/link_transfer.h \
						$(GBA_COMMON)/link.h $(COMMON)/link_protocol.h $(GBA_COMMON)/save.h
GB_WORKER			:=	$(OUTPUT)/gb_transfer.o $(OUTPUT)/gb_cartridges.o $(OUTPUT)/gb_worker.o

TESTS				:=	$(OUTPUT)/test_gb_protocol $(OUTPUT)/test_gba_protocol $(OUTPUT)/test_flash

all: $(TESTS)
	@for test in $(TESTS); do echo "== $$test"; $$test || exit 1; done

$(OUTPUT):
	@mkdir -p $(OUTPUT)

# The leader protocol against gb-companion's transfer code, as they are
$(OUTPUT)/test_gb_protocol: test_gb_protocol.c test.h gb/worker.h $(LEADER) $(GB_WORKER) | $(OUTPUT)
	$(CC) $(CFLAGS) -pthread $(filter %.c %.o,$^) -o $@

$(OUTPUT)/gb_%.o: $(GB_COMPANION)/%.c $(wildcard $(GB_COMPANION)/*.h) gb/types.h gb/hardware.h \
				  $(GB_COMPANION_BUILD)/text_a_bin.h | $(OUTPUT)
	$(CC) $(GB_CFLAGS) -c $< -o $@

$(OUTPUT)/gb_worker.o: gb/worker.c gb/worker.h $(wildcard $(GB_COMPANION)/*.h) gb/types.h \
					   gb/hardware.h | $(OUTPUT)
	$(CC) $(GB_CFLAGS) -I$(GB_COMPANION) -c $< -o $@

$(GB_COMPANION_BUILD)/text_a_bin.h:
	@echo "error: gb-companion is not built yet. Run make in the repo root first."
	@false

# The leader protocol against gba-companion's worker side, as they are
$(OUTPUT)/test_gba_protocol: test_gba_protocol.c test.h $(LEADER) $(COMPANION)/worker_protocol.c \
							 $(COMPANION)/worker_protocol.h | $(OUTPUT)
	$(CC) $(CFLAGS) -I$(COMPANION) -pthread $(filter %.c,$^) -o $@

# flash.c is included by test_flash.c
$(OUTPUT)/test_flash: test_flash.c test.h $(GBA_COMMON)/flash.c $(GBA_COMMON)/flash.h \
					  $(GBA_COMMON)/iwram.h | $(OUTPUT)
	$(CC) $(CFLAGS) test_flash.c -o $@

.PHONY: all
