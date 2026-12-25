"""Makes the two files behind "Custom Items" on the Customize screen. Only needed when an icon or the layout changes.

    python -I tools/make_items.py icons [path to chrome]        assets/items.bin     the icons of the tabs, 8 bit alpha, drawn by headless Chrome
    python -I tools/make_items.py layout GAME_ROMFS [TEST.zs]   assets/customize.bin what has to change in the game's own page for a fourth button

customize.bin holds no game data: it is a list of "copy this part of the original" and of the new bytes in between. ELSA makes the changed page
from the player's own game while the game starts. Needs numpy and zstandard.
"""
import base64, re, struct, subprocess, sys, tempfile
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent; sys.path.insert(0, str(HERE)); import png
A = HERE.parent / 'assets'; SMALL, BIG, PUZZLE = 28, 92, 128
P = lambda d: f'<path d="{d}"/>'
ICONS = [  # order = the tabs, 24 x 24
    P('M8.5 4.5c1 1.5 6 1.5 7 0M8.5 4.5C6 5.5 5 8 4.5 11L3 18.5h3.2M15.5 4.5c2.500 1 3.500 3.500 4 6.500L21 18.500h-3.200M6.500 11.500v8.500h11v-8.500'),
    P('M5 14.500V12a7 7 0 0 1 14 0v2.500M12 5v5M9 5.800c-1 2-1 5-1 7M15 5.800c1 2 1 5 1 7M4.500 14.500h15v2h-15zM6 19.500h12'),
    '<ellipse cx="14.500" cy="8.500" rx="5" ry="6.200" transform="rotate(38 14.500 8.500)"/>' + P('M10.800 13.200L4 21M11 6.500l7 5.500M13.500 3.800l5 4M10.500 10.500l7-7M13 13l6-7'),
    '<circle cx="12" cy="12" r="8.500"/>' + P('M6 6c3.800 2.800 3.800 9.200 0 12M18 6c-3.800 2.800-3.800 9.200 0 12'),
    P('M6 8.500c3 .3 4-1.500 6-1.500s3 1.800 6 1.500c.5 5-2 9-6 9s-6.500-4-6-9zM6 9.500c-3-1.500-4 1-3 2.500s2.500 2 3.500 2M18 9.500c3-1.500 4 1 3 2.500s-2.500 2-3.500 2'),
    '<circle cx="7" cy="14.500" r="3.500"/><circle cx="17" cy="14.500" r="3.500"/>' + P('M10.500 14c1-1 2-1 3 0M3.500 14L6 6.500l2 .8M20.500 14L18 6.500l-2 .8'),
    P('M7 17a3.500 3.500 0 0 1-2-5M7 17l9.500-2.500M5 12L8.500 3.500M6 14.500L18 6M8.500 3.500L16.500 14.500') + '<circle cx="6" cy="18" r="2.500"/>',
    '<circle cx="12" cy="12" r="8.500"/>' + P('M12 12c0-4 1.500-7 4-7.500M12 12c3.500 2 6.500 2 8.300 0M12 12c-3.500 2-5 5-4.300 7.300M8.500 4.300c-1.500 4 0 6.500 3.500 7.700M20 15c-3.500 1.500-7 .5-8-3M3.600 11.500c2 3 5 3.500 8.400.5'),
    '<circle cx="12" cy="12" r="8.500"/><circle cx="13" cy="7.500" r=".8"/><circle cx="16" cy="9" r=".8"/><circle cx="13.500" cy="11" r=".8"/>',
    P('M20 4L9.500 14.500M7 12l5 5M9 15l-5 5'),
    P('M17 3L9.500 17.500M9.500 17.500c-1.500 2.500-5.500 2.500-6 .5-.4-1.800 2.500-2.500 6-.5zM15.500 6l1.800.9') + '<circle cx="16" cy="19" r="1.800"/>',
    P('M12 3.500l1.900 5.600 5.600 1.900-5.600 1.900L12 18.500l-1.900-5.600L4.500 11l5.600-1.900zM19 16v4M17 18h4M5 3.500v3M3.500 5h3')]
PUZ = P('M15.39 4.39a1 1 0 0 0 1.68-.474 2.5 2.5 0 1 1 3.014 3.015 1 1 0 0 0-.474 1.68l1.683 1.682a2.414 2.414 0 0 1 0 3.414L19.61 15.39a1 1 0 0 1-1.68-.474 2.5 2.5 0 1 0-3.014 3.015 1 1 0 0 1 .474 1.68l-1.683 1.682a2.414 2.414 0 0 1-3.414 0L8.61 19.61a1 1 0 0 0-1.68.474 2.5 2.5 0 1 1-3.014-3.015 1 1 0 0 0 .474-1.68l-1.683-1.682a2.414 2.414 0 0 1 0-3.414L4.39 8.61a1 1 0 0 1 1.68.474 2.5 2.5 0 1 0 3.014-3.015 1 1 0 0 1-.474-1.68l1.683-1.682a2.414 2.414 0 0 1 3.414 0z')

def icons(chrome):
    W, H = len(ICONS) * BIG, BIG + SMALL + PUZZLE; s = ''
    def put(x, y, z, body, w, pad=0): return f'<svg x="{x + pad}" y="{y + pad}" width="{z - 2 * pad}" height="{z - 2 * pad}" viewBox="0 0 24 24"><g fill="none" stroke="#fff" stroke-width="{w}" stroke-linecap="round" stroke-linejoin="round">{body}</g></svg>'
    for i, b in enumerate(ICONS): s += put(i * BIG, 0, BIG, b, 1.4) + put(i * SMALL, BIG, SMALL, b, 1.9)
    s += put(0, BIG + SMALL, PUZZLE, PUZ, 1.75, 13)
    with tempfile.TemporaryDirectory() as t:
        f = Path(t) / 'a.html'; f.write_text(f'<!doctype html><body style="margin:0;background:#000"><svg width="{W}" height="{H}" style="display:block">{s}</svg>', encoding='utf-8')
        subprocess.run([chrome, '--headless=new', '--disable-gpu', '--hide-scrollbars', f'--user-data-dir={t}/p', f'--window-size={W},{H + 200}', f'--screenshot={t}/a.png', f.as_uri()], capture_output=True, timeout=90)
        px = png.read(Path(t) / 'a.png')[:H, :W, 0]
    out = b'ELI1' + b''.join(px[:BIG, i * BIG:(i + 1) * BIG].tobytes() for i in range(len(ICONS))) + b''.join(px[BIG:BIG + SMALL, i * SMALL:(i + 1) * SMALL].tobytes() for i in range(len(ICONS))) + px[BIG + SMALL:, :PUZZLE].tobytes()
    (A / 'items.bin').write_bytes(out); print('items.bin', len(out))

# ---------------------------------------------------------------- the page Layout/Cmn_CharacterMenu
u32 = lambda b, o: struct.unpack_from('<I', b, o)[0]; u64 = lambda b, o: struct.unpack_from('<Q', b, o)[0]
def align(n, a): return (n + a - 1) & -a

def new_layout(f):
    parts = []; o = 0x14
    while o < len(f): s = u32(f, o + 4); parts.append([f[o:o + 4], f[o:o + s]]); o += s
    out = []; name = lambda b: b[0xc:0x24].split(b'\0')[0].decode(); mats = 0; tex = 0
    def button(b, y, add=None):
        n = u32(b, 0x54); e = [bytearray(b[0x60 + 40 * i:0x88 + 40 * i]) for i in range(n)]; rest = bytearray(b[0x60 + 40 * n:]); shift = 40 * 6; base = 0x60 + 40 * n      # six more panes get a new size
        for q in e:
            for k in (28, 32, 36):
                if u32(q, k): struct.pack_into('<I', q, k, u32(q, k) + shift)
        def info(pos=(0, 0), size=(0, 0)):
            at = base + shift + len(rest); rest.extend(bytes(8) + struct.pack('<10f', *pos, 0, 0, 0, 0, 0, 0, *size) + bytes(4)); return at
        if add:                                                         # own material numbers: the game fills the materials of every button by itself
            b = bytearray(b); b[0xc:0x24] = b'L_BtnCustom'.ljust(24, b'\0'); d = len(b'')
            for i, q in enumerate(e):
                p = u32(q, 28) - shift - base; kind = bytes(rest[p:p + 4]); m = p + (0x58 if kind == b'txt1' else 0x64); assert struct.unpack_from('<H', rest, m)[0] == add[1] + i, (kind, i)
                struct.pack_into('<H', rest, m, add[0] + i)
        for q in e[1:]:                                                 # the button is made 10 percent smaller and wider again, so its icon has to move out
            assert q[:6] == b'P_Icon'; q[25] |= 8; struct.pack_into('<I', q, 36, info(pos=(-311, -4 if q[:9] == b'P_IconSdw' else 0)))
        for w in ('W_BtnLSdw', 'W_BtnLine', 'W_BtnBg_00', 'W_BtnPtn_00', 'W_BtnPtn_01', 'N_Cursor'):
            q = bytearray(40); q[:len(w)] = w.encode(); q[25] = 16; struct.pack_into('<I', q, 36, info(size=(780, 102) if w == 'N_Cursor' else (800, 138))); e.append(q)
        r = bytearray(b[:0x60]) + b''.join(e) + rest; struct.pack_into('<I', r, 4, len(r)); struct.pack_into('<I', r, 0x54, n + 6); struct.pack_into('<ff', r, 0x2c, -142, y); struct.pack_into('<ff', r, 0x44, .9, .9); return bytes(r)
    outfit = next(b for t, b in parts if t == b'prt1' and name(b) == 'L_BtnOutfit')
    for t, b in parts:
        if t == b'txl1':
            n = u32(b, 8); names = [b[12 + u32(b, 12 + 4 * i):].split(b'\0')[0] for i in range(n)] + [b'ElsaPuzzle^t']; tex = n; heads = b''; body = b''
            for x in names: heads += struct.pack('<I', 4 * (n + 1) + len(body)); body += x + b'\0'
            b = b'txl1' + struct.pack('<II', align(12 + len(heads + body), 4), n + 1) + heads + body; b = b.ljust(align(len(b), 4), b'\0')
        elif t == b'mat1':
            n = u32(b, 8); at = [u32(b, 12 + 4 * i) for i in range(n)] + [len(b)]; m = [b[at[i]:at[i + 1]] for i in range(n)]; mats = n
            for i in (6, 7, 8):
                x = bytearray(m[i])
                if i > 6: assert x[:6] == b'P_Icon' and struct.unpack_from('<H', x, 0x2c)[0] == 4; struct.pack_into('<H', x, 0x2c, tex)
                m.append(bytes(x))
            heads = b''; body = b''
            for x in m: heads += struct.pack('<I', 12 + 4 * len(m) + len(body)); body += x
            b = b'mat1' + struct.pack('<II', 12 + len(heads + body), len(m)) + heads + body
        elif t == b'prt1' and name(b) in ('L_BtnHead', 'L_BtnOutfit', 'L_BtnTransform'): b = button(b, {'L_BtnHead': 345, 'L_BtnOutfit': 231, 'L_BtnTransform': 117}[name(b)])
        out.append(b)
        if t == b'prt1' and name(b) == 'L_BtnSGoods': out.append(button(outfit, 3, (mats, 6)))     # next to the buttons that a new player does not see
    body = b''.join(out); h = bytearray(f[:0x14]); struct.pack_into('<I', h, 0xc, 0x14 + len(body)); struct.pack_into('<H', h, 0x10, len(out)); return bytes(h) + body

class Node:
    def __init__(s, data, bit, parent): s.data, s.bit, s.parent, s.child = data, bit, parent, [s, s]
def trie(names):                                                        # the index of names in Nintendo's resource files
    bit = lambda d, i: d >> i & 1 if i >= 0 else 0
    def differ(a, b):
        i = 0
        while a ^ b and bit(a, i) == bit(b, i): i += 1
        return i
    root = Node(0, -1, None); root.parent = root; order = [root]
    for nm in names:
        d = int.from_bytes(nm, 'big'); prev = root; cur = root.child[0]
        while cur.bit > prev.bit: prev, cur = cur, cur.child[bit(d, cur.bit)]
        cur = prev; k = differ(cur.data, d) if cur is not root else differ(0, d)
        while k < cur.parent.bit: cur = cur.parent
        if k < cur.bit: n = Node(d, k, cur.parent); n.child[bit(d, k) ^ 1] = cur; cur.parent.child[bit(d, cur.parent.bit)] = n; cur.parent = n
        elif k > cur.bit: n = Node(d, k, cur); n.child[bit(d, k) ^ 1] = cur if bit(cur.data, k) == bit(d, k) ^ 1 else root; cur.child[bit(d, cur.bit)] = n
        else:
            old = cur.child[bit(d, k)]; j = differ(old.data, d) if old is not root else differ(0, d); n = Node(d, j, cur); n.child[bit(d, j) ^ 1] = old; cur.child[bit(d, k)] = n
        order.append(n)
    return [(n.bit & 0xffffffff, order.index(n.child[0]), order.index(n.child[1])) for n in order]

def bc4(a):
    hi, lo = int(a.max()), int(a.min()); pal = np.array([hi, lo] + ([(hi * (7 - i) + lo * i) / 7 for i in range(1, 7)] if hi > lo else [hi] * 6)); bits = 0
    for i, v in enumerate(a.reshape(16)): bits |= int(np.abs(pal - v).argmin()) << 3 * i
    return bytes([hi, lo]) + bits.to_bytes(6, 'little')
def swizzled(alpha):                                                    # 128 x 128 BC5, blocks of four GOBs
    lin = np.zeros((32, 512), np.uint8)
    for y in range(32):
        for x in range(32): lin[y, x * 16:x * 16 + 16] = np.frombuffer(bc4(np.full((4, 4), 255)) + bc4(alpha[y * 4:y * 4 + 4, x * 4:x * 4 + 4].astype(int)), np.uint8)
    out = np.zeros(0x4000, np.uint8); X = np.arange(512)
    for y in range(32): out[X // 64 * 2048 + y // 8 * 512 + X % 64 // 32 * 256 + y % 8 // 2 * 64 + X % 32 // 16 * 32 + y % 2 * 16 + X % 16] = lin[y]
    return out.tobytes()

def new_textures(b, name, alpha):
    b = bytearray(b); n = u32(b, 0x24); table = u64(b, 0x28); dic = u64(b, 0x38); at = [u64(b, table + 8 * i) for i in range(n)]; string = lambda o: bytes(b[o + 2:o + 2 + struct.unpack_from('<H', b, o)[0]])
    names = [string(u64(b, o + 0x60)) for o in at]; brtd = u64(b, 0x30); rlt = u32(b, 0x18)
    old = trie(names)
    for i, t in enumerate(old): assert (u32(b, dic + 8 + 16 * i), *struct.unpack_from('<HH', b, dic + 12 + 16 * i)) == t, ('index of names', i, t)      # proves the builder on the original
    last = at[-1]; new = last + 0x2a8; assert not any(b[new:brtd]); src = at[4]; assert names[4] == b'IconCharaMenu_Outfit^t'
    b[new:new + 0x2a8] = b[src:src + 0x2a8]; t2 = new + 0x2a8; d2 = align(t2 + 8 * (n + 1), 8); s2 = d2 + 8 + 16 * (n + 2); end = align(s2 + 2 + len(name) + 1, 8); assert end < brtd
    pointers = [(new + 0x60, 3), (new + 0x80, 2), (t2, n + 1), *((d2 + 16 + 16 * i, 1) for i in range(n + 2))]
    for o in (0x60, 0x68, 0x70, 0x80, 0x88):
        v = u64(b, new + o)
        if src <= v < src + 0x2a8: struct.pack_into('<Q', b, new + o, v - src + new)
    struct.pack_into('<Q', b, new + 0x60, s2); struct.pack_into('<I', b, last + 4, new - last); struct.pack_into('<I', b, new + 4, brtd - new)
    b[s2:end] = (struct.pack('<H', len(name)) + name).ljust(end - s2, b'\0')
    struct.pack_into(f'<{n + 1}Q', b, t2, *at, new); struct.pack_into('<4sI', b, d2, b'_DIC', n + 1)
    text = [u64(b, dic + 16)] + [u64(b, o + 0x60) for o in at] + [s2]
    for i, (bit, l, r) in enumerate(trie(names + [name])): struct.pack_into('<IHHQ', b, d2 + 8 + 16 * i, bit, l, r, text[i])
    struct.pack_into('<I', b, 0x24, n + 1); struct.pack_into('<Q', b, 0x28, t2); struct.pack_into('<Q', b, 0x38, d2)
    f = struct.unpack_from; used = max(u64(b, u64(b, o + 0x70)) + u32(b, o + 0x50) for o in at); used = align(used, 0x200); data = swizzled(alpha)
    struct.pack_into('<Q', b, new + 0x2a0, used); r2 = align(used + len(data), 0x1000); body = b[:used] + data; body = body.ljust(r2, b'\0')
    assert b[brtd:brtd + 4] == b'BRTD'; struct.pack_into('<Q', body, brtd + 8, u64(b, brtd + 8) + r2 - rlt)
    s0 = f('<QIIII', b, rlt + 0x10); s1 = f('<QIIII', b, rlt + 0x28); entry = [bytes(b[rlt + 0x40 + 8 * i:rlt + 0x48 + 8 * i]) for i in range(s0[4] + s1[4])]
    e0 = entry[:s0[4]] + [struct.pack('<IHBB', p, 1, k, 0) for p, k in pointers]; e1 = entry[s0[4]:] + [struct.pack('<IHBB', new + 0x2a0, 1, 1, 0)]
    body += b'_RLT' + struct.pack('<III', r2, 2, 0) + struct.pack('<QIIII', 0, 0, end, 0, len(e0)) + struct.pack('<QIIII', 0, brtd, r2 - brtd, len(e0), len(e1)) + b''.join(e0 + e1)
    struct.pack_into('<II', body, 0x18, r2, len(body)); return bytes(body)

def files(b):
    h = struct.unpack_from('<H', b, 4)[0]; n = struct.unpack_from('<H', b, h + 6)[0]; names = h + 12 + 16 * n + 8; r = []
    for i in range(n):
        _, a, s, e = struct.unpack_from('<4I', b, h + 12 + 16 * i); o = names + (a & 0xffffff) * 4; r.append((b[o:b.index(b'\0', o)].decode(), s, e))
    return r, u32(b, 0xc), h + 12
def new_archive(b, swap):
    r, data, table = files(b); out = bytearray(b[:data]); at = 0
    for i, (nm, s, e) in enumerate(r):
        d = swap.get(nm, b[data + s:data + e]); at = align(len(out) - data, 0x1000 if nm.endswith(('.bnsh', '.bntx')) else 16); out = out.ljust(data + at, b'\0') + d; struct.pack_into('<II', out, table + 16 * i + 8, at, at + len(d))
    struct.pack_into('<I', out, 8, len(out)); return bytes(out)

def difference(a, b):
    K = 16; seen = {}; ops = []; lit = bytearray(); i = 0
    for o in range(0, len(a) - K, 4): seen.setdefault(a[o:o + K], o)
    last = 0
    while i < len(b):
        cand = [last] if a[last:last + K] == b[i:i + K] else []; o = seen.get(b[i:i + K])
        if o is not None: cand.append(o)
        best = (0, 0)
        for o in cand:
            n = 0
            while o + n < len(a) and i + n < len(b) and a[o + n:o + n + 4096] == b[i + n:i + n + 4096] and n + 4096 <= min(len(a) - o, len(b) - i): n += 4096
            while o + n < len(a) and i + n < len(b) and a[o + n] == b[i + n]: n += 1
            best = max(best, (n, o))
        if best[0] >= K:
            if lit: ops.append((None, bytes(lit))); lit = bytearray()
            ops.append((best[1], best[0])); i += best[0]; last = best[1] + best[0]
        else: lit.append(b[i]); i += 1; last += 1
    if lit: ops.append((None, bytes(lit)))
    return ops
def fnv(b):
    h = 0xcbf29ce484222325
    for c in b: h = (h ^ c) * 0x100000001b3 & (1 << 64) - 1
    return h
def layout(romfs, test=None):
    import zstandard
    a = zstandard.ZstdDecompressor().decompress((Path(romfs) / 'Layout/Cmn_CharacterMenu.Nin_NX_NVN.blarc.zs').read_bytes(), max_output_size=1 << 24); r, data, _ = files(a); get = {n: a[data + s:data + e] for n, s, e in r}
    assert new_archive(a, {}) == a, 'the archive cannot be rebuilt'
    px = np.frombuffer((A / 'items.bin').read_bytes(), np.uint8)[-PUZZLE * PUZZLE:].reshape(PUZZLE, PUZZLE)
    b = new_archive(a, {'blyt/Cmn_CharacterMenu.bflyt': new_layout(get['blyt/Cmn_CharacterMenu.bflyt']), 'timg/__Combined.bntx': new_textures(get['timg/__Combined.bntx'], b'ElsaPuzzle^t', px)})
    ops = difference(a, b); out = struct.pack('<4sIIIQQ', b'ELD1', len(a), len(b), len(ops), fnv(a), fnv(b)); back = b''
    for o, d in ops:
        if o is None: out += struct.pack('<II', 0xffffffff, len(d)) + d.ljust(align(len(d), 4), b'\0'); back += d
        else: out += struct.pack('<II', o, d); back += a[o:o + d]
    assert back == b; (A / 'customize.bin').write_bytes(out); print('customize.bin', len(out), 'parts', len(ops), 'new bytes', sum(len(d) for o, d in ops if o is None), 'page', len(a), '->', len(b))
    if test: Path(test).write_bytes(zstandard.ZstdCompressor(write_content_size=True).compress(b)); Path(test + '.raw').write_bytes(b)

if __name__ == '__main__':
    if len(sys.argv) > 2 and sys.argv[1] == 'layout': layout(*sys.argv[2:4])
    elif len(sys.argv) > 1 and sys.argv[1] == 'icons': icons(sys.argv[2] if len(sys.argv) > 2 else 'C:/Program Files/Google/Chrome/Application/chrome.exe')
    else: raise SystemExit(__doc__)
