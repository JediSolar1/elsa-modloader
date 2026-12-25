"""Makes the mod Map Selector: python -I tools/make_map_selector.py PICTURES OUT      PICTURES: court-hard.png, court-clay.png, court-grass.png (16:9)"""
import shutil, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
import png, make_court
from elsa_pack import qoi, fit
src, out = Path(sys.argv[1]), Path(sys.argv[2]) / 'jedisolar1.map-selector'
if out.exists(): assert (out / 'mod.ini').is_file(); shutil.rmtree(out)
out.mkdir(parents=True); P = [fit(png.read(src / f'court-{k}.png'), 1920, 1080) for k in ('hard', 'clay', 'grass')]
(out / 'mod.ini').write_text('''format = 2
id = jedisolar1.map-selector
name = Map Selector
author = JediSolar1
version = 1.0.0
category = map
type = courts
about = Choose the tennis court in Match Settings: Hard, Clay, Grass or Random. Other mods can add courts to the list. Offline only.
''', encoding='utf-8', newline='\n')
def stripes(w, h, lean, shift):                                             # the three courts side by side with slanted white lines
    pic = np.zeros((h, w, 4), np.uint8); pic[..., 3] = 255; y, x = np.mgrid[0:h, 0:w]; u = (x + (y / h - .5) * lean) / w * 3; k = np.clip(u.astype(int), 0, 2)
    for i in range(3):
        f = fit(P[i], w, h) if (w, h) != (1920, 1080) else P[i]; roll = np.roll(f, int((i - 1) * w / 3 * shift), 1); pic[k == i] = roll[k == i]
    for i in (1, 2): pic[np.abs(u - i) < .009] = 255
    return pic
tmp = out / 'r.png'; png.write(tmp, stripes(1920, 1080, 260, 1))
for n, (stem, name, scene, surf) in enumerate((('01-hard', 'Hard', 'RegularTennis', 'hard'), ('02-clay', 'Clay', 'RegularTennis01', 'clay'), ('03-grass', 'Grass', 'RegularTennis02', 'grass'), ('99-random', 'Random', 'random', 'hard'))):
    make_court.main(out, stem, name, scene, surf, src / f'court-{("hard", "clay", "grass")[n]}.png' if n < 3 else tmp)
tmp.unlink(); (out / 'card.qoi').write_bytes(qoi(stripes(268, 306, 60, .55))); print('made', out)
