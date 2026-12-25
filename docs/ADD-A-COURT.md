# Add your court to the Map Selector

The Map Selector (mod `jedisolar1.map-selector`) shows every court it finds in the mods that are switched on. You never change the selector itself: your own mod brings its court along.

**Status:** the list, the pictures and the choice of the scene are tested on a PC with stand-in courts. An added court has not been played on a console yet.

## 1. Make the court

You need a new tennis scene, with a name the game does not have yet, for example `RegularTennisMyCourt`. How to make one from the stock courts, additively, is in `existing-docs/adding-a-court-slot.md` of the decompilation project. Put its files into the `romfs` folder of your mod.

Do not give it a name that another court mod uses. If two mods bring the same file, only the first one counts.

## 2. Make the mod

```
yourname.my-court/
  mod.ini                 format = 2, category = map, type = files
  romfs/Scene/RegularTennisMyCourt.engine__scene__SceneParam.bgyml   and all other files of the court
  courts/10-my-court.ini
  courts/10-my-court.qoi         1280 x 720, the big background
  courts/10-my-court-small.qoi   320 x 180, for the card and the row
```

This makes the three files in `courts` from one picture (best 1920 x 1080):

```
python -I tools/make_court.py yourname.my-court 10-my-court "My Court" RegularTennisMyCourt hard picture.png
```

It needs Python 3.11 or newer with `numpy`. Use your own picture of your court.

## The settings file

```ini
name = My Court
scene = RegularTennisMyCourt
surface = hard
picture = 10-my-court.qoi
small = 10-my-court-small.qoi
```

- `name`: up to 39 letters; about 14 fit on a card of a long list, and the row may show less. The rest becomes "...".
- `scene`: the file name in `romfs/Scene` without its ending.
- `surface`: `hard`, `clay` or `grass`. The game uses it for the bounce of the ball.
- One mod can bring several courts, one `.ini` for each. They are listed by file name.

## Good to know

- The order is: Hard, Clay, Grass, then the added courts, then Random. Up to 48 courts; more than six scroll.
- As soon as one court is added, Random picks from the whole list.
- A court without its scene file is left out, and `sd:/elsa/log.txt` says why.
- Keep the file name of the `.ini` the same in later versions. The player's choice is stored under it.
- The row only exists in Play Locally.
