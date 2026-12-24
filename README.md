# ELSA - Modloader

A mod loader with an in-game menu for **Nintendo Switch Sports 1.5.0** on a Switch with Atmosphère.

**Status:** first version. On a real Switch the menu, the title screen, the unlock mod and outfits with the same ID were seen working. Matches in an added outfit are not tested yet.

- **Two outfits with the same ID both work.** ELSA gives every added outfit its own free number while the game starts. Mod makers do not have to agree on IDs.
- **A menu in the game** with four tabs: Game Altering, Map Additions, Customization and Store. Turn mods on and off with A, read about them with X.
- **A store** that shows the mods of [switch-sports-mods](https://github.com/JediSolar1/switch-sports-mods) and downloads them.
- **Saves stay clean.** The save always holds an outfit of the game. What a player really wears is kept in `sd:/elsa/state.ini`, so removing a mod cannot break a save. Version 0.1.0 had a bug here: it stored damaged Mii data when a Mii wore an added outfit, so the game showed its default character instead. Use 0.1.1 or later, and choose the Mii once more under Customize > Body if that happened to you.
- On the title screen, Play Locally is the big button and ELSA - Modloader is the second one.

Changes start after you close and restart the game. ELSA tells you when that is needed, it never restarts the game itself.

## Install

1. Unpack [ELSA-Modloader-0.1.2.zip](download/ELSA-Modloader-0.1.2.zip) to the root of the SD card.
2. Put mods into `sd:/elsa/mods/`, one folder per mod, or get them from the Store tab.
3. Start the game and choose **ELSA - Modloader** on the title screen.

Remove other Switch Sports mods first: an outfit made for LayeredFS keeps its old ID and does not go through ELSA. A second plugin that uses `subsdk1` or its own `main.npdm` cannot be installed at the same time.

**Offline play only.** Use Play Locally. ELSA closes Play with Friends while a mod is on, and removes Play Globally from the title screen.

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

- `id` never changes after the first release.
- `category` is `customization`, `map` or `game`. `type` is `files`, `outfit` or `patch`.
- `|` in `about` starts a new line.

| Type | Contents |
|---|---|
| `files` | `romfs/...`: files that replace or add to the game's files |
| `patch` | `patch/2F6883E890A578CE341BF36530F0883B705C4834.ips` |
| `outfit` | `romfs/...` of one added outfit. Do not write this by hand, use the packer |

`card.qoi` (268 x 306) is the picture in the menu. For outfits, use a screenshot of a Mii who wears it.

The packer turns an ordinary outfit mod, an IPS patch or a folder of changed files into an ELSA mod. It renames the outfit's files so that they belong to your mod only:

```
python -I tools/elsa_pack.py my-mod.json OUT_FOLDER
```

The settings are explained at the top of [tools/elsa_pack.py](tools/elsa_pack.py). It needs Python 3.11 or newer with `numpy`, `byml` and `zstandard`.

If two mods change the same file, the first one in the alphabet wins and the menu says so on the other one.

### Do not damage the player's Mii

Outfits made with the packer only add files and cannot do this. A code patch or a change to ELSA itself can: the game saves Mii data **later**, through the pointer it was given. Never pass a local copy of a player's equipment to the game's save function, and test with a Mii, including after a restart. The full story is in [the modding guide](https://github.com/JediSolar1/sports-decomp/blob/main/modding/OUTFITS.md#saving-a-look-without-damaging-the-mii). `tests/test.cpp` checks it.

## Build

Needs devkitA64 with the libnx tools, Python with `lz4`, and `main`, `subsdk0`, `sdk` and `rtld` from your own copy of the game:

```
python -I tools/build.py --exefs FOLDER
python -I tests/run.py MODS_FOLDER GAME_ROMFS OUT MOD_REPOSITORY      (Windows, Microsoft C++: checks and pictures of the menu)
```

## How it works

`subsdk1` is loaded next to the game's own program. It takes over SDK calls in the game's import table (files, controllers, graphics), and ten places in the program jump to it through a small patch, which only fits build `2f6883e890a578ce341bf36530f0883b705c4834`. The code is short and commented: `core.cpp` loads mods and protects the save, `menu.cpp` is the page, `draw.cpp` and `gfx.cpp` put it on the screen, `store.cpp` and `net.cpp` are the store.

The places in the game were found in [the decompilation of Switch Sports](https://github.com/JediSolar1/sports-decomp).

## Licences

The letters in the menu (in `assets/ui.bin`) are [Oxanium](https://github.com/sevmeyer/oxanium), Copyright 2019 The Oxanium Project Authors, under the [SIL Open Font License 1.1](https://openfontlicense.org). No game files are included. This is a fan project and has nothing to do with Nintendo.
