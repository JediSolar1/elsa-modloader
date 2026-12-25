"""Puts a tennis ball (npz and PNG) into a copy of an outfit file, so no stock ball file is needed.

npz: V, N, UV (0..1, top left), T, and for moving parts W and I (up to 4 bones for each vertex, numbers as in source/fire.hpp). The ball has radius 1 and
bone 0; ELSA gives it the size of the game's ball. Without W and I everything belongs to the ball. All bones start at the origin, ELSA places them.
"""
import struct
import numpy as np
import bfres
from bfres import u, p
from racket import write_tree, check_donor_tree

NAMES = ['co'] + [f'f{chr(97 + i)}{j}' for i in range(14) for j in range(4)] + [f'e{chr(97 + i)}' for i in range(12)]


def make(donor, mesh, albedo, name, roughness=255):
    n = len(mesh['V']); W, I = (mesh['W'].astype(float), mesh['I'].astype(int)) if 'W' in mesh else (np.eye(1, 4).repeat(n, 0), np.zeros((n, 4), int)); assert I[W > 0].max() < len(NAMES), 'unknown bone'
    M = bfres.Model(donor); sh = M.shapes[bfres.best_shape(M)]; usable = M.usable_bones(sh); free = [b for i, b in enumerate(M.names) if i and b in usable]; assert len(free) >= len(NAMES), f'the donor has only {len(free)} free bones'
    take = free[:len(NAMES)]; d = bfres.inject(donor, dict(V=mesh['V'].astype(float), N=mesh['N'].astype(float), UV=mesh['UV'].astype(float), T=mesh['T'].astype(int), W=W, I=I, bones=take), name)
    M = bfres.Model(d); b = bytearray(d); sk = u(b, M.fmdl + 0x18, 'Q')[0]; tr, bones, to_bone, inverse = u(b, sk + 8, 'QQQQ'); check_donor_tree(b, tr, M.names)
    at = [u(b, bones + 0x60 * i, 'Q')[0] for i in range(len(M.names))]; assert len(set(at)) == len(at); others = {u(b, u(b, M.fmdl + 0x28, 'Q')[0] + 0x60 * i + 8, 'Q')[0] for i in range(len(M.shapes))}; assert not others & set(at)
    unit = np.eye(4)[:3]; found = np.frombuffer(bytes(b[inverse:inverse + 48 * M.smooth]), '<f4').reshape(-1, 3, 4)
    for i in range(M.smooth): assert np.abs(found[i] - np.linalg.inv(M.world[M.matrix_bone[i]])[:3]).max() < 2e-3, ('the place of the inverse matrices', i)      # proves the reading before anything is overwritten
    new = []
    for i, (o, old) in enumerate(zip(at, M.names)):
        x = NAMES[take.index(old)] if old in take else 'z' + old[1:]; new.append(x); assert len(x) <= len(old); k = x.encode(); b[o:o + 2 + len(old)] = struct.pack('<H', len(k)) + k.ljust(len(old), b'\0')
        q = bones + 0x60 * i                                         # every bone hangs on the first one, at the origin, without turn; no "this part is one or zero" marks
        if i: p(b, q + 0x2a, 'h', 0)
        flags = u(b, q + 0x34, 'I')[0]; p(b, q + 0x34, 'I', flags & 0x007fffff); p(b, q + 0x38, '10f', 1, 1, 1, 0, 0, 0, 1, 0, 0, 0)
    for i in range(M.smooth): b[inverse + 48 * i:inverse + 48 * i + 48] = unit.astype('<f4').tobytes()
    assert len(set(new)) == len(new); write_tree(b, tr, new)
    for i, x in enumerate(new): assert bfres.lookup(b, tr, x) == i, x
    assert bfres.lookup(b, tr, 'Root') == -1
    out = bfres.set_textures(bytes(b), albedo, roughness); R = bfres.Model(out); sh = R.shapes[bfres.best_shape(R)]; i, w = R.weights(sh)      # read back
    assert R.name == name and all(np.allclose(m, np.eye(4)) for m in R.world) and np.abs(R.attr(sh, '_p0')[:, :3] - mesh['V']).max() < 1e-4 and (R.indices(sh) == mesh['T']).all(), 'read back'
    full = np.zeros((n, len(NAMES))); np.add.at(full, (np.arange(n)[:, None], I), W); got = np.zeros((n, len(NAMES))); num = np.array([NAMES.index(x) if x in NAMES else -1 for x in R.names]); np.add.at(got, (np.arange(n)[:, None], num[i]), w); assert np.abs(full - got).max() < .01, 'weights'
    return out
