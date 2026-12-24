"""After tools/build.py: writes the files that the Store tab downloads (update/) and the zip for a first install (download/).

    python -I tools/make_release.py "What is new, in one or two sentences."          the version is ELSA_VERSION in source/elsa.hpp
"""
import re, sys, zipfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from fnv import fnv
R = Path(__file__).resolve().parents[1]; sd = R / 'build/sd'; up = R / 'update'; up.mkdir(exist_ok=True); about = sys.argv[1]; assert len(about) < 300 and '\n' not in about
version = re.search(r'#define ELSA_VERSION "(\d+\.\d+\.\d+)"', (R / 'source/elsa.hpp').read_text()).group(1); assert version.encode() in (R / 'build/elsa.elf').read_bytes(), 'run tools/build.py first'
files = {'npdm.bin': next(sd.rglob('main.npdm')), 'plugin.bin': next(sd.rglob('subsdk1')), 'patch.ips': next(sd.rglob('*.ips'))}; out = ['# Made by tools/make_release.py. ELSA reads this in the Store tab.', 'format = 1', f'version = {version}', f'about = {about}']
if (up / 'card.qoi').is_file(): b = (up / 'card.qoi').read_bytes(); out.append(f'card = {len(b)} {fnv(b):016x}')
for n, f in files.items(): b = f.read_bytes(); (up / n).write_bytes(b); out.append(f'{n} = {len(b)} {fnv(b):016x}')
(up / 'update.ini').write_text('\n'.join(out) + '\n', encoding='utf-8', newline='\n'); (R / 'download').mkdir(exist_ok=True); z = R / f'download/ELSA-Modloader-{version}.zip'
with zipfile.ZipFile(z, 'w', zipfile.ZIP_DEFLATED) as o:
    for f in files.values(): o.write(f, f.relative_to(sd).as_posix())
print('\n'.join(out)); print(z)
