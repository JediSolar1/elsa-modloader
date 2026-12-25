"""Puts a hat or mask (npz with V, N, UV, T and a PNG) into a copy of an outfit file, so no stock hat file is needed.

The model is made in the outfit's T-pose, at the place where it is worn. Everything hangs on the bone Head, which gets the name Follow_Head:
the game gives such a bone the place of the player's own Head bone in every frame. All other bones get names that the player does not have.
Shaders: those of the stock outfit that the donor was made from.
"""
import struct
import numpy as np
import bfres
from bfres import u, p, text


def bits(s, i): return s[-1 - i // 8] >> i % 8 & 1 if i // 8 < len(s) else 0


def tree(names):
    """Search tree of a name list as the game's files have it: rows of (bit, left, right), first row is the root."""
    s = [b''] + [n.encode() for n in names]; T = [[-1, 0, 0]]
    if names: T[0][1] = 0
    def walk(key):
        last, at = -1, T[0][1]
        while T[at][0] > last: last = T[at][0]; at = T[at][1 + bits(key, last)]
        return at
    for k in range(1, len(s)):
        key, near = s[k], s[walk(s[k])]
        bit = next(i for i in range(8 * max(len(key), len(near))) if bits(key, i) != bits(near, i))
        parent, side, at = 0, 1, T[0][1]
        while T[parent][0] < T[at][0] < bit: parent, side = at, 1 + bits(key, T[at][0]); at = T[at][side]
        row = [bit, k, k]; row[2 - bits(key, bit)] = at; T.append(row); T[parent][side] = k
    return T


def write_tree(b, d, names):
    n = u(b, d + 4, 'I')[0]; assert n == len(names)
    for i, row in enumerate(tree(names)): p(b, d + 8 + 16 * i, 'iHH', *row)


def check_donor_tree(b, d, names):                          # my tree of the untouched names must find what the file's own tree finds
    for i, n in enumerate(names): assert bfres.lookup(b, d, n) == i, n
    return [u(b, d + 8 + 16 * i, 'iHH') for i in range(len(names) + 1)] == [tuple(r) for r in tree(names)]


def widen(d, mesh):
    """Boxes that the game uses to leave out what is not on the screen: made large enough for the new model."""
    b = bytearray(d); M = bfres.Model(d); o = u(b, M.fmdl + 0x28, 'Q')[0] + 0x60 * bfres.best_shape(M); box = u(b, o + 0x38, 'Q')[0]; at = box
    while at < u(b, o + 0x40, 'Q')[0]:
        c, e = np.array(u(b, at, '3f')), np.array(u(b, at + 12, '3f')); assert (np.abs(c) < 3).all() and (e > 0).all() and (e < 3).all()
        lo, hi = np.minimum(c - e, mesh['V'].min(0) - .05), np.maximum(c + e, mesh['V'].max(0) + .05); p(b, at, '6f', *(lo + hi) / 2, *(hi - lo) / 2); at += 24
    return bytes(b)


def make(donor, mesh, albedo, name, roughness=255):
    n = len(mesh['V']); W = np.zeros((n, 4)); W[:, 0] = 1
    m = dict(V=mesh['V'].astype(float), N=mesh['N'].astype(float), UV=mesh['UV'].astype(float), T=mesh['T'].astype(int), W=W, I=np.zeros((n, 4), int), bones=['Head'])
    d = bfres.inject(donor, m, name); M = bfres.Model(d); b = bytearray(d); new = 'Follow_Head'
    sk = u(b, M.fmdl + 0x18, 'Q')[0]; tr, bones = u(b, sk + 8, 'QQ'); check_donor_tree(b, tr, M.names)
    row = [bones + 0x60 * i for i in range(len(M.names))]; at = [u(b, r, 'Q')[0] for r in row]; assert len(set(at)) == len(at)
    head = M.names.index('Head'); big = M.names.index('Arm_1_L_HelperBone_1')
    keys = [tr + 8 + 16 * (i + 1) + 8 for i in range(len(M.names))]; assert [u(b, k, 'Q')[0] for k in keys] == at      # the search tree points at the same texts
    for o in at: b[o + 2] = ord('z')                         # Arm_1_R becomes zrm_1_R
    room = u(b, at[big], 'H')[0]; assert room >= len(new); b[at[big]:at[big] + 2 + room] = struct.pack('<H', len(new)) + new.encode().ljust(room, b'\0')
    for x in (row, keys): p(b, x[head], 'Q', at[big]); p(b, x[big], 'Q', at[head])      # the two bones swap their texts: only the long one has room for the new name
    names = [text(b, u(b, r, 'Q')[0]) for r in row]; assert len(set(names)) == len(names) and not set(names) & set(M.names) and names[head] == new
    write_tree(b, tr, names)
    for i, x in enumerate(names): assert bfres.lookup(b, tr, x) == i, x
    assert bfres.lookup(b, tr, 'Head') == -1 and bfres.lookup(b, tr, 'Spine_1') == -1
    out = bfres.set_textures(bytes(b), albedo, roughness)
    R = bfres.Model(out); sh = R.shapes[bfres.best_shape(R)]; i, w = R.weights(sh)      # read back
    assert R.name == name and np.abs(R.attr(sh, '_p0')[:, :3] - mesh['V']).max() < 1e-4 and (R.indices(sh) == mesh['T']).all() and {R.names[k] for k in np.unique(i)} == {new}, 'read back'
    assert np.allclose(R.world[head], M.world[head]); return widen(out, mesh)
