"""python -I tests/run.py MODS_FOLDER GAME_ROMFS OUT MOD_REPOSITORY      compiles ELSA for the PC with Microsoft C++, runs the checks and saves pictures of the menu

With "courts" at the end only the Map Selector is checked (MODS_FOLDER from tests/make_courts.py), with "items" only Custom Items, with "rackets" only the tennis rackets.
A picture of the game's page as OUT/bg.raw (1280 x 720, RGBA) is used as background of the Custom Items pictures."""
import shutil, subprocess, sys
from pathlib import Path
import numpy as np
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools')); import png
mods, rom, out, repo = [Path(x).resolve() for x in sys.argv[1:5]]; sd = out / 'sd'
if sd.exists(): shutil.rmtree(sd)
(sd / 'elsa').mkdir(parents=True); (sd / 'atmosphere/exefs_patches').mkdir(parents=True); shutil.copytree(mods, sd / 'elsa/mods'); (sd / 'shader-stand-in').write_bytes(b'x')
vc = next(Path('C:/Program Files (x86)/Microsoft Visual Studio').glob('*/*/VC/Auxiliary/Build/vcvars64.bat'))
src = ' '.join(f'"{R / "source" / f}"' for f in ('core.cpp', 'text.cpp', 'draw.cpp', 'menu.cpp', 'store.cpp', 'pad.cpp', 'courts.cpp', 'items.cpp', 'rackets.cpp', 'hands.cpp', 'hats.cpp', 'balls.cpp', 'gear.cpp', 'chip.cpp', 'speed.cpp', 'cpus.cpp')); bat = out / 'b.bat'
bat.write_text(f'@call "{vc}" >nul\n@cl /nologo /std:c++20 /EHsc /O2 /MP /utf-8 /DELSA_HOST /DMAIN_DISTANCE=0 /D_CRT_SECURE_NO_WARNINGS /Fe:t.exe "{R / "tests/test.cpp"}" {src}\n')
r = subprocess.run(['cmd', '/c', str(bat)], cwd=out, capture_output=True, text=True, errors='replace')
if r.returncode: print(r.stdout[-6000:], r.stderr); raise SystemExit(1)
unpack = 'import sys, zstandard; open(sys.argv[2], "wb").write(zstandard.ZstdDecompressor().decompress(open(sys.argv[1], "rb").read(), max_output_size=1 << 24))'      # needs the package zstandard
def unzip(a, b):
    for py in ([sys.executable], ['py', '-3.11']):
        if subprocess.run([*py, '-I', '-c', unpack, str(a), str(b)], capture_output=True).returncode == 0: return
    raise SystemExit(f'could not unpack {a}: python -m pip install zstandard')
unzip(rom / 'Layout/Cmn_CharacterMenu.Nin_NX_NVN.blarc.zs', out / 'page.raw')
r = subprocess.run([str(out / 't.exe'), str(sd), str(rom), str(R / 'assets/ui.bin'), str(out), str(repo), *sys.argv[5:]], capture_output=True, text=True); print(r.stdout, r.stderr, 'exit', r.returncode)
print((sd / 'elsa/log.txt').read_text(), (sd / 'elsa/state.ini').read_text()); print(*[p.relative_to(sd) for p in (sd / 'atmosphere').rglob('*')], sep='\n')
for p in out.glob('t*.raw'): w = 300 if '1920' in p.name else 200; png.write(p.with_suffix('.png'), np.fromfile(p, np.uint8).reshape(-1, w, 4)); p.unlink()
for p in out.glob('m*.rgba'): png.write(p.with_suffix('.png'), np.fromfile(p, np.uint8).reshape(720, 1280, 4)); p.unlink()
unzip(sd / 'elsa/cache/customize.zs', out / 'page-new.raw'); assert (out / 'page-new.raw').read_bytes()[:4] == b'SARC'; print('the new Customize screen unpacks,', (out / 'page-new.raw').stat().st_size, 'bytes')
raise SystemExit(r.returncode)
