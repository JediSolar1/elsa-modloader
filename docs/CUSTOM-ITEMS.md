# Custom Items: the page with every added item

The Customize screen of the game gets a fourth button, **Custom Items**. It opens a page with 12 tabs: Outfits, Hats, Tennis Rackets, Tennis Balls, Masks, Glasses,
Badminton Rackets, Volleyballs, Bowling Balls, Swords, Golf Clubs, Goal Effects. A tab without mods says "No Hat Mods Installed" and so on.
ELSA lists every active mod in the tab of its kind. **Status (25 December 2026, UTC):** seen working on a console with Guest on the TV picture: button, tabs, trying on, wearing outfits, Back, restart of the game. Not tested: user profiles, handheld, `stock_id`, more than two items. A racket was chosen on the page and used in a full tennis match (Ned Antlers thread). Tennis balls work on a console too. The protection against mod numbers online was only tested on the PC.

L and R change the tab, the stick or arrows move, A puts the item on, B goes back, ZL and ZR turn the character.

## Put a mod in a tab

`type = outfit` always lands in Outfits. For everything else add to `mod.ini`:

| Setting | Meaning |
|---|---|
| `kind` | `outfit`, `hat`, `head accessory`, `tennis racket`, `tennis ball`, `mask`, `glasses`, `monocle`, `badminton racket`, `volleyball`, `bowling ball`, `sword`, `golf club`, `goal effect` |
| `stock_id` | only for hat, head accessory, mask, glasses, monocle: the game's number of the piece whose files the mod replaces |

Add `icon.qoi` (127 x 128, transparent background is fine): `python -I tools/elsa_pack.py icon MOD_FOLDER PICTURE.png`, or `"icon"` in the settings of
`elsa_pack.py`. Without it ELSA shows the middle of `card.qoi`, and without a card the symbol of the tab.

## What can be done with an item

| Kind | Listed | Can be put on from the page |
|---|---|---|
| Outfit with an own number (`type = outfit`) | yes | yes |
| Hat, head accessory, mask, glasses, monocle that replaces a stock piece (`stock_id`) | yes | yes, if the player owns the stock piece |
| The same as a new piece with an own number | yes | hats and masks: yes, on Miis too, see [ADD-A-HAT.md](ADD-A-HAT.md). Head accessories, glasses, monocles: **no** |
| Tennis racket with an own model (`type = racket`) | yes | yes, for each player; A on the chosen racket goes back to the game's own |
| Tennis ball with an own model (`type = ball`) | yes | yes, for each player; everybody sees the ball of the player who serves. `outline = no` leaves out the disc that the game draws around a flying ball (for balls smaller than the normal one) |
| Other rackets, balls, swords, clubs, goal effects | yes | **no**: ELSA has no code for sports gear; replaced files still show wherever the stock item is used |

**Open problem for `stock_id` (read in the code, untested):** when a hat, head accessory or glasses is confirmed, the game looks for it in the saved list and
stops with error 0x39 if it is missing (`0x845744`, guests are skipped). ELSA only asks whether the piece counts as owned. A mod that unlocks pieces can answer
yes for a piece that is not in the list, so do not combine the two on a user profile before this is checked.

An item that cannot be put on only makes the "not possible" sound. Items are hidden while the game is online.

## How it works

- `assets/customize.bin` holds only the differences to the game's page file. At the first start ELSA makes the new page from the player's own game and keeps it
  as `cache/customize.zs`. Both the old and the new file are checked; if one does not match, or another mod replaces the page, the button is left out. See `log.txt`.
- `tools/make_items.py` makes that file and the symbols (`assets/items.bin`).
- The button answers "Outfits & Accessories" to the game, so the game opens its own page with camera and character. ELSA hides the panes `N_Window` and `N_Btn`
  there and draws its page into the finished picture.
- `state.ini` only gets a look that is really worn (`SettleWear` in `core.cpp`): the same as the confirmed look in the editor, or stored while the editor is closed. Test: `tests/tryon.hpp`. Seen working on a console with Guest; the "cancel" of the editor was only tested on the PC.
- Trying on and wearing use the game's own functions, in the game's order. ELSA never writes the save itself.
- Test: `python -I tests/run.py MODS GAME_ROMFS OUT MOD_REPOSITORY items`, then look at `OUT/m40...m58`.
