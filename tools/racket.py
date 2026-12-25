"""Puts a hand-held model (npz with V, N, UV, T and a PNG) into a copy of an outfit file, so no stock racket file is needed.

The model hangs on one bone of the outfit's skeleton. All bones get other names, so the player's animations cannot move them
and the game finds the hand only on the player's own body. Shaders: those of the stock outfit that the donor was made from.
Axes of the model: hand at the origin, +Y from the hand to the tip, racket face along Z, metres.
"""
import struct
import numpy as np
import bfres
from bfres import u, p, text

BONE = 'Spine_2'                                            # in the first shape's bone list, and its visibility sphere has 2.5 m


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


def make(donor, mesh, albedo, name, roughness=200):
    n = len(mesh['V']); W = np.zeros((n, 4)); W[:, 0] = 1
    m = dict(V=mesh['V'].astype(float), N=mesh['N'].astype(float), UV=mesh['UV'].astype(float), T=mesh['T'].astype(int), W=W, I=np.zeros((n, 4), int), bones=[BONE])
    d = bfres.inject(donor, m, name); M = bfres.Model(d); b = bytearray(d)
    sk = u(b, M.fmdl + 0x18, 'Q')[0]; tr, bones = u(b, sk + 8, 'QQ'); same = check_donor_tree(b, tr, M.names)
    at = [u(b, bones + 0x60 * i, 'Q')[0] for i in range(len(M.names))]; assert len(set(at)) == len(at)
    for o in at: b[o + 2] = ord('z')                         # Arm_1_R becomes zrm_1_R
    new = [text(b, o) for o in at]; assert len(set(new)) == len(new) and not set(new) & set(M.names)
    write_tree(b, tr, new)
    for i, x in enumerate(new): assert bfres.lookup(b, tr, x) == i, x
    assert bfres.lookup(b, tr, 'ItemPoint_R') == -1 and bfres.lookup(b, tr, 'Spine_1') == -1
    out = bfres.set_textures(bytes(b), albedo, roughness)
    R = bfres.Model(out); sh = R.shapes[bfres.best_shape(R)]; i, w = R.weights(sh)      # read back
    assert R.name == name and np.abs(R.attr(sh, '_p0')[:, :3] - mesh['V']).max() < 1e-4 and (R.indices(sh) == mesh['T']).all() and set(R.names[k] for k in np.unique(i)) == {'z' + BONE[1:]}, 'read back'
    return out, same
