# Testing on hardware

Link timing and save chips can only be checked on real hardware. This is the smallest set of
consoles and cartridges that reaches every code path. Test the emulator first (see
[Test in emulator](README.md#test-in-emulator)).

## Procedure

For every cartridge in the lists below:

1. **Backup**, then check the save in an emulator.
2. **Restore a different save** (e.g. the save after playing in the emulator), and check that
   the game shows it. This proves the cartridge was written.
3. **Restore the original save**, and check the game again.

Before the restore tests, back up every GBA cartridge once (**detection pass**). A backup does not
change the cartridge. The leader shows the detected save type, the FLASH chip maker and the save
size: note them, they confirm the save types below.

## Consoles

| # | Leader | Worker | Why |
|---|---|---|---|
| H1 | GBC | GBA/SP (GBC mode) | The worker detects that it runs on a GBA (gb-companion's RAM copy depends on it) |
| H2 | GBA/SP (GBC mode) | GBC | The leader detects that it runs on a GBA |
| H3 | DMG (with link adapter) | GB Pocket | DMG/Pocket detection and DMG timing. A DMG can only be the leader: its cartridge slot locks |
| H4 | GBA (GBA flash cart) | GBA, multiboot, GBA cartridge | gba-companion, and the leader's FLASH 128kB save on the flash cart |
| H5 | GBA (GBA flash cart) | GBA, multiboot, GB cartridge | The switch to GBC mode (gba-switch2gbc), then gb-companion |

## GB / GBC cartridges

| # | Cartridge | Covers | Consoles | Why |
|---|---|---|---|---|
| G1 | Zelda: Link's Awakening | MBC1 | H2 | Only MBC1 needs its banking mode set |
| G2 | Kirby's Pinball Land | MBC2, 512B | H3 | RAM inside the MBC, 4 bits per byte |
| G3 | Pokémon Red/Blue | MBC3, 32kB | H1 | RAM bank switching |
| G4 | Pokémon Gold/Silver | MBC3 + clock | H2 | The clock is not copied: the game must still load the save |
| G5 | Pokémon Yellow | MBC5, 32kB | H1, H5 | The most common GBC mapper, and a GB save behind the GBA leader |
| G8 | Tetris | No save | H3 | Must say there is no save |
| G10 | Kirby Tilt 'n' Tumble | MBC7 | H5 | Not supported: must say so |

## GBA cartridges

All on H4.

| # | Cartridge | Save type | Why |
|---|---|---|---|
| A1 | Pokémon Emerald | FLASH 128kB + clock | Bank switching, and as large as the leader's own save |
| A1b | Pokémon LeafGreen or Super Mario Advance 4 | FLASH 128kB | May have the other 128kB chip (Macronix or Sanyo) |
| A2 | Advance Wars 2 | FLASH 64kB | The 64kB path |
| A2b | Golden Sun | FLASH 64kB | A second 64kB chip. Early carts may have an Atmel chip, which writes in pages of 128 bytes |
| A4 | Zelda: The Minish Cap (or what the detection pass shows as 8kB EEPROM) | EEPROM 8kB | 14 bit EEPROM addresses |
| A5 | Super Mario Advance 2 (or what shows as 512B EEPROM) | EEPROM 512B | 6 bit EEPROM addresses. A restore first checks the size by writing a block: on 512B it must find 512B |
| A6 | A4 again, empty: restore an empty save (all FFh), then the real one | EEPROM 8kB | Restoring onto a cartridge without a save. Empty, an 8kB EEPROM reads like 512B: the size check must find 8kB |
| A7 | Metroid Fusion (SRAM print) | SRAM 32kB | SRAM |
| A9 | Classic NES Series: Zelda II | EEPROM | The ROM may be mirrored: the search for the save type then runs to 32MB, slower but it must still find it |

⚠️ If the leader shows **Atmel**, back up before the restore test: a restore erases the chip
first.

## Also test

- **Pull the cartridge during "Checking Cartridge..."**: the next cartridge must not get its save type.
- **Answer B at "Overwrite?"**: the cartridge must keep its save.
- **Pull the link cable during a transfer**: the leader must show an error, never "done".
- **Reboot the worker on H4 and H5**: the leader must send it again.

## Optional

Not in the set above, add them if you have them:

| # | Cartridge | Covers | Why |
|---|---|---|---|
| G6 | Pokémon Pinball | MBC5 + rumble | Bit 3 of the bank number runs the motor |
| G7 | Game Boy Camera | 128kB | The largest save: 16 banks, and the flash cart must keep a 128kB .sav |
| G9 | Pokémon Crystal (Japan) | MBC30, 64kB | The only 64kB GB save, banks above 3 |
| A3 | Any cartridge the leader shows as Atmel | FLASH 64kB | Page writes, only tested against a model so far |
