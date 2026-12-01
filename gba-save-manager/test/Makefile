###############################################################################
# Tests that run on the computer (not the GBA), with its own C compiler:
#
#   make -C gba-save-manager/test
###############################################################################

CC					?=	cc
OUTPUT				:=	../../build/gba-save-manager-test
COMMON				:=	../../gba-common
COMPANION			:=	../../gba-companion/src
CFLAGS				:=	-std=gnu17 -Wall -Wextra -I../src -I$(COMMON)

TESTS				:=	$(OUTPUT)/test_gb_protocol $(OUTPUT)/test_gba_protocol $(OUTPUT)/test_flash

all: $(TESTS)
	@for test in $(TESTS); do echo "== $$test"; $$test || exit 1; done

# The leader protocol against a model of gb-companion
$(OUTPUT)/test_gb_protocol: test_gb_protocol.c ../src/leader_protocol.c $(COMMON)/link_protocol.c ../src/leader_protocol.h $(COMMON)/link.h $(COMMON)/link_protocol.h $(COMMON)/save.h
	@mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@

# The leader protocol against gba-companion's worker side, as they are
$(OUTPUT)/test_gba_protocol: test_gba_protocol.c ../src/leader_protocol.c $(COMMON)/link_protocol.c ../src/leader_protocol.h $(COMPANION)/worker_protocol.c $(COMPANION)/worker_protocol.h $(COMMON)/link.h $(COMMON)/link_protocol.h $(COMMON)/save.h
	@mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) -I$(COMPANION) -pthread $(filter %.c,$^) -o $@

# flash.c is included by test_flash.c
$(OUTPUT)/test_flash: test_flash.c $(COMMON)/flash.c $(COMMON)/flash.h $(COMMON)/iwram.h
	@mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) test_flash.c -o $@

.PHONY: all
