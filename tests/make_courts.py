"""python -I tests/make_courts.py MAP_SELECTOR_MOD OUT      a mods folder with the Map Selector and a second mod that adds five courts (and a broken one)"""
import shutil, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools')); import png, make_court
src, out = Path(sys.argv[1]), Path(sys.argv[2])
if out.exists(): assert (out / 'test.more-courts').is_dir(); shutil.rmtree(out)
shutil.copytree(src, out / src.name); m = out / 'test.more-courts'; m.mkdir(); (m / 'mod.ini').write_text('format = 1\nid = test.more-courts\nname = More Courts\nauthor = Test\nversion = 1.0.0\ncategory = map\ntype = files\nabout = Test.\n')
y, x = np.mgrid[0:720, 0:1280]; s = m / 'romfs/Scene'; s.mkdir(parents=True)
for i, (k, name) in enumerate((('A', 'Court A'), ('B', 'A very long court name for the test'), ('C', 'Café Court'), ('D', 'Court D'), ('E', 'Court E'))):
    px = np.dstack([(x // 8 + i * 60) % 256, (y // 4 + i * 30) % 256, np.full_like(x, 60 + 40 * i), np.full_like(x, 255)]).astype(np.uint8); png.write(out / 'p.png', px)
    make_court.main(m, f'{i}-{k}', name, f'TestCourt{k}', 'grass', out / 'p.png'); (s / f'TestCourt{k}.engine__scene__SceneParam.bgyml').write_bytes(b'x')
(m / 'courts/9-broken.ini').write_text('name = Broken\nscene = NotThere\n'); (out / 'p.png').unlink()
