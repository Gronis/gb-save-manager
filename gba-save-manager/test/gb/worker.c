// gb-companion as the worker, compiled like its own code: the steps of its
// main() (gb-companion/src/main.c) once it shows "Waiting for Leader", without
// the drawing.

#include "worker.h"
#include "hardware.h"
#include "transfer.h"
#include "start.h"

bool gb_worker_transfer(void) {
    *rDevice_mode = LINK_DEVICE_MODE_AGB;
    *rRole = ROLE_WORKER;
    *rTransfer_mode = LINK_TRANSFER_MODE_NO_ACTION;
    *rTransfer_mode_remote = LINK_TRANSFER_MODE_NO_ACTION;
    *rTransferError = false;

    ram_fn_transfer_header();

    // gb-companion goes on with an unsupported cartridge too, and then reads
    // its cartridge mode through a null pointer: harmless on the GB, where
    // that is ROM, but not here. It transfers nothing either way.
    if (gb_cartridge_mbc_type(*rMBC_mode) == MBC_UNSUPPORTED) {
        return true;
    }
    ram_fn_enable_cartridge_sram();
    ram_fn_perform_transfer();
    ram_fn_disable_cartridge_sram();
    return !*rTransferError;
}

// In start.asm. Only the leader role waits with it.
volatile void wait_n_cycles(uint16_t cycles) {
    (void)cycles;
}
