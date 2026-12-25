# New hats and masks, also for Miis

A hat or mask can be a new item with its own number, like an added outfit. No stock piece is replaced, it needs no unlocking, and Miis and Sportsmates can wear it.
It is on the **Custom Items** page only (Customize, Custom Items, tab Hats or Masks). A puts it on, A again takes it off.
**Status: seen on a console on 2026-12-24 with one Mii (Guest): beanie, bandana and raised hood in the menus and in tennis matches. Other Miis and hairstyles were only checked on the PC, Sportsmates not on a console.**

## Make one

1. Model it at the place where it is worn, on the head of a character in the T-pose of the outfit files (the head bone is 1.228 m up). Save an `npz` with `V`, `N`, `UV` (0 to 1, from the top left) and `T`, and a square PNG texture. Bone weights are not needed: everything follows the head.
2. Pack it: `python -I tools/elsa_pack.py SETTINGS.json OUT_FOLDER`

```json
{"id": "yourname.red-cap", "name": "Red Cap", "author": "Your Name", "version": "1.0.0", "category": "customization", "about": "A red cap.",
 "piece": "hat", "mesh": "cap.npz", "texture": "cap.png", "icon": "icon-512.png", "card": "card.png", "number": 170,
 "donor": "Ply_ClothesX.bfres.zs", "donor_thumb": "Thumb_PlayerEquipmentClothes_X.bfres.zs"}
```

| Setting | Meaning |
|---|---|
| `piece` | `hat` or `mask` |
| `number` | wish for the number, 148 to 255. ELSA gives another one if it is taken |
| `donor`, `donor_thumb` | model and icon file of an outfit from your own game or mod; its shader file must be the one in `shaders` (standard: `Ply_Clothes19`) |
| `hair_of_sportsmates` | `All`, `FrontOnly`, `Half` (standard) or `None`: how much hair of the game's own people stays |
| `flat_nose` | `false` for a mask that leaves the nose free |

An outfit with a raised hood gets `"hood": true`. In `mod.ini` the results are `hair = hat` (Miis show the hair they have for hats) and `nose = flat`.

## How it works (`source/hats.cpp`)

| Problem in the game | What ELSA does |
|---|---|
| The check of a look refuses hats and masks on a Mii (`0xc3a4d8`) | shows the check a copy without the added pieces |
| A hat hangs on the hair item, a mask on the head item. A Mii has no hair item, so a hat would never appear | hangs added pieces on the player (`0xbe37a4`). The model's bone is called `Follow_Head`, and the game moves such bones with the player's head |
| A replay keeps only the first 24 bones of a hat or mask, and `Follow_Head` is a later one, so the piece would float above the head | records the place of the head bone as that of bone 23 and puts it back while the replay plays (`Replay` in `hats.cpp`). So nothing of your model may hang on the bones 20 to 23; `tools/hat.py` hangs everything on the head |
| Some of the hair for hats still sticks out, and noses reach through a mask | moves those points inside the piece, see "Hair under the piece" |
| Hair comes through the hat | builds every Mii head with its hair for hats and its flat nose too (`0x272c240`: 9 becomes 0x1b, which costs some memory for every Mii), then switches when a piece is worn |
| Confirming a piece that is not in the saved lists stops the game (`0x845424`, `0x845744`) | does not use the game's "confirm" for added pieces, and lets the lists skip their numbers |
| Numbers of mods in the save | the save gets "no hat", "no mask". ELSA keeps the real choice in `state.ini` (`hat user 0 = ...`). The same goes for the look that is remembered when a Sportsmate turns into a Mii (`0x81bf94`) |

## Hair under the piece

The hair for hats has no top, but it still reaches 14 to 52 mm out of a close beanie. So `elsa_pack.py` writes `fit.bin` for every hat, mask and raised hood (for an outfit give `"mesh"` with the bone weights too): how much room the piece leaves in each direction from the middle of the head (`tools/fit.py`). The limit is lower a little inside the edge, so the hair runs in under it.
While a Mii wears the piece, ELSA moves the points of the hair that lie outside that room. A mask does this with the nose, the nose line and the beard too. The points as they were are kept and put back when the piece comes off. Only the picture data of that one head changes, never the Mii.

| Fact | Value |
|---|---|
| The library makes a part of a head | `MiiShape_Load` 0x802060. ELSA takes over the calls at 0x8014c4 (face, always first), 0x8016d4 (forehead, hair, hat), 0x801860 (beard), 0x801a70 (nose, nose line) |
| Where the parts of a Mii are | head + 0x308 is the `MiiModel`, + 0xd0 the library's model; parts at + 0x4c8, 0x270 bytes each: 0 beard, 1 face, 2-3 forehead, 4-5 hair, 6-7 hat, 8-9 nose, 10-11 nose line, 12 glasses (normal first, then for hats or flat) |
| Points | part + 0x168 is their size in bytes, 8 for each point: four half precision numbers in the order **up, front, side**, 0. Open with 0x805350, close with 0x805360 (part, size) |
| Size | T-pose of the outfits = point x 0.71875 + 1.1841 up + 0.0026 to the front |
| Real head | half as wide as 0.19 m, front at 0.18, back at -0.24. Eyes and mouth are a layer 4 to 12 mm in front of the face, so a mask must lie at least 15 mm in front of it |

**The shapes on the PC**: `mods/torchbearer/source/miihead.py` in the project folder reads them (`get(kind, index, face_points(face)[0])`) from `local-only/torchbearer-test/mii/mii-shape.bin`. That is the file `ShapeMid.dat` of the owner's console, read out by a test build. It belongs to Nintendo: never commit it or anything made from it.

## Offline only

ELSA already closes both online choices of the title menu while mods are on. In case the game is online anyway, numbers of mods never leave the console: in an online mode the check of a look (`hk_Validate`) turns an added outfit into the stock outfit 1 and takes added hats and masks off, in the caller's own copy, so the Mii itself stays as it is. `hk_SendPlayer` (0x8baff8, the function that every packet with a player's look goes through) does the same with the packet.
**Status: read in the code and tested on the PC. Never tested online, and it must not be.**

Choosing another Mii takes hats and masks off, because the game does that itself.
Test: `python -I tests/run.py MODS GAME_ROMFS OUT MOD_REPOSITORY items` with a hat, a mask, a hood outfit and another outfit in `MODS`.
