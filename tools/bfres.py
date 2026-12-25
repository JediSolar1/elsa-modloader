"""Reads Switch Sports model files (.bfres) and puts a new mesh, textures and name into a copy of one.

    python -I modding/tools/bfres.py show FILE.bfres[.zs]     lists bones, shapes and textures
    python -I modding/tools/bfres.py donors FOLDER            says which outfits in a Model folder can carry a new outfit

"Donor" = the stock outfit file whose skeleton, material and shader settings the new outfit keeps.
"""
import struct
import sys
from pathlib import Path
import numpy as np

# vertex formats: value in the file -> (kind, numpy type, components)
FORMATS = {0x1805: ('float', '<f4', 3), 0x1505: ('float', '<f2', 4), 0x1205: ('float', '<f2', 2), 0x1705: ('float', '<f4', 2),
           0x0e02: ('10_10_10_2', '<u4', 1), 0x0b02: ('snorm', 'i1', 4), 0x0b01: ('unorm', 'u1', 4), 0x0b03: ('uint', 'u1', 4),
           0x1201: ('unorm', '<u2', 2), 0x1202: ('snorm', '<i2', 2), 0x0901: ('unorm', 'u1', 2), 0x0902: ('snorm', 'i1', 2),
           0x0903: ('uint', 'u1', 2), 0x0201: ('unorm', 'u1', 1), 0x0203: ('uint', 'u1', 1)}
RGBA8, RGBA8_SRGB, RGBA8_SNORM, BC3 = 0x0b01, 0x0b06, 0x0b02, 0x1c01


def load(path):
    d = Path(path).read_bytes()
    if d[:4] == b'\x28\xb5\x2f\xfd':
        import zstandard
        d = zstandard.ZstdDecompressor().decompress(d, max_output_size=1 << 28)
    if d[:4] != b'FRES':
        raise SystemExit(f'{path} is not a bfres file')
    return d


def u(b, o, f):
    return struct.unpack_from('<' + f, b, o)


def p(b, o, f, *v):
    struct.pack_into('<' + f, b, o, *v)


def text(b, o):
    return bytes(b[o + 2:o + 2 + u(b, o, 'H')[0]]).decode()


def lowest_bit(name):
    """Bit that the name tree of a list with one entry must test: the lowest set bit, counted from the last letter."""
    b = name.encode()
    return next(i for i in range(len(b) * 8) if b[-1 - i // 8] >> i % 8 & 1)


def lookup(b, d, name):
    """Finds a name the way the game does: walks the tree of the list at d, returns the entry number or -1."""
    s = name.encode(); last, at = -1, u(b, d + 8 + 4, 'H')[0]
    while True:
        bit, *way = u(b, d + 8 + 16 * at, 'iHH')
        if bit <= last:
            break
        last, i = bit, bit // 8
        at = way[s[-1 - i] >> bit % 8 & 1 if i < len(s) else 0]
    return at - 1 if at and text(b, u(b, d + 8 + 16 * at + 8, 'Q')[0]) == name else -1


def up(n, a):
    return -(-n // a) * a


class Model:
    """First model of a bfres file: skeleton, shapes and textures."""

    def __init__(s, data):
        s.b = b = bytes(data)
        s.fmdl = m = u(b, 0x28, 'Q')[0]
        s.name = text(b, u(b, m + 8, 'Q')[0])
        sk = u(b, m + 0x18, 'Q')[0]
        nb, smooth, rigid = u(b, sk + 0x38, 'HHH')
        s.bones, s.world = [], []
        for i in range(nb):
            o = u(b, sk + 0x10, 'Q')[0] + i * 0x60
            _, parent, sm, rg = u(b, o + 0x28, 'Hhhh')
            flags, v = u(b, o + 0x34, 'I')[0], u(b, o + 0x38, '10f')
            s.bones.append(dict(name=text(b, u(b, o, 'Q')[0]), parent=parent, smooth=sm))
            M = np.eye(4)
            M[:3, :3] = rotation(v[3:7], flags >> 12 & 1) * np.array(v[:3])
            M[:3, 3] = v[7:]
            s.world.append(M if parent < 0 else s.world[parent] @ M)
        s.names = [x['name'] for x in s.bones]
        s.smooth, s.rigid = smooth, rigid
        s.matrix_bone = u(b, u(b, sk + 0x18, 'Q')[0], f'{smooth + rigid}H')     # matrix number -> bone number
        s.info = u(b, 0xb0, 'Q')[0]
        s.base = u(b, s.info + 8, 'Q')[0]                                        # start of the index and vertex data
        nshape = u(b, m + 0x68, '4H')[1]
        s.shapes = [s.shape(u(b, m + 0x28, 'Q')[0] + i * 0x60) for i in range(nshape)]

    def shape(s, o):
        b = s.b
        fv, mesh, bonelist = u(b, o + 0x10, 'QQQ')
        material, _, _, nbones, influences, nmesh = u(b, o + 0x52, 'HHHHBB')
        attrs, sizes, strides = u(b, fv + 8, 'Q')[0], u(b, fv + 0x30, 'Q')[0], u(b, fv + 0x38, 'Q')[0]
        c, na, nbuf, nv = u(b, fv + 0x48, 'IBBxxI')
        bufs = []
        for k in range(nbuf):
            c = up(c, 8)
            size = u(b, sizes + k * 16, 'I')[0]
            bufs.append(dict(at=s.base + c, size=size, size_at=sizes + k * 16, stride=u(b, strides + k * 16, 'I')[0]))
            c += size
        at = {}
        for k in range(na):
            n, fmt, _, off, buf = u(b, attrs + k * 16, 'QHHHH')
            at[text(b, n)] = (fmt, off, buf)
        return dict(name=text(b, u(b, o + 8, 'Q')[0]), fvtx=fv, meshes=[mesh + i * 0x38 for i in range(nmesh)], verts=nv, attrs=at, bufs=bufs,
                    material=material, influences=influences, bone_list=list(u(b, bonelist, f'{nbones}H')) if nbones else [])

    def attr(s, sh, name):
        fmt, off, buf = sh['attrs'][name]
        if fmt not in FORMATS:
            raise SystemExit(f'{sh["name"]}: vertex format {fmt:#06x} of {name} is not in FORMATS yet')
        kind, t, n = FORMATS[fmt]
        q = sh['bufs'][buf]
        w = np.dtype(t).itemsize * n
        raw = np.frombuffer(s.b, np.uint8, q['stride'] * sh['verts'], q['at']).reshape(-1, q['stride'])[:, off:off + w].copy()
        v = raw.view(t).reshape(-1, n)
        if kind == '10_10_10_2':
            v = np.stack([(v[:, 0] >> (10 * i)) & 1023 for i in range(3)], 1).astype(float)
            return np.where(v > 511, v - 1024, v) / 511
        return v / np.iinfo(t).max if kind.endswith('norm') else v

    def indices(s, sh):
        me = sh['meshes'][0]
        off, _, kind, count, first = u(s.b, me + 0x20, 'IIIII')
        return np.frombuffer(s.b, '<u2' if kind == 1 else '<u4', count, s.base + off).reshape(-1, 3).astype(int) + first

    def weights(s, sh):
        """(vertices x 4) bone numbers and weights."""
        n = sh['verts']
        if '_i0' not in sh['attrs']:
            i, w = np.zeros((n, 1), int), np.ones((n, 1))
        else:
            i = s.attr(sh, '_i0').astype(int)
            w = s.attr(sh, '_w0') if '_w0' in sh['attrs'] else np.ones((n, 1))
        w = np.pad(w[:, :4], ((0, 0), (0, max(0, 4 - w.shape[1]))))
        i = np.pad(i[:, :4], ((0, 0), (0, max(0, 4 - i.shape[1]))))
        return np.array(s.matrix_bone)[np.where(w > 0, i, i[:, :1])], w

    def usable_bones(s, sh):
        """Bones a vertex of this shape may follow: smooth matrices that are also in the shape's own bone list."""
        return {s.names[s.matrix_bone[i]] for i in range(s.smooth) if s.matrix_bone[i] in sh['bone_list']}

    def textures(s):
        return Bntx(s.b).list()


def rotation(r, euler):
    x, y, z, w = r
    if not euler:
        return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
    cx, sx, cy, sy, cz, sz = (f(a) for a in (x, y, z) for f in (np.cos, np.sin))
    return (np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]) @ np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]) @ np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]]))


# ---------------------------------------------------------------- textures

def block_address(bw, bh, bpp, gobs):
    """Where each block of a picture lies in the Switch's block-linear layout."""
    y, x = np.mgrid[0:bh, 0:bw]
    x = x * bpp
    a = ((y // (8 * gobs)) * -(-bw * bpp // 64) + x // 64) * 512 * gobs + ((y % (8 * gobs)) // 8) * 512
    x, y = x % 64, y % 8
    return a + (x // 32) * 256 + (y // 2) * 64 + ((x % 32) // 16) * 32 + (y % 2) * 16 + x % 16


def tile(blocks):
    """(bh, bw, bpp) uint8 -> tiled bytes, and the block height the file must state."""
    bh, bw, bpp = blocks.shape
    log = 0
    while log < 4 and bh > 8 << log:
        log += 1
    g = 1 << log
    out = np.zeros(-(-bw * bpp // 64) * -(-bh // (8 * g)) * 512 * g, np.uint8)
    a = block_address(bw, bh, bpp, g)
    for k in range(bpp):
        out[a + k] = blocks[..., k]
    return out.tobytes(), log


def bc3(rgba):
    """Simple BC3 encoder: one colour line per 4x4 block, eight alpha steps."""
    h, w = rgba.shape[:2]
    B = rgba.reshape(h // 4, 4, w // 4, 4, 4).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 4).astype(float)
    out = np.zeros((len(B), 16), np.uint8)
    A = B[..., 3]
    a0, a1 = A.max(1), A.min(1)
    steps = np.stack([a0, a1] + [((7 - i) * a0 + i * a1) / 7 for i in range(1, 7)], 1)
    ix = np.abs(A[..., None] - steps[:, None]).argmin(-1).astype(np.uint64)
    ix[a0 == a1] = 0
    bits = np.zeros(len(B), np.uint64)
    for i in range(16):
        bits |= ix[:, i] << np.uint64(3 * i)
    out[:, 0], out[:, 1] = a0, a1
    for i in range(6):
        out[:, 2 + i] = (bits >> np.uint64(8 * i)) & np.uint64(255)
    C = B[..., :3]
    m = C.mean(1, keepdims=True)
    d = C - m
    axis = np.linalg.eigh(np.einsum('nij,nik->njk', d, d))[1][:, :, -1]
    t = np.einsum('nij,nj->ni', d, axis)
    top = np.array([31, 63, 31])
    e0, e1 = (np.clip(np.round((m[:, 0] + axis * k[:, None]) / 255 * top), 0, top).astype(int) for k in (t.max(1), t.min(1)))
    word = lambda c: (c[:, 0] << 11) | (c[:, 1] << 5) | c[:, 2]
    s = word(e0) < word(e1)
    e0[s], e1[s] = e1[s].copy(), e0[s].copy()
    c0, c1 = e0 / top * 255, e1 / top * 255
    P = np.stack([c0, c1, (2 * c0 + c1) / 3, (c0 + 2 * c1) / 3], 1)
    ci = ((C[:, :, None] - P[:, None]) ** 2).sum(-1).argmin(-1)
    ci[word(e0) == word(e1)] = 0
    cb = np.zeros(len(B), np.uint32)
    for i in range(16):
        cb |= ci[:, i].astype(np.uint32) << np.uint32(2 * i)
    out[:, 8:12] = np.stack([word(e0), word(e1)], 1).astype('<u2').view(np.uint8).reshape(-1, 4)
    out[:, 12:16] = cb[:, None].astype('<u4').view(np.uint8).reshape(-1, 4)
    return out.reshape(h // 4, w // 4, 16)


class Bntx:
    """The texture archive at the end of a bfres file."""

    def __init__(s, bfres):
        s.f = bytes(bfres)
        s.ext = u(s.f, 0xb8, 'Q')[0]                        # list of embedded files: address, size
        s.at = u(s.f, s.ext, 'Q')[0]
        if s.f[s.at:s.at + 4] != b'BNTX':
            raise SystemExit('the first embedded file is not a texture archive')
        s.size = u(s.f, s.at + 0x1c, 'I')[0]
        s.b = bytearray(s.f[s.at:s.at + s.size])
        n, table, s.data = u(s.b, 0x24, 'IQQ')
        s.items = [u(s.b, table + 8 * i, 'Q')[0] for i in range(n)]

    def entry(s, q):
        mips = u(s.b, q + 0x16, 'H')[0]
        w, h = u(s.b, q + 0x24, 'II')
        ptr = u(s.b, q + 0x70, 'Q')[0]
        return dict(at=q, name=text(s.b, u(s.b, q + 0x60, 'Q')[0]), w=w, h=h, mips=mips, format=u(s.b, q + 0x1c, 'I')[0],
                    size=u(s.b, q + 0x50, 'I')[0], ptr=ptr, start=u(s.b, ptr, 'Q')[0])

    def list(s):
        return [s.entry(q) for q in s.items]

    def pixels(s, name):
        """Decodes an uncompressed 8-bit RGBA texture."""
        e = next(e for e in s.list() if e['name'] == name)
        if e['format'] >> 8 != 0x0b:
            raise SystemExit(f'{name} is compressed ({e["format"]:#x})')
        a = block_address(e['w'], e['h'], 4, 1 << u(s.b, e['at'] + 0x34, 'I')[0])
        d = np.frombuffer(bytes(s.b), np.uint8, e['size'], e['start'])
        return np.stack([d[a + k] for k in range(4)], -1)

    def replace(s, new):
        """new: name -> (format, picture (h, w, 4), channel order or None). Returns the whole bfres file with the new textures."""
        b = s.b
        rlt = u(b, 0x18, 'I')[0]
        if b[rlt:rlt + 4] != b'_RLT' or b[s.data:s.data + 4] != b'BRTD':
            raise SystemExit('unexpected texture archive layout')
        body = bytearray()
        for e in sorted(s.list(), key=lambda e: e['start']):
            body += b'\0' * (up(len(body), 0x200) - len(body))
            start, old = s.data + 0x10 + len(body), list(u(b, e['ptr'], f'{e["mips"]}Q'))
            if e['name'] in new:
                fmt, px, order = new[e['name']]
                h, w = px.shape[:2]
                blob, log = tile(bc3(px) if fmt == BC3 else px)
                q = e['at']
                p(b, q + 0x16, 'H', 1)
                p(b, q + 0x1c, 'I', fmt)
                p(b, q + 0x24, 'II', w, h)
                p(b, q + 0x34, 'I', log)
                p(b, q + 0x50, 'I', len(blob))
                if order:
                    b[q + 0x58:q + 0x5c] = bytes(order)
                ptrs = [start] * e['mips']                  # the unused detail levels point at the picture itself
            else:
                blob = bytes(b[e['start']:e['start'] + e['size']])
                ptrs = [x - e['start'] + start for x in old]
            p(b, e['ptr'], f'{len(ptrs)}Q', *ptrs)
            body += blob
        tail = bytearray(b[rlt:])
        # The game makes a graphics memory pool out of this block: start and length must be multiples of 0x1000, or it crashes.
        body += b'\0' * (up(len(body), 0x1000) - len(body))
        end = s.data + 0x10 + len(body)
        if end % 0x1000 or (s.at + end) % 0x1000:
            raise SystemExit('the texture data does not start at a multiple of 0x1000')
        head = b[:s.data + 0x10]
        p(head, s.data + 8, 'Q', len(body) + 0x10)
        p(head, 0x18, 'II', end, end + len(tail))
        p(tail, 4, 'I', end)
        p(tail, 16 + 24 + 12, 'I', len(body) + 0x10)
        out = head + body
        out += b'\0' * (end - len(out)) + tail
        room = up(len(out), 0x1000)
        f = bytearray(s.f[:s.at]) + out + b'\0' * (room - len(out))
        old_rlt = u(s.f, 0x18, 'I')[0]
        if s.f[old_rlt:old_rlt + 4] != b'_RLT' or old_rlt != s.at + up(s.size, 0x1000):
            raise SystemExit('something follows the texture archive; this file needs its own handling')
        at = len(f)
        f += s.f[old_rlt:]
        p(f, 0x18, 'II', at, len(f))
        p(f, at + 4, 'I', at)
        p(f, at + 16 + 4 * 24 + 8, 'II', s.at, room)
        if u(f, s.ext + 8, 'Q')[0]:
            p(f, s.ext + 8, 'Q', len(out))
        return bytes(f)


# ---------------------------------------------------------------- new mesh

def encode(sh, mesh, matrix_of):
    """Vertex buffers of a shape for a new mesh: dict with V, N, UV (0..1, top left), bones (names), weights."""
    n = len(mesh['V'])
    N = mesh['N'] / np.maximum(np.linalg.norm(mesh['N'], axis=1), 1e-9)[:, None]
    ref = np.where(np.abs(N[:, 1:2]) > .9, [[1., 0, 0]], [[0, 1., 0]])
    t = np.cross(ref, N)
    t /= np.linalg.norm(t, axis=1)[:, None]
    one, zero = np.ones((n, 1)), np.zeros((n, 3))
    o = np.argsort(-mesh['W'], 1, kind='stable')
    W, I = np.take_along_axis(mesh['W'], o, 1), np.take_along_axis(mesh['I'], o, 1)
    q = np.floor(W * 255).astype(int)
    q[:, 0] += 255 - q.sum(1)                                # weights must add up to exactly 255
    I = matrix_of[np.where(q > 0, I, I[:, :1])]              # unused places repeat the first bone, never matrix 0
    if (I < 0).any():
        raise SystemExit('a weight uses a bone this shape cannot follow')
    src = {'p': np.hstack([mesh['V'], one]), 'n': np.hstack([N, one]), 't': np.hstack([t, one]), 'b': np.hstack([np.cross(N, t), one]),
           'c': np.hstack([zero, one]), 'u': mesh['UV'], 'i': I, 'w': q / 255.}
    bufs = [np.zeros((n, x['stride']), np.uint8) for x in sh['bufs']]
    for name, (fmt, off, buf) in sh['attrs'].items():
        if fmt not in FORMATS or name[1:2] not in src:
            raise SystemExit(f'{sh["name"]}: cannot write {name} in format {fmt:#06x}')
        kind, ty, comps = FORMATS[fmt]
        if name[1] in 'iw' and (name[2:] != '0' or comps < 4 and (q[:, comps:] > 0).any()):
            raise SystemExit(f'{sh["name"]}: {name} holds fewer than 4 bones per vertex, choose another donor')
        v = src[name[1]]
        if kind == '10_10_10_2':
            k = np.round(v[:, :3] * 511).astype(int) & 1023
            a = (k[:, 0] | k[:, 1] << 10 | k[:, 2] << 20 | 1 << 30).astype('<u4')[:, None]
        else:
            v = v[:, :comps]
            if kind == 'unorm':
                v = np.clip(np.round(v * np.iinfo(ty).max), 0, np.iinfo(ty).max)
            elif kind == 'snorm':
                v = np.round(np.clip(v, -1, 1) * np.iinfo(ty).max)
            a = v.astype(ty)
        a = np.ascontiguousarray(a)
        bufs[buf][:, off:off + a.itemsize * a.shape[1]] = a.view(np.uint8).reshape(n, -1)
    return [x.tobytes() for x in bufs]


def inject(data, mesh, new_name, shape=None):
    """Puts the mesh into one shape of a copy of the donor, collapses its other shapes and renames the model."""
    m = Model(data)
    k = best_shape(m) if shape is None else m.names_of_shapes().index(shape)
    target = m.shapes[k]
    n, tris = len(mesh['V']), mesh['T']
    if n > 65535 or tris.max() >= n:
        raise SystemExit(f'{n} vertices: the limit is 65,535')
    usable = m.usable_bones(target)
    used = {mesh['bones'][i] for i in np.unique(mesh['I'][mesh['W'] > 0])}
    if used - usable:
        raise SystemExit(f'shape {target["name"]} cannot follow these bones: {", ".join(sorted(used - usable))}.\nChoose another donor (bfres.py donors) or move those weights to a parent bone.')
    num = {m.names[bone]: i for i, bone in list(enumerate(m.matrix_bone[:m.smooth]))}
    matrix_of = np.array([num.get(x, -1) if x in used else -1 for x in mesh['bones']])

    b, rlt = bytearray(data), u(data, 0x18, 'I')[0]
    sec = lambda i: rlt + 16 + i * 24 + 8
    if b[rlt:rlt + 4] != b'_RLT' or u(b, rlt + 8, 'I')[0] != 5:
        raise SystemExit('unexpected relocation table')
    buf, places, vplaces = bytearray(), [], []
    align = lambda: buf.extend(b'\0' * (up(len(buf), 8) - len(buf)))
    for i, sh in enumerate(m.shapes):                                            # indices first
        align()
        places.append(len(buf))
        me = sh['meshes'][0]
        count, first = u(b, me + 0x2c, 'II')
        if i == k:
            idx = tris.astype('<u2').tobytes()
        elif sh['verts'] == 3 and count == 3 and u(b, me + 0x28, 'I')[0] == 1 and first == 0:
            idx = data[m.base + u(b, me + 0x20, 'I')[0]:][:6]                    # already collapsed
        else:
            idx = bytes(6)                                                      # one triangle without area
        buf += idx
    align()
    vstart = len(buf)
    for i, sh in enumerate(m.shapes):                                            # then vertices
        align()
        vplaces.append(len(buf))
        for j, v in enumerate(encode(sh, mesh, matrix_of) if i == k else [data[x['at']:x['at'] + 3 * x['stride']] for x in sh['bufs']]):
            align()
            buf += v
            p(b, sh['bufs'][j]['size_at'], 'I', len(v))
    vend = len(buf)
    old_end = m.base + u(b, m.info + 4, 'I')[0]
    size = up(vend, 0x1000)
    buf += b'\0' * (size - vend)
    shift = m.base + size - old_end
    for i, sh in enumerate(m.shapes):
        p(b, sh['fvtx'] + 0x48, 'I', vplaces[i])
        p(b, sh['fvtx'] + 0x50, 'I', n if i == k else 3)
        count = tris.size if i == k else 3
        for me in sh['meshes']:
            sub, _, _, bufsize = u(b, me, '4Q')
            p(b, me + 0x20, 'I', places[i])
            p(b, me + 0x28, 'III', 1, count, 0)
            p(b, bufsize, 'I', count * 2)
            for j in range(u(b, me + 0x34, 'H')[0]):
                p(b, sub + 8 * j, 'II', 0, 0 if j else count)
    p(b, m.info + 4, 'I', size)
    b = b[:m.base] + buf + b[old_end:]
    rlt += shift
    p(b, 0x18, 'II', rlt, len(b))
    p(b, rlt + 4, 'I', rlt)
    p(b, sec(1), 'II', m.base, vstart)
    p(b, sec(2), 'II', m.base + vstart, vend - vstart)
    moved, first, entries = [], None, 0
    for i in (3, 4):                                                             # memory pool and embedded files moved
        o, sz, e0, cnt = u(b, sec(i), 'IIII')
        p(b, sec(i), 'I', o + shift)
        moved.append((o, o + sz))
        first = e0 if first is None else first
        entries += cnt
    for i in range(first, first + entries):
        ps, sc, oc, pad = u(b, rlt + 16 + 5 * 24 + i * 8, 'IHBB')
        for x in range(sc):
            for y in range(oc):
                z = ps + (x * (oc + pad) + y) * 8
                v = u(b, z, 'Q')[0]
                if not any(lo <= v < hi for lo, hi in moved):
                    raise SystemExit(f'pointer {v:#x} at {z:#x} does not lead into the moved part')
                p(b, z, 'Q', v + shift)

    s_at = u(b, m.fmdl + 8, 'Q')[0]
    old, new = m.name.encode(), new_name.encode()
    if len(new) > len(old):
        raise SystemExit(f'the model name may have at most {len(old)} characters with this donor ("{m.name}")')
    p(b, s_at, 'H', len(new))
    b[s_at + 2:s_at + 2 + len(old)] = new.ljust(len(old), b'\0')
    d = u(b, 0x30, 'Q')[0]
    if u(b, d + 4, 'I')[0] != 1:
        raise SystemExit('the donor holds more than one model')
    p(b, d + 8 + 16, 'I', lowest_bit(new_name))                                  # the game searches by this bit; a wrong one makes it wait for ever
    assert lookup(b, d, new_name) == 0
    old_v = np.vstack([m.attr(sh, '_p0')[:, :3] for sh in m.shapes])
    grow = max((old_v.min(0) - mesh['V'].min(0)).max(), (mesh['V'].max(0) - old_v.max(0)).max())
    if grow > .08:
        print(f'WARNING: the mesh reaches {grow * 100:.0f} cm outside the donor. The donor\'s visibility limits are kept, so parts may vanish near the screen edge.')
    return bytes(b)


Model.names_of_shapes = lambda s: [x['name'] for x in s.shapes]


def best_shape(m):
    return max(range(len(m.shapes)), key=lambda i: (len(m.usable_bones(m.shapes[i])), m.shapes[i]['verts']))


# what the working hoodie uses for every other map: (channel order, format, value)
FLAT = {'Mtl': ((2, 2, 2, 2), RGBA8, (0, 0, 0, 255)), 'Nrm': ((2, 3, 0, 1), RGBA8_SNORM, (0, 0, 127, 0)), 'Ocl': ((2, 2, 2, 1), RGBA8, (255, 255, 255, 255)),
        'Rgh': ((2, 2, 2, 2), RGBA8, (255, 255, 255, 255)), 'Tcl': ((2, 3, 4, 5), RGBA8, (0, 0, 0, 0))}


def set_textures(data, albedo, roughness=255):
    """Colour picture into every *_Alb texture, plain values into the other known maps."""
    new, left = {}, []
    for e in Bntx(data).list():
        k = e['name'].rsplit('_', 1)[-1]
        if k == 'Alb':
            new[e['name']] = (RGBA8_SRGB, albedo, (2, 3, 4, 5))
        elif k in FLAT:
            order, fmt, v = FLAT[k]
            v = (roughness,) * 3 + (255,) if k == 'Rgh' else v
            new[e['name']] = (fmt, np.tile(np.array(v, np.uint8), (4, 4, 1)), order)
        else:
            left.append(e['name'])
    if not any(n.endswith('_Alb') for n in new):
        raise SystemExit('the donor has no texture that ends in _Alb')
    if left:
        print('WARNING: textures left as they are:', ', '.join(left))
    return Bntx(data).replace(new)


def show(path):
    m = Model(load(path))
    print('model', m.name, '| bones', len(m.bones), '| smooth matrices', m.smooth)
    for i, x in enumerate(m.bones):
        print(f'  {i:3} {x["name"]:28} parent {x["parent"]:3}  at', np.round(m.world[i][:3, 3], 3).tolist())
    for s in m.shapes:
        print('shape', s['name'], '| vertices', s['verts'], '| detail levels', len(s['meshes']), '| bones', len(m.usable_bones(s)), '| material', s['material'],
              '|', ' '.join(f'{k}:{f:#06x}' for k, (f, _, _) in s['attrs'].items()))
    for e in m.textures():
        print('texture', e['name'], f'{e["w"]}x{e["h"]}', 'levels', e['mips'], f'format {e["format"]:#x}')


NEED = [f'{b}_{s}' for b in ('Leg_1', 'Leg_2', 'Ankle', 'Toe', 'Arm_1', 'Arm_2', 'Clavicle') for s in 'LR'] + ['Waist', 'Spine_1', 'Spine_2', 'Spine_3']


def covers(bones, need):
    """A limb counts when the bone itself or one of its helper parts can be followed."""
    return [n for n in need if not any(b == n or b.startswith(n + '_') for b in bones)]


def donors(folder):
    rows = []
    for f in sorted(Path(folder).glob('Ply_Clothes*.bfres*')):
        try:
            m = Model(load(f))
            s = m.shapes[best_shape(m)]
            bad = [k for k, (fmt, _, _) in s['attrs'].items() if fmt not in FORMATS or k[1] not in 'pntbcuiw']
            miss = covers(m.usable_bones(s), NEED)
            alb = sum(e['name'].endswith('_Alb') for e in m.textures())
            rows.append((len(miss) + 9 * bool(bad) + 9 * (not alb), f.name, len(m.usable_bones(s)), len(m.shapes), alb, miss, bad))
        except (SystemExit, Exception) as e:
            rows.append((99, f.name, 0, 0, 0, [str(e)[:80]], []))
    for r in sorted(rows):
        print('GOOD ' if r[0] == 0 else 'no   ', r[1], '| bones', r[2], '| shapes', r[3], '| colour maps', r[4], '| missing:', ', '.join(r[5]) or 'nothing', '| formats not known:', ', '.join(r[6]) or 'none')
    if not rows:
        print('no Ply_Clothes files in', folder)


if __name__ == '__main__':
    if len(sys.argv) != 3 or sys.argv[1] not in ('show', 'donors'):
        raise SystemExit(__doc__)
    (show if sys.argv[1] == 'show' else donors)(sys.argv[2])
