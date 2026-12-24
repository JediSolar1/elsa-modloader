"""Turns an ordinary outfit mod (a romfs folder), a code patch (.ips) or a folder of changed files into an ELSA mod.

    python -I tools/elsa_pack.py SETTINGS.json OUT_FOLDER

SETTINGS.json: id ("author.mod-name", never change it later), name, author, version, about, category ("game", "map" or "customization"),
  and one of: "outfit" (romfs folder with one added outfit), "patch" (.ips file for Atmosphere), "files" (romfs folder with changed files).
  "card": PNG for the menu (cut to 268 x 306), "icon": square PNG with transparent background for the game's own outfit page.
An outfit gets file names that belong to its id only, so it can never clash with another outfit, and ELSA fills in its number.
"""
import hashlib, io, json, shutil, struct, sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent; sys.path.insert(0, str(HERE))
import png
BUILD = '2F6883E890A578CE341BF36530F0883B705C4834'

def short_name(mod_id):                                                       # 8 letters and digits that belong to this id
    v = int.from_bytes(hashlib.sha256(mod_id.encode()).digest()[:8], 'big'); t = ''
    for _ in range(8): v, r = divmod(v, 36); t += '0123456789abcdefghijklmnopqrstuvwxyz'[r]
    return t

def qoi(px):
    h, w = px.shape[:2]; out = bytearray(b'qoif' + struct.pack('>IIBB', w, h, 4, 0)); seen = [None] * 64; seen = [(0, 0, 0, 0)] * 64; last = (0, 0, 0, 255); run = 0
    P = [tuple(p) for p in px.reshape(-1, 4).tolist()]
    for k, p in enumerate(P):
        if p == last:
            run += 1
            if run == 62 or k == len(P) - 1: out.append(0xc0 | run - 1); run = 0
            continue
        if run: out.append(0xc0 | run - 1); run = 0
        r, g, b, a = p; i = (r * 3 + g * 5 + b * 7 + a * 11) % 64
        if seen[i] == p: out.append(i)
        else:
            seen[i] = p
            if a != last[3]: out += bytes((0xff, r, g, b, a))
            else:
                s = lambda v: (v + 128 & 255) - 128
                dr, dg, db = s(r - last[0]), s(g - last[1]), s(b - last[2])
                if -2 <= dr < 2 and -2 <= dg < 2 and -2 <= db < 2: out.append(0x40 | dr + 2 << 4 | dg + 2 << 2 | db + 2)
                elif -32 <= dg < 32 and -8 <= dr - dg < 8 and -8 <= db - dg < 8: out += bytes((0x80 | dg + 32, dr - dg + 8 << 4 | db - dg + 8))
                else: out += bytes((0xfe, r, g, b))
        last = p
    return bytes(out) + bytes(7) + b'\1'

def fit(px, w, h):
    H, W = px.shape[:2]; k = min(W / w, H / h); cw, ch = w * k, h * k; x0, y0 = (W - cw) / 2, (H - ch) / 2; n = 4
    xs = np.clip(((np.arange(w * n) + .5) / n * k + x0).astype(int), 0, W - 1); ys = np.clip(((np.arange(h * n) + .5) / n * k + y0).astype(int), 0, H - 1)
    return np.round(px[ys][:, xs].astype(float).reshape(h, n, w, n, 4).mean((1, 3))).astype(np.uint8)

def rename_model(data, new):
    import bfres
    m = bfres.Model(data); b = bytearray(data); at = bfres.u(b, m.fmdl + 8, 'Q')[0]; old = m.name
    if len(new) > len(old): new = new[:len(old)]
    b[at:at + 2 + len(old)] = struct.pack('<H', len(new)) + new.encode().ljust(len(old), b'\0')
    d = bfres.u(b, 0x30, 'Q')[0]; assert bfres.u(b, d + 4, 'I')[0] == 1, 'one model expected'; bfres.p(b, d + 24, 'I', bfres.lowest_bit(new)); assert bfres.lookup(b, d, new) == 0
    assert bfres.Model(bytes(b)).name == new; return bytes(b), old, new

def outfit(src, dst, s, ini):
    import byml, zstandard
    sys.path.insert(0, str(HERE)); import bfres
    f = list((src / 'Parameter/PlayerEquipmentClothesParam').glob('*.bgyml')); assert len(f) == 1, f'one outfit per folder, found {len(f)}'
    old = f[0].name.split('.')[0]; tag = short_name(s['id']); item = 'ClothesE' + tag
    P = byml.Byml(f[0].read_bytes()).parse(); model = P['ModelName'].split('/')[-1].split('.')[0]; pack = zstandard.ZstdCompressor(level=19, write_content_size=True).compress
    data, _, new = rename_model(bfres.load(src / f'Model/{model}.bfres.zs'), 'Ply_ClothesE' + tag); assert new != model and len(new) >= 16, new
    out = dst / 'romfs'; (out / 'Model').mkdir(parents=True); (out / f'Model/{new}.bfres.zs').write_bytes(pack(data))
    def sub(o):
        if isinstance(o, str): return o.replace(model, new).replace(old + '.', item + '.')
        if isinstance(o, dict): return {k: sub(v) for k, v in o.items()}
        return [sub(v) for v in o] if isinstance(o, list) else o
    def write(o, v): x = io.BytesIO(); byml.Writer(o, be=False, version=v).write(x); return x.getvalue()
    def names(o): return [o] if isinstance(o, str) else [y for x in (o.values() if isinstance(o, dict) else o if isinstance(o, list) else []) for y in names(x)]
    for p in sorted(src.rglob('*.bgyml')):
        rel = p.relative_to(src).as_posix()
        if old + '.' not in rel: raise SystemExit(f'{rel} does not belong to {old}')
        raw = p.read_bytes(); o = sub(byml.Byml(raw).parse()); assert not any(old + '.' in t or model in t for t in names(o)), rel
        rel = rel.replace(old + '.', item + '.'); q = out / rel; q.parent.mkdir(parents=True, exist_ok=True); b = write(o, raw[2])
        if rel.startswith('Parameter/PlayerEquipmentClothesParam/'):
            want = int(o['ID']); T = type(o['ID']); o['ID'] = T(0x11223344); c = write(o, raw[2]); diff = [i for i in range(len(b)) if b[i] != c[i]]; at = c.find(struct.pack('<I', 0x11223344)); assert len(b) == len(c) and diff[0] >= at and diff[-1] < at + 4, diff
            ini += [('item', item), ('outfit_id', s.get('outfit_id', want)), ('id_file', rel), ('id_offset', at)]
        q.write_bytes(b)
    for suf, size in (('', 256), ('_L', 512)):
        t = bfres.load(src / f'Model/Thumb_PlayerEquipmentClothes_{old}{suf}.bfres.zs')
        if s.get('icon'): t = thumbnail(bfres, t, png.read(s['icon']), size)
        (out / f'Model/Thumb_PlayerEquipmentClothes_{item}{suf}.bfres.zs').write_bytes(pack(t))
    sh = '.product.Nin_NX_NVN.sarc.zs'; stock = s.get('shaders', 'Ply_Clothes19')      # the game's own shader file is used, it is not part of the mod
    ini.append(('borrow', f'Model/{new}{sh} < Model/{stock}{sh}'))

def thumbnail(bfres, donor, icon, size):
    k = icon.shape[0] // size; assert icon.shape[0] == icon.shape[1] and icon.shape[0] % size == 0, 'icon: 512 x 512'
    a = icon.astype(float).reshape(size, k, size, k, 4); alpha = a[..., 3:].mean((1, 3)); c = (a[..., :3] * a[..., 3:]).mean((1, 3)) / np.maximum(alpha, 1); c = 255 * (c / 255) ** 1.5
    e = bfres.Bntx(donor).list(); return bfres.Bntx(donor).replace({e[0]['name']: (bfres.BC3, np.round(np.dstack([c, 255 - alpha])).astype(np.uint8), (2, 3, 4, 5))})

def main(cfg, out):
    cfg = Path(cfg).resolve(); s = json.loads(cfg.read_text(encoding='utf-8')); here = cfg.parent
    for k in ('outfit', 'patch', 'files', 'card', 'icon'):
        if s.get(k): s[k] = here / s[k]; assert s[k].exists(), s[k]
    assert s['category'] in ('game', 'map', 'customization') and all(c in 'abcdefghijklmnopqrstuvwxyz0123456789.-' for c in s['id']) and len(s['id']) < 60, 'id or category'
    dst = Path(out) / s['id']
    if dst.exists(): assert (dst / 'mod.ini').is_file(), f'{dst} is something else'; shutil.rmtree(dst)
    dst.mkdir(parents=True); kind = 'outfit' if s.get('outfit') else 'patch' if s.get('patch') else 'files'
    ini = [('format', 1), ('id', s['id']), ('name', s['name']), ('author', s['author']), ('version', s['version']), ('category', s['category']), ('type', kind), ('about', s['about'].replace('\n', '|'))]
    if kind == 'outfit': outfit(s['outfit'], dst, s, ini)
    elif kind == 'patch':
        b = s['patch'].read_bytes(); assert b[:5] in (b'IPS32', b'PATCH'), 'not an IPS patch'; (dst / 'patch').mkdir(); (dst / f'patch/{BUILD}.ips').write_bytes(b)
    else: shutil.copytree(s['files'], dst / 'romfs')
    if s.get('card'): (dst / 'card.qoi').write_bytes(qoi(fit(png.read(s['card']), 268, 306)))
    (dst / 'mod.ini').write_text(''.join(f'{k} = {v}\n' for k, v in ini), encoding='utf-8', newline='\n'); print('packed', dst); return dst

if __name__ == '__main__':
    if len(sys.argv) != 3: raise SystemExit(__doc__)
    main(sys.argv[1], sys.argv[2])
