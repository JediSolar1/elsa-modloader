"""Writes store.ini, the list that the Store tab reads:  python -I tools/make_store.py FOLDER_OF_THE_MOD_REPOSITORY   (the mods are in its folder "mods")"""
import re, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from fnv import fnv
R = Path(sys.argv[1]); out = ['# Made by elsa-modloader/tools/make_store.py. Run it again after every change in "mods".']
for d in sorted(p for p in (R / 'mods').iterdir() if (p / 'mod.ini').is_file()):
    ini = dict(re.split(r'\s*=\s*', l, maxsplit=1) for l in (d / 'mod.ini').read_text(encoding='utf-8').splitlines() if '=' in l); assert re.fullmatch(r'[a-z0-9.-]{1,60}', d.name), d.name
    need = 3 if ini['type'] in ('speed', 'miis') or 'hand_moves' in ini else 1 if ini['type'] in ('files', 'outfit', 'patch', 'controls') else 2
    assert need <= int(ini['format']) <= 3, f'{d.name}: this mod needs format = {need}, an older ELSA would install it wrongly'
    out += ['', f'mod = {d.name}'] + [f'{k} = {ini[k]}' for k in ('id', 'name', 'author', 'version', 'category', 'about')]
    if (d / 'card.qoi').is_file(): b = (d / 'card.qoi').read_bytes(); out.append(f'card = {len(b)} {fnv(b):016x}')
    for f in sorted(p for p in d.rglob('*') if p.is_file()):
        rel = f.relative_to(d).as_posix(); assert re.fullmatch(r'[A-Za-z0-9._/-]+', rel), rel; b = f.read_bytes(); out.append(f'file = {len(b)} {fnv(b):016x} {rel}')
assert len('\n'.join(out)) < 0x1f000; (R / 'store.ini').write_text('\n'.join(out) + '\n', encoding='utf-8', newline='\n'); print('store.ini:', sum(l.startswith('mod =') for l in out), 'mods')
