###############################################################################
# Tests that run on the computer (not the GBA), with its own C compiler:
#
#   make -C gba-save-manager/test
###############################################################################

CC					?=	cc
OUTPUT				:=	../../build/gba-save-manager-test
CFLAGS				:=	-std=gnu17 -Wall -Wextra -I../src -I../../gba-common

TESTS				:=	$(OUTPUT)/test_gb_protocol $(OUTPUT)/test_flash

all: $(TESTS)
	@for test in $(TESTS); do echo "== $$test"; $$test || exit 1; done

$(OUTPUT)/test_gb_protocol: test_gb_protocol.c ../src/gb_protocol.c ../src/gb_protocol.h ../src/gb_link.h
	@mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@

# flash.c is included by test_flash.c
$(OUTPUT)/test_flash: test_flash.c ../../gba-common/flash.c ../../gba-common/flash.h
	@mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) test_flash.c -o $@

.PHONY: all
