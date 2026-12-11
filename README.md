# Game Boy Save Manager (gb-save-manager.gb)
A custom Gameboy ROM for backing up and restoring your SAVE files on your old school Gameboy game cartridges using a Link-Cable and two Gameboys!

[Download Page](https://github.com/Gronis/gb-save-manager/releases)

[How to use Video](https://www.youtube.com/watch?v=GsQbhRf-aRk)

<img src="screenshots/animation.svg" alt="Backing up a SAVE: with a GB flash cart, and with a GBA flash cart for GB and GBA games" width="100%"/>

  _  |  _
:---:|:---:
<img src="screenshots/connect_cable.png" alt="isolated" height="200"/> | <img src="screenshots/press_btn.png" alt="isolated" height="200"/>
<img src="screenshots/restore-progress.gif" alt="isolated" height="200"/> | <img src="screenshots/done.png" alt="isolated" height="200"/>

## Use cases
* You want to store your Gameboy cartridge saves in a safe place to be prepared for when the battery life eventually runs out (and the save is lost).
* You have a SAVE file you want to move from a game cartridge onto a micro SD like flash cartridge or emulator device (or vise versa).

## Why
There are certain hardware products you can buy to backup and restore SAVE files from and to your Gameboy cartridges. However, many of us probably have all the necessary hardware at home to do this already, so buying another piece of hardware for 35-50$ just to do this seems unecessary.

## Required hardware
What you need is:
* 2x Gameboys, of any of these models:
  * Gameboy (DMG)*
  * Gameboy Pocket (GBP)
  * Gameboy Color (GBC)
  * Gameboy Advance (GBA)
  * Gameboy Advance SP (GBA SP)

* Gameboy Color Link-Cable (DMG requires an adapter)
* A Gameboy Flash Cartridge, for example:
  * EVERDRIVE-GB X3/X5/X7
  * EZ-FLASH Junior
* A Gameboy or Gameboy Color game that you want to backup/restore the SAVE file to/from

\* Since DMG locks down the cartridge slot, maximum 1 of this device can be used unless you modify the power switch.

### I only have a GBA flash cartridge
⚠️ If you have a gba flash cart, don't try to use it with a gba emulator such as Goomba. That won't work. I'm planning to make a gba version that can be booted from a gba flashcart. You would need to wait for that version. 

**UPDATE**: Release Candidate version here: https://github.com/Gronis/gb-save-manager/issues/8 

This version uses multiboot to send over the worker software over the link cable when the gameboy advance is showing its boot logo. So no need to swap the flash cartridge in and out like for the GB version. This should make it much faster to hot-swap the game cartridge on the worker unit since the leader just sends it over after an accidental reboot.

`gba-save-manager.gba` needs a FLASH 128kB save (called 1M on some flash carts) to fit every save. If the flash cart picks a smaller save type, saves that don't fit show "SAVE too big for flash cart": set the save type of `gba-save-manager.gba` to FLASH 128kB / 1M in the flash cart's menu.

## Save file size
⚠️ Since version 1.2, the default save size has been changed from 32kB to 128kB. This was to support the Gameboy Camera. However, this makes some tools and emulators not work with the save file because it is too big.

So, from version 1.3, I've added a QR code with a link to a simple web tool that can be used for resizing the save file. This is not required, since most emulators and flash cards will just resize the save file to the correct size. But in the rare case that your preferred emulator or flash cart doesn't do this for you, you can resize it using this tool:
* [8kB](https://gronis.github.io/gb-save-manager/#8)
* [32kB](https://gronis.github.io/gb-save-manager/#32)
* [64kB](https://gronis.github.io/gb-save-manager/#64)

## Supported Cartridge Types
Gameboy Cartridges has different chips which works slightly differently. Most if not all original Gameboy and Gameboy Color cartridges should be supported. Here is a list of supported Cartridge Mapper Types:

* MBC1
* MBC2** (From v1.3.2 or higher)
* MBC3
* MBC5
* MBC5 with rumble pack **
* Gameboy Camera (From v1.2 or higher) ***

\*\* The orignal implementation didn't work on real hardware. This version fixes that. There is a note on MBC2 games further down regarding support and compatibility

\*\*\* Only 128kB supported Flash Cartridge will extract all images. Most newer flash cartridges should support this, but older Everdrive cartridges might only support up to 32kB.

## Unsupported Cartridges:
There are also a bunch of multi-rom cartridge and unofficial cartridges. These are most likely unsupported. This includes the official flash cartridge: Nintendo Power "GB Memory Cartridge".

Also, these official games are currently unsupported because of their MBC mapper types (cartridges as listed in the [Game Boy hardware database](https://gbhwdb.gekkio.fi/cartridges/)):

| Mapper | Games |
|---|---|
| MBC6 | **Net de Get: Mini-Game @ 100** (Japan) |
| MBC7 | **Kirby Tilt 'n' Tumble** (USA), **Korokoro Kirby** (Japan), **Command Master** (Japan) |
| HuC-1 | **Pokémon Card GB** (Japan), **Pocket Bomberman** (Japan), **Daikaijuu Monogatari: The Miracle of the Zone II** (Japan) |
| HuC-3 | **Robot Ponkottsu Sun / Star Version** (Japan). Probably also **Robopon Sun Version** (USA) |
| MMM01 | **Momotarou Collection 2** (Japan) |
| TAMA5 | **Game de Hakken!! Tamagotchi: Osucchi to Mesucchi** (Japan) |

The English **Pokémon Trading Card Game** uses MBC5, so only the Japanese **Pokémon Card GB** is affected.

The clock of MBC3 cartridges (e.g. **Pokémon Gold, Silver and Crystal**) is not copied, only the save. After restoring a save onto another cartridge, the time in the game may be off.

## How to use it

The ROM explains what you need to do, but here is an overview:
1. Boot up gb-save-manager.gb from your flash cartridge
2. Unplug the flash cartridge
3. Insert your game to backup/restore
4. Boot up gb-save-manager.gb from your flash cartridge on a 2nd Gameboy
5. Connect a Gameboy Color Link-Cable to both devices
6. Press button to start the backup/restore process

If you choose `Backup`, the save data should be stored on your flash cartridge (typically named `gb-save-manager.X.sav`\*\*\* or similar).

If you choose `Restore`, the save data on the flash cartridge for `gb-save-manager` (typically named `gb-save-manager.X.sav`\*\*\* or similar) is now on the game cartridge.

\*\*\* In the name `gb-save-manager.X.sav`, `X` is the version release, e.g `1.0` or `1.2` etc. The file ending might also be different. For example the EVERDRIVE uses `.srm` instead of the more common `.sav`. When restoring the a save, Double-check the naming of your other save files to make sure you use the correct naming. Otherwise the flash cart won't recognize the save file, and the restore process will fail.

## Tips and Tricks
After a backup, it's good to always boot another game from the flash cartridge before working with the save file (`gb-save-manager.X.sav`). This is because most flash cartridges doesn't copy over the save until it's necessary. So booting another game will force the flash cartridge to move the save from internal SRAM to the SD-card.

### Hot-swapping Game Cartridges
Sometimes the Gameboy can reset when inserting or ejecting a Cartridge. This is becuase of a voltage power drop. To mitigate this, turn off the volume and reduce screen brightness as much as possible so that the device uses as little power as possible.

When injecting a cartridge, a good technique is to nudge the cartridge from side-to-side, little-by-little slowly. This works good on a Gameboy Pocket and Gameboy Color. On Gameboy Advance SP, it's usually best to slightly rotate the cartridge to either right or left, so that the cartridge comes in at a slight angle rather than strait on.

The general idea is to avoid that all pins connect/disconnect at the same time. This can cause an in-rush of current to the cartridge from the Gameboy which is the reason the Gameboy resets.

Some cartridges and consoles are better or worse than others. You typically want as low low power consumption as possible. I have also found out that this issue is much less of a problem on the EVERDRIVE flash cartridge compared to the EZ-FLASH. Unmodified consoles is preferred when hot-swapping game cartridges, especially if using a gameboy advance. Screen mods draw more power than original screens and for GBA, the screen mod can draw extra power when inserting a GB/GBC game cartridge because of a hardware switch that sits in the cartridge slot that swaps between GBA mode and GBC mode. The leader console (the one that never hot-swaps, and has the flash cartridge during the backup process) can be a modded console though without issues.

## Games to watch out for - MBC2 cartridges
A note on these games. First of all, MBC2 save data is tiny, just 256 bytes. But its stored in a way on the cartridge as half bytes. Why is this important? Because different emulators store these saves differently. The common approach is to store them as half bytes, so I decided to go with this approach. If you want to play your save in emulators that uses a different format, like the common mGBA emulator, you need to convert the format. Fortunatly this is possible to do from within mGBA under `File -> Save Games -> Convert save game`.

These are the games affected by this:
* F-1 Race
* Golf
* Kirby's Pinball Land
* Top Rank Tennis

This is how you would convert the save from within mGBA:

<img src="screenshots/mgba_mbc2_convert.png" alt="isolated"/>

## Troubleshooting

### I tried to restore the save file to my game cartridge, but the result is a wiped/empty save file
* When you restored the save, did the tile next to the "SAVE" text flicker similar to this image? If not, the flash cartridge could not read the save. Double check that the naming is the same as the name of the rom (`gb-save-manager.X.sav` or similar) but with correct file ending (`sav`/`srm` depending on the flash cartridge).

<img src="screenshots/restore-progress.gif" alt="isolated" height="200"/>

* If you did see the flicker but it still failed, Have you tried to load the save into an emulator or on the flash cartridge? It might be currupt.

* If the save file seems to work elsewhere and the restore process shows a flickering tile as mentioned, but still yield a wiped/empty save file after a restore, please file an issue and describe what game are working with and each step you have tried.

## How to build

You need `docker` and `make` installed. Then just run `make` to build it. Result should be in `build/gb-save-manager/gb-save-manager.fixed.gbc`

```bash
make
```

## Test in emulator
Use mGBA to test without hardware

### GBC version
You can use a standard build of mGBA to test it by using its built-in support for multiplayer. However, it becomes quite tedious to click "New Multiplayer Window" -> "Open ROM" every time you want to test. The best way to test fast (every build) is to grab a certain version of mGBA (https://github.com/Gronis/mgba) that has added support for cli to specify multiple roms in a single command like and opens both of them in multiplayer mode. Once built, you can use it to test an actual save transfer inside the emulator. Here is what it would look like on MacOS which I use:

```bash
make && ~/mgba/build/qt/mGBA.app/Contents/MacOS/mGBA build/gb-save-manager/gb-save-manager.fixed.gbc build/gb-companion/gb-companion.fixed.gbc
```

### GBA version

The GBA version (`gba-save-manager.gba` as the leader, sending `gba-companion` to the 2nd GBA by multiboot) can be tested the same way. The same mGBA fork also:
- boots a GBA BIOS file given in place of a ROM without a cartridge: that GBA waits for a multiboot image
- has `--multiboot`: the GBAs after the first wait for a multiboot image instead of starting their game, like holding START + SELECT while turning on a GBA
- passes data both ways over the link cable in normal mode (in upstream mGBA, the GBA that drives the clock only receives `FF`)

It needs two things set up once:

1. **Nintendo's GBA BIOS**, use a real gba bios to be able to test multiboot (require for gba version). Pass it with `-b`: it is used by all GBAs. Both then show the GBA logo when they start.
2. **The save type of `gba-save-manager.gba`**: 128kB FLASH. Set in gba config with:
```bash
printf '\n[override.4GSM]\nsavetype=FLASH1M\n' >> ~/.config/mgba/config.ini
```

To test with a gba cartridge:

```bash
make && ~/mgba/build/qt/mGBA.app/Contents/MacOS/mGBA --multiboot -b ~/mgba/gba_bios.bin build/gba-save-manager/gba-save-manager.gba /path/to/game.gba
```

In the leader, choose "GBA". This sends the multiboot image.

## Test on hardware
Which consoles and cartridges to test, and why: [TESTING.md](TESTING.md)
