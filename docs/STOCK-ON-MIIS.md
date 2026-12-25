# The game's own hats, glasses and masks on Miis

A mod with `format = 2`, `type = headwear` and a file `headwear.bin` switches this on. ELSA does nothing here without such a mod, and nothing online.

## What ELSA does (`source/gear.cpp`, `source/hats.cpp`, `source/core.cpp`)

1. **Check of a look** (0xc3a4d8): fitted pieces of a Mii are hidden from it, so the game does not refuse them.
2. **Place**: the game hangs a hat on the hair and glasses on the head model. A Mii has neither bone, so the piece hangs on the player, and after 0xbdb7a0 ELSA sets its matrix to
   `bone Head x matrix of the piece for this face shape`. Glasses also move with the height of the eyes, a moustache with the mouth, bows and crowns with the thickness of the hair.
3. **Hair, nose, glasses**: hats use the Mii's hair for hats, moved inside the hat. Masks over the nose use the flat nose. The Mii's own glasses disappear under others.
4. **Save**: a Mii with a hat in the save stops the game once ELSA is gone (0x846ee8, error 0x28). The save therefore gets no such piece. `state.ini` keeps them: `gear user N = hat head glasses mouth monocle`.
5. **Pages**: the tabs Hats, Glasses and Masks are open for Miis (0x1c62464, 0x153f4c4).
6. **Online**: the check and the look sent to others (0x8baff8) lose every hat, mask and pair of glasses of a Mii.

## headwear.bin

`HWR1`, u32 pieces, u32 hair rooms, u32 0; eye table `f32[12 faces][19 heights][up, front]`; mouth table, the same; hair table `f32[132 hairstyles][flipped][left, right, top][up, front, side]`;
then 584 bytes per piece: category, number, flags (1 hair for hats, 2 flat nose, 4 hides own glasses), hair room (0 none), slot (0 left, 1 right, 2 top, 255 none), moves with (1 eyes, 2 mouth), two zeros,
`f32[12 faces][3][4]` (piece to bone Head; bone axes are up, front, side); then 4096 bytes per hair room, as in `fit.bin` without its first 4 bytes.
