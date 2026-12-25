# ELSA - Modloader

A mod loader with an in-game menu for **Nintendo Switch Sports 1.5.0** on a Switch with Atmosphère.

**Status:** early version. Seen working on a real Switch, all with the Guest player on the TV: the menu, the title screen, the store with an update, turning mods on and off, the unlock mod, outfits with the same ID, the Custom Items page, added hats, masks, rackets, balls and courts, and full tennis matches. The same goes for the new parts of 0.3.0: Super Speed, CPU Miis, a racket in each hand, and hats that stay on in replays. User profiles, handheld play and several players are not tested with the new parts of 0.2.0 and 0.3.0 yet.

- **Two outfits with the same ID both work.** ELSA gives every added outfit its own free number while the game starts. Mod makers do not have to agree on IDs.
- **A menu in the game** with four tabs: Game Altering, Map Additions, Customization and Store. Turn mods on and off with A, read about them with X.
- **Custom Items**, a button on the Customize screen since 0.2.0: one page with all added outfits, hats, rackets, balls and masks, to try on and to wear. Miis can wear added hats and masks.
- **Tennis options in Match Settings** since 0.3.0: X opens Super Speed, Y opens CPU Miis. Each button shows when its mod is on.
- **A store** that shows the mods of [switch-sports-mods](https://github.com/JediSolar1/switch-sports-mods) and downloads them.
- **Saves stay clean.** The save always holds an outfit of the game. What a player really wears is kept in `sd:/elsa/state.ini`, so removing a mod cannot break a save. Version 0.1.0 had a bug here: it stored damaged Mii data when a Mii wore an added outfit, so the game showed its default character instead. Use 0.1.1 or later, and choose the Mii once more under Customize > Body if that happened to you.
- On the title screen, Play Locally is the big button and ELSA - Modloader is the second one.

Changes start after you close and restart the game. ELSA tells you when that is needed, it never restarts the game itself.

## Install

1. Unpack [ELSA-Modloader-0.3.1.zip](download/ELSA-Modloader-0.3.1.zip) to the root of the SD card.
2. Put mods into `sd:/elsa/mods/`, one folder per mod, or get them from the Store tab.
3. Start the game and choose **ELSA - Modloader** on the title screen.

Remove other Switch Sports mods first: an outfit made for LayeredFS keeps its old ID and does not go through ELSA. A second plugin that uses `subsdk1` or its own `main.npdm` cannot be installed at the same time.

### The game stops at the start, and SaltyNX is installed

ELSA together with SaltyNX (the part behind FPSLocker and ReverseNX-RT) stopped the game at the start on one Switch, with ELSA 0.2.0 and SaltyNX 2.1.4. The likely cause is that the two together need too much memory, but this is not proven. ELSA 0.3.0 needs about 0.5 MB more than 0.2.0, so expect the same.

What helped there: add the line `X0100D2F00D5C0000` to `sd:/SaltySD/exceptions.txt`. SaltyNX then skips Switch Sports. FPSLocker and ReverseNX-RT no longer work in this game, other games are not affected. Do this **before** you install or update ELSA.

With ELSA 0.2.0 and 0.3.0 the game stops when two or more accounts play together and an added outfit is on (Clancy Breach, both Torchbearer outfits, The Contract TB). Update to 0.3.1. The fix is tested on a PC with the game's own code, not yet on a Switch.

**Offline play only.** Use Play Locally. ELSA closes Play with Friends while a mod is on, and removes Play Globally from the title screen.

### Update

From 0.1.4 on, ELSA updates itself: open the **Store** tab, choose the ELSA card and press A when it says Update, then close and restart the game. Older versions need the zip file once more.

ELSA downloads and checks the whole update before it replaces anything. The files of the version before stay in `sd:/elsa/old/`. If the console is switched off in the middle of an update, ELSA finishes it or goes back to the old version at the next start. In the worst case the game starts without mods; then unpack the zip file again.

To uninstall, delete `atmosphere/contents/0100D2F00D5C0000/exefs/subsdk1` and `main.npdm`, and every folder in `atmosphere/exefs_patches` whose name starts with `ELSA`. Delete them together: the patch without the plugin stops the game.

## Make a mod

One folder with a `mod.ini`:

```ini
format = 1
id = yourname.my-mod
name = My Mod
author = Your Name
version = 1.0.0
category = customization
type = files
about = One or two sentences.
```

- `format` is 1, or 2 for the types that came with ELSA 0.2.0: `piece` (hats and masks), `racket`, `ball`, `courts` and `headwear`, and for `files` that add a court. It is 3 for what came with ELSA 0.3.0: `speed`, `miis`, and a racket with `hand_moves`. Older versions then refuse the mod (the Store tab says "Failed") instead of installing it wrongly. Write "Needs ELSA 0.2.0" or "Needs ELSA 0.3.0" in `about` too.
- `id` never changes after the first release.
- `category` is `customization`, `map` or `game`. `type` is `files`, `outfit`, `patch`, `controls` or `courts`.
- `|` in `about` starts a new line.

| Type | Contents |
|---|---|
| `files` | `romfs/...`: files that replace or add to the game's files |
| `patch` | `patch/2F6883E890A578CE341BF36530F0883B705C4834.ips` |
| `outfit` | `romfs/...` of one added outfit. Do not write this by hand, use the packer |
| `controls` | nothing else. It switches on the test controls that are built into ELSA, see below |
| `speed` | nothing else. It switches on Super Speed for tennis, `source/speed.cpp` |
| `miis` | nothing else. It switches on CPU Miis for tennis, `source/cpus.cpp` |
| `courts` | `courts/...`. It switches on the Map Selector. To add a court, use `files` and read [docs/ADD-A-COURT.md](docs/ADD-A-COURT.md) |

`card.qoi` (268 x 306) is the picture in the menu. For outfits, use a screenshot of a Mii who wears it.

The packer turns an ordinary outfit mod, an IPS patch or a folder of changed files into an ELSA mod. It renames the outfit's files so that they belong to your mod only:

```
python -I tools/elsa_pack.py my-mod.json OUT_FOLDER
```

The settings are explained at the top of [tools/elsa_pack.py](tools/elsa_pack.py). It needs Python 3.11 or newer with `numpy`, `byml` and `zstandard`.

If two mods change the same file, the first one in the alphabet wins and the menu says so on the other one.

### Custom Items

The Customize screen has a button that opens a page with every added item, sorted into 12 tabs. `kind` in `mod.ini` chooses the tab: read [docs/CUSTOM-ITEMS.md](docs/CUSTOM-ITEMS.md). New hats and masks, also for Miis: [docs/ADD-A-HAT.md](docs/ADD-A-HAT.md). Tennis rackets: `type = racket`, see `source/rackets.cpp` and `tools/racket.py`. A second model for the free hand and own arm movements: `source/hands.cpp`.

### Do not damage the player's Mii

Outfits made with the packer only add files and cannot do this. A code patch or a change to ELSA itself can: the game saves Mii data **later**, through the pointer it was given. Never pass a local copy of a player's equipment to the game's save function, and test with a Mii, including after a restart. The full story is in [the modding guide](https://github.com/JediSolar1/sports-decomp/blob/main/modding/OUTFITS.md#saving-a-look-without-damaging-the-mii). `tests/test.cpp` checks it.

## Play from a PC, for testing

The mod **Test Controls** (in the Store tab, ELSA 0.1.3 or later) does two things, offline only:

- **A Pro Controller counts as a pair of Joy-Con**, in the menus and before a match. It has no rumble in the game while the mod is on.
- **A PC, or an AI on it, can hold up to four controllers**, with buttons, sticks and swings. No real controller has to be connected.

```
python -I tools/pad.py --ftp SWITCH_IP:5000 "connect 1; press A; wait 60; stick R down; press A"
python -I tools/pad.py --ftp SWITCH_IP:5000 "swing up"
```

The PC only writes `sd:/elsa/control/in.txt`, so any program that can copy a file to the SD card works (`--put` and `--get`). ELSA plays the file frame by frame and answers in `out.txt`. All commands are at the top of [tools/pad.py](tools/pad.py), the file format in [source/pad.cpp](source/pad.cpp). `--ftp` has not been tried on a Switch yet, `--put` and `--get` have. The upward swing hit the ball in the volleyball tutorial; the other swings are not tested yet.

## Build

Needs devkitA64 with the libnx tools, Python with `lz4`, and `main`, `subsdk0`, `sdk` and `rtld` from your own copy of the game:

```
python -I tools/build.py --exefs FOLDER
python -I tests/run.py MODS_FOLDER GAME_ROMFS OUT MOD_REPOSITORY      (Windows, Microsoft C++: checks and pictures of the menu)
```

To publish a new version: raise `ELSA_VERSION` in `source/elsa.hpp`, build, run the tests, then `python -I tools/make_release.py "What is new."` and push. From that moment every ELSA offers the files in `update/`, so test the build on a Switch first.

## How it works

`subsdk1` is loaded next to the game's own program. It takes over SDK calls in the game's import table (files, controllers, graphics), and 22 places in the program jump to it through a small patch, which only fits build `2f6883e890a578ce341bf36530f0883b705c4834`. The code is short and commented: `core.cpp` loads mods and protects the save, `menu.cpp` is the page, `draw.cpp` and `gfx.cpp` put it on the screen, `store.cpp` and `net.cpp` are the store.

The places in the game were found in [the decompilation of Switch Sports](https://github.com/JediSolar1/sports-decomp).

## Licences

The letters in the menu (in `assets/ui.bin`) are [Oxanium](https://github.com/sevmeyer/oxanium), Copyright 2019 The Oxanium Project Authors, under the [SIL Open Font License 1.1](https://openfontlicense.org). The puzzle piece on the Custom Items button is from [Lucide](https://lucide.dev), Copyright Lucide Contributors, under the [ISC License](https://lucide.dev/license). No game files are included. This is a fan project and has nothing to do with Nintendo.
