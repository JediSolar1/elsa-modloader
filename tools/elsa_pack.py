"""Turns an ordinary outfit mod (a romfs folder), a code patch (.ips) or a folder of changed files into an ELSA mod.

    python -I tools/elsa_pack.py SETTINGS.json OUT_FOLDER
    python -I tools/elsa_pack.py icon MOD_FOLDER PICTURE.png        only adds icon.qoi, the picture for the Custom Items page, to a finished mod

SETTINGS.json: id ("author.mod-name", never change it later), name, author, version, about, category ("game", "map" or "customization"),
  and one of: "outfit" (romfs folder with one added outfit), "patch" (.ips file for Atmosphere), "files" (romfs folder with changed files),
  "racket" (path of a model without its ending: .npz and .png, see racket.py) with "donor" (outfit .bfres[.zs]) and, if wanted, "other_hand" (a second model for the free hand) and "moves" (arm movements for both hands, a moves.bin).
  "ball" (tennis ball: path of a model without its ending, .npz and .png, see ball.py) with "donor", and "outline": false for a ball without the game's disc around it,
  or "piece" ("hat" or "mask") with "mesh" (npz), "texture" (PNG), "donor" (outfit bfres) and "donor_thumb": see docs/ADD-A-HAT.md.
  "hood": true for an outfit with a raised hood.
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

def piece(kind, dst, s, ini):
    """A new hat or mask. The five settings files are written here; the shaders are borrowed from the player's own game."""
    import byml, zstandard, hat, bfres
    tag = short_name(s['id']); cap = kind == 'hat'; pre, folder = ('Cap', 'Cap') if cap else ('AccessoryMouth', 'Accessory'); item = pre + 'E' + tag; model = 'Ply_CapE' + tag if cap else 'Ply_MaskE' + tag
    pack = zstandard.ZstdCompressor(level=19, write_content_size=True).compress; out = dst / 'romfs'; num = s.get('number', 148); assert 148 <= num < 256
    donor = bfres.load(s['donor']); (out / 'Model').mkdir(parents=True); (out / f'Model/{model}.bfres.zs').write_bytes(pack(hat.make(donor, np.load(s['mesh']), png.read(s['texture']), model, s.get('roughness', 255))))
    comp, fmdb = f'PlayerEquipment{folder}Param', f'Work/Model/Player/{folder}/{model}/output/{model}.fmdb'; gen = 'PlayerEquipment_AutoGen_' + item
    table, info, param = f'GameParameter/GameParameterTable/{gen}.engine__actor__GameParameterTable', f'Component/ModelInfo/{gen}.engine__component__ModelInfo', f'Parameter/{comp}/{item}.elsa__parameter__{comp}'
    own = {'HairVisibleType': s.get('hair_of_sportsmates', 'Half')} if cap else {'Category': 'Mouth'}
    P = {f'Actor/{gen}.engine__actor__ActorParam': {'$parent': 'Work/Actor/PlayerEquipment.engine__actor__ActorParam.gyml', 'Components': {'GameParameterTableRef': f'Work/{table}.gyml', 'ModelInfoRef': f'Work/{info}.gyml'}},
         info: {'Fmdb': fmdb}, table: {'$parent': 'Work/GameParameter/GameParameterTable/PlayerEquipment.engine__actor__GameParameterTable.gyml', 'Category': 'GameParameterTablePlayerEquipment', 'Components': {comp: f'Work/{param}.gyml'}},
         param: {**own, 'ID': num, 'IsInDevelopment': True, 'ModelName': fmdb, 'SortID': 2000 + num}, f'Parameter/RewardItemParam/{item}.elsa__parameter__RewardItemParam': {comp: f'Work/{param}.gyml'}}
    def write(o): x = io.BytesIO(); byml.Writer(o, be=False, version=7).write(x); return x.getvalue()
    for rel, o in P.items():
        T = lambda v: {k: byml.Int(x) if type(x) is int else x for k, x in v.items()}
        q = out / (rel + '.bgyml'); q.parent.mkdir(parents=True, exist_ok=True); b = write(T(o)); q.write_bytes(b)
        if rel == param:
            c = write(T({**o, 'ID': 0x11223344})); diff = [i for i in range(len(b)) if b[i] != c[i]]; at = c.find(struct.pack('<I', 0x11223344)); assert len(b) == len(c) and diff[0] >= at and diff[-1] < at + 4 and struct.unpack_from('<I', b, at)[0] == num
            ini += [('kind', kind), ('item', item), ('outfit_id', num), ('id_file', rel + '.bgyml'), ('id_offset', at)]
    if cap: ini.append(('hair', 'hat'))
    elif s.get('flat_nose', True): ini.append(('nose', 'flat'))
    for suf, size in (('', 256), ('_L', 512)): (out / f'Model/Thumb_PlayerEquipment{folder}_{item}{suf}.bfres.zs').write_bytes(pack(thumbnail(bfres, bfres.load(str(s['donor_thumb']).replace('.bfres.zs', suf + '.bfres.zs')), png.read(s['icon']), size)))
    sh = '.product.Nin_NX_NVN.sarc.zs'; ini.append(('borrow', f'Model/{model}{sh} < Model/{s.get("shaders", "Ply_Clothes19")}{sh}'))
    import fit as room; q = np.load(s['mesh']); (dst / 'fit.bin').write_bytes(room.pack(room.limits(q['V'], q['T'])))

def thumbnail(bfres, donor, icon, size):
    k = icon.shape[0] // size; assert icon.shape[0] == icon.shape[1] and icon.shape[0] % size == 0, 'icon: 512 x 512'
    a = icon.astype(float).reshape(size, k, size, k, 4); alpha = a[..., 3:].mean((1, 3)); c = (a[..., :3] * a[..., 3:]).mean((1, 3)) / np.maximum(alpha, 1); c = 255 * (c / 255) ** 1.5
    e = bfres.Bntx(donor).list(); return bfres.Bntx(donor).replace({e[0]['name']: (bfres.BC3, np.round(np.dstack([c, 255 - alpha])).astype(np.uint8), (2, 3, 4, 5))})

def item_icon(folder, picture):                                                # icon.qoi, 127 x 128: the picture on the Custom Items page
    (Path(folder) / 'icon.qoi').write_bytes(qoi(fit(png.read(picture), 127, 128)))

def racket(dst, s, ini, here):
    import zstandard; import bfres, racket as rk
    donor = bfres.load(here / s['donor']); tag = short_name(s['id']); out = dst / 'romfs/Model'; out.mkdir(parents=True); pack = zstandard.ZstdCompressor(level=19, write_content_size=True).compress
    for key, src, end in (('racket_model', s['racket'], 'R'), ('other_hand_model', s.get('other_hand'), 'L')):
        if not src: continue
        d, _ = rk.make(donor, np.load(here / (src + '.npz')), png.read(here / (src + '.png')), 'Itm_E' + tag + end, s.get('roughness', 200)); (out / f'Itm_E{tag}{end}.bfres.zs').write_bytes(pack(d)); ini.append((key, 'Itm_E' + tag + end))
    ini += [('shader_model', s.get('shaders', 'Ply_Clothes19')), ('kind', 'tennis racket')]
    if s.get('moves'): (dst / 'moves.bin').write_bytes((here / s['moves']).read_bytes()); ini.append(('hand_moves', 'moves.bin'))

def ball(dst, s, ini, here):
    import zstandard; import bfres, ball as bl
    name = 'Itm_E' + short_name(s['id']) + 'B'; d = bl.make(bfres.load(here / s['donor']), np.load(here / (s['ball'] + '.npz')), png.read(here / (s['ball'] + '.png')), name, s.get('roughness', 255))
    out = dst / 'romfs/Model'; out.mkdir(parents=True); (out / f'{name}.bfres.zs').write_bytes(zstandard.ZstdCompressor(level=19, write_content_size=True).compress(d))
    ini += [('ball_model', name), ('shader_model', s.get('shaders', 'Ply_Clothes19')), ('kind', 'tennis ball')] + ([('outline', 'no')] if s.get('outline') is False else [])

def main(cfg, out):
    cfg = Path(cfg).resolve(); s = json.loads(cfg.read_text(encoding='utf-8')); here = cfg.parent
    for k in ('outfit', 'patch', 'files', 'card', 'icon', 'mesh', 'texture', 'donor', 'donor_thumb'):
        if s.get(k): s[k] = here / s[k]; assert s[k].exists(), s[k]
    assert s['category'] in ('game', 'map', 'customization') and all(c in 'abcdefghijklmnopqrstuvwxyz0123456789.-' for c in s['id']) and len(s['id']) < 60, 'id or category'
    dst = Path(out) / s['id']
    if dst.exists(): assert (dst / 'mod.ini').is_file(), f'{dst} is something else'; shutil.rmtree(dst)
    dst.mkdir(parents=True); kind = 'racket' if s.get('racket') else 'ball' if s.get('ball') else 'outfit' if s.get('outfit') else 'patch' if s.get('patch') else 'piece' if s.get('piece') else 'controls' if s.get('controls') else 'files'
    ini = [('format', 3 if s.get('moves') else 2 if kind in ('piece', 'racket', 'ball') else 1), ('id', s['id']), ('name', s['name']), ('author', s['author']), ('version', s['version']), ('category', s['category']), ('type', kind), ('about', s['about'].replace('\n', '|'))]
    if kind == 'outfit':
        outfit(s['outfit'], dst, s, ini)
        if s.get('hood'): ini.append(('hair', 'hat'))                          # a raised hood: a Mii gets its hair for hats
        if s.get('mesh'):                                                      # what hangs on the head is the hood, and the hair stays inside it
            import fit as room; q = np.load(s['mesh']); on = (q['W'] * (q['I'] == list(q['bones']).index('Head'))).sum(1) > .5; (dst / 'fit.bin').write_bytes(room.pack(room.limits(q['V'], q['T'][on[q['T']].all(1)])))
    elif kind == 'piece': piece(s['piece'], dst, s, ini)
    elif kind == 'racket': racket(dst, s, ini, here)
    elif kind == 'ball': ball(dst, s, ini, here)
    elif kind == 'patch':
        b = s['patch'].read_bytes(); assert b[:5] in (b'IPS32', b'PATCH'), 'not an IPS patch'; (dst / 'patch').mkdir(); (dst / f'patch/{BUILD}.ips').write_bytes(b)
    elif kind == 'files': shutil.copytree(s['files'], dst / 'romfs')
    if s.get('icon'): item_icon(dst, s['icon'])
    if s.get('card'): (dst / 'card.qoi').write_bytes(qoi(fit(png.read(s['card']), 268, 306)))
    (dst / 'mod.ini').write_text(''.join(f'{k} = {v}\n' for k, v in ini), encoding='utf-8', newline='\n'); print('packed', dst); return dst

if __name__ == '__main__':
    if len(sys.argv) == 4 and sys.argv[1] == 'icon': item_icon(sys.argv[2], sys.argv[3]); raise SystemExit
    if len(sys.argv) != 3: raise SystemExit(__doc__)
    main(sys.argv[1], sys.argv[2])
