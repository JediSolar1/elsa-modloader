"""Makes one court for the Map Selector: python -I tools/make_court.py MOD_FOLDER FILE_NAME "Name" SCENE hard|clay|grass PICTURE.png

  MOD_FOLDER  the folder of your ELSA mod (the one with mod.ini)      FILE_NAME  for example 10-my-court; the list is sorted by it
  SCENE       name of the scene file without folder and ending, for example RegularTennisSlot04
  PICTURE     PNG, best 1920 x 1080 or 1280 x 720; it is cut to 16:9

Writes courts/FILE_NAME.ini, courts/FILE_NAME.qoi (1280 x 720) and courts/FILE_NAME-small.qoi (320 x 180).
"""
import sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
import png
from elsa_pack import qoi, fit
ROOM = 0x600000 - 1280 * 720 * 4                                            # what ELSA can read

def big(px):                                                                # fewer colour steps until the file fits
    for step in (1, 2, 4, 8, 16):
        q = px.copy(); q[..., :3] = np.minimum(255, (px[..., :3].astype(int) + step // 2) // step * step); b = qoi(q)
        if len(b) <= ROOM: return b, step
    raise SystemExit('this picture does not get small enough')

def main(mod, stem, name, scene, surface, picture):
    mod = Path(mod); assert (mod / 'mod.ini').is_file(), f'{mod} has no mod.ini'; assert surface in ('hard', 'clay', 'grass'), 'hard, clay or grass'
    assert len(name.encode()) < 40 and len(scene) < 48 and len(stem) < 50 and all(c.isalnum() or c in '-_' for c in stem), 'name or file name'
    px = png.read(picture).copy(); px[..., 3] = 255; out = mod / 'courts'; out.mkdir(exist_ok=True); b, step = big(fit(px, 1280, 720))
    (out / f'{stem}.qoi').write_bytes(b); (out / f'{stem}-small.qoi').write_bytes(qoi(fit(px, 320, 180)))
    (out / f'{stem}.ini').write_text(f'name = {name}\nscene = {scene}\nsurface = {surface}\npicture = {stem}.qoi\nsmall = {stem}-small.qoi\n', encoding='utf-8', newline='\n')
    print(f'{name}: picture {len(b) // 1024} KB, colour step {step}')

if __name__ == '__main__':
    if len(sys.argv) != 7: raise SystemExit(__doc__)
    main(*sys.argv[1:])
