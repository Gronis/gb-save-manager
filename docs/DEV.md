## Supported or planned features:

### gb-save-manager.gb

Link Cable (2x GB/GBP/GBC/GBAs):
- (GB) SAVE Backup/Restore

~~Single GB/GBC/GBA:~~
- ~~(GB) QR SAVE Backup~~
- ~~(GB) Audio Cable SAVE Backup~~

### gba-save-manager.gba (Beta)

Link Cable (2x GBAs):
- (GB)  SAVE Backup/Restore
- (GBA) SAVE Backup/Restore

~~Single GBA:~~
- ~~(GBA) QR SAVE Backup~~
- ~~(GBA) Audio Cable SAVE Backup~~

## Developer NOTES

#### ROMs included in others ROMs:
- `gb-companion.gbc` Base ROM with all functionallity, runs in VRAM
- `gb-companion_ram.gbc` Same but runs in WRAM instead
- `gb-companion_mb.gba` Wraps `gb-companion.gbc` so it can be booted from gba mode
- `gba-companion_mb.gba` Same as `gb-companion.gbc` but for gba cartridges. Plain GBA code, made to
  look the same as `gb-companion` on a GBA (same font and layout, zoomed in 2x with the affine registers)

#### ROM inclusion structure:
- gb-save-manager.gb
  - gb-companion.gbc
  - gb-companion_ram.gbc
- gba-save-manager.gba
  - gb-companion_mb.gba
    - gb-companion.gbc
  - gba-companion_mb.gba

### Findings and solutions:

- GBA (while in gbc mode), cannot access data in WRAM if cartridge is disconnected (saftey feature?)
  - Solved by putting code in VRAM instead of WRAM
- VRAM can only be accessed at certain times in GBC mode
  - Solved by turing the screen off and on rapidly and put main logic in VRAM while HRAM and WRAM code can be used to render the screen.
- GB screen is too slow to toggle on and off fast
  - Solved by putting code in RAM instead of VRAM
- GBA data written to WRAM while cartridge is inserted is retained if a cartridge is ejected and then injected again.
  Seems to be controlled by the hardware switch used for detecting GBC games in cartridge slot. This means that we can
  execute code from RAM if cartridge is inserted and we know cartridge will not be ejected.

#### `gb-save-manager.gb` codeflow:
- Init steps:
  - Put gb-companion in VRAM and gb-companion_ram in WRAM
  - If started from GBA, switch execution to gb-companion (VRAM)
  - If started from GB/GBC switch execution to  gb-companion_ram (WRAM)
- Code runs as normal from RAM/VRAM until data transfer should start:
  - Switch execution to RAM which handles data transfer for both leader and worker

#### `gba-save-manager.gba` codeflow:
- The leader runs from a GBA flash cartridge and picks GB/GBC or GBA mode. It asks for a FLASH 128kB save,
  but uses whatever save memory the flash cart gives it (SRAM, FLASH 64kB) for the saves that fit.
  Both modes use the same screens (`save_mode.c`), only the companion it sends differs (`payload.c`).
- It sends the companion to the 2nd GBA by multiboot over a GBC link cable whenever that GBA's BIOS waits for one.
  For GBA games, the 2nd GBA can boot with the game inserted by holding START + SELECT during the boot logo.
- Both companions talk the protocol of `gb-companion/src/transfer.c`. `gba-companion` adds two polls, since GBA saves
  are read and written as a whole: see `common/link_protocol.h`. On the GBA, packets are exchanged by one function
  for both sides (`gba-common/link_transfer.c`), like `transfer.c` does for both roles.
- `gba-companion` looks like `gb-companion` on a GBA: same font (`assets/font.png`, which the text images of
  `gb-companion` were drawn with), same positions, zoomed in 2x with the affine registers.
- `gba-common` holds what both GBA programs use: screen and font, link port and packets, save memory (SRAM, FLASH,
  EEPROM), timers, the idle hook, and the shared build (`project.mk`).
- `gba-companion` finds the save type by searching the game ROM for the ID string of Nintendo's save library
  (SRAM, FLASH 64/128kB, EEPROM). EEPROM size (512 bytes or 8kB) is found by reading it as 8kB: a 512 byte
  EEPROM gives the same data for every block then. An 8kB EEPROM with the same data everywhere looks the same,
  so before a restore a test block is written to find out.
- Host tests: `make -C gba-save-manager/test`, after a `make` (it needs the tile headers of `gb-companion`).
  `test_gb_protocol` and `test_gba_protocol` run the leader against the code of `gb-companion` and `gba-companion`
  as they are.

#### Shared code:
- `common/` is plain C that both the GB (SDCC) and the GBA (GCC) builds compile: the link protocol, what a GB
  cartridge header says about its save (`gb_cartridge.c`), and the rules for images (`assets.mk`). GB projects
  name the files they use (`COMMON_SOURCES`), since SDCC's linker keeps everything it is given.
- `gb-common/gb.mk` and `gba-common/project.mk` are the shared builds of the GB and GBA projects.
