"""python -I tests/run.py MODS_FOLDER GAME_ROMFS OUT MOD_REPOSITORY      compiles ELSA for the PC with Microsoft C++, runs the checks and saves pictures of the menu"""
import shutil, subprocess, sys
from pathlib import Path
import numpy as np
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools')); import png
mods, rom, out, repo = [Path(x).resolve() for x in sys.argv[1:5]]; sd = out / 'sd'
if sd.exists(): shutil.rmtree(sd)
(sd / 'elsa').mkdir(parents=True); (sd / 'atmosphere/exefs_patches').mkdir(parents=True); shutil.copytree(mods, sd / 'elsa/mods'); (sd / 'shader-stand-in').write_bytes(b'x')
vc = next(Path('C:/Program Files (x86)/Microsoft Visual Studio').glob('*/*/VC/Auxiliary/Build/vcvars64.bat'))
src = ' '.join(f'"{R / "source" / f}"' for f in ('core.cpp', 'text.cpp', 'draw.cpp', 'menu.cpp', 'store.cpp', 'pad.cpp')); bat = out / 'b.bat'
bat.write_text(f'@call "{vc}" >nul\n@cl /nologo /std:c++20 /EHsc /O2 /MP /utf-8 /DELSA_HOST /DMAIN_DISTANCE=0 /D_CRT_SECURE_NO_WARNINGS /Fe:t.exe "{R / "tests/test.cpp"}" {src}\n')
r = subprocess.run(['cmd', '/c', str(bat)], cwd=out, capture_output=True, text=True, errors='replace')
if r.returncode: print(r.stdout[-6000:], r.stderr); raise SystemExit(1)
r = subprocess.run([str(out / 't.exe'), str(sd), str(rom), str(R / 'assets/ui.bin'), str(out), str(repo)], capture_output=True, text=True); print(r.stdout, r.stderr, 'exit', r.returncode)
print((sd / 'elsa/log.txt').read_text(), (sd / 'elsa/state.ini').read_text()); print(*[p.relative_to(sd) for p in (sd / 'atmosphere').rglob('*')], sep='\n')
for p in out.glob('m*.rgba'): png.write(p.with_suffix('.png'), np.fromfile(p, np.uint8).reshape(720, 1280, 4)); p.unlink()
raise SystemExit(r.returncode)
