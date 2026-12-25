"""How much room a hat, a mask or a raised hood leaves for hair and noses. ELSA moves the hair of a Mii inside these limits (source/hats.cpp).

fit.bin: 'FIT1' and 64 x 64 bytes, the greatest distance from the middle of the head in steps of 2 mm, for all directions
(octahedral map, the middle of the picture points up). 255 = no limit.
"""
import numpy as np
C, N = np.array([0, 1.430, -.025]), 64

def directions():
    u = (np.arange(N) + .5) / N * 2 - 1; x, z = np.meshgrid(u, u); y = 1 - np.abs(x) - np.abs(z); low = y < 0
    x, z = np.where(low, (1 - np.abs(z)) * np.where(x < 0, -1, 1), x), np.where(low, (1 - np.abs(x)) * np.where(z < 0, -1, 1), z)
    d = np.stack([x, y, z], -1).reshape(-1, 3); return d / np.linalg.norm(d, axis=1)[:, None]

# a simple stand-in for the heads of all Miis: half width, front and back at some heights (metres, T-pose of the outfits)
HY = [1.13, 1.17, 1.19, 1.21, 1.23, 1.25, 1.27, 1.29, 1.31, 1.33, 1.35, 1.37, 1.39, 1.41, 1.43]
HA = [.020, .070, .122, .158, .178, .188, .193, .195, .195, .194, .191, .190, .190, .190, .190]; HF = [.110, .140, .155, .166, .170, .174, .177, .179, .181, .182, .182, .182, .182, .182, .182]
HB = [.000, .040, .062, .090, .130, .142, .154, .170, .185, .201, .213, .221, .227, .234, .236]
def head(d):
    """distance from C to the surface of the stand-in head"""
    lo, hi = np.zeros(len(d)), np.full(len(d), .5)
    for _ in range(24):
        r = (lo + hi) / 2; x, y, z = (C + d * r[:, None]).T; a, f, b = (np.interp(y, HY, q) for q in (HA, HF, HB)); k = np.where(z > C[2], f - C[2], b + C[2])
        q = ((np.abs(x) / a) ** 2.25 + (np.abs(z - C[2]) / k) ** 2.25) ** (2.6 / 2.25) + (np.maximum(y - 1.43, 0) / .265) ** 2.6; out = (q > 1) | (y < 1.13); lo, hi = np.where(out, lo, r), np.where(out, r, hi)
    return lo

def cell(d):
    """place in the map (0 .. N-1, with fractions) of directions"""
    d = d / np.maximum(np.abs(d).sum(1), 1e-9)[:, None]; x, y, z = d.T; low = y < 0
    x, z = np.where(low, (1 - np.abs(z)) * np.where(x < 0, -1, 1), x), np.where(low, (1 - np.abs(x)) * np.where(z < 0, -1, 1), z)
    return np.clip(np.stack([x, z], -1) * N / 2 + N / 2 - .5, 0, N - 1)

def room(V, T):
    """distance to the inside of the mesh for each direction, inf = nothing there"""
    D = directions(); R = np.full(len(D), np.inf); A = V[T] - C; a, e1, e2 = A[:, 0], A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]
    mid = A.mean(1); r = np.linalg.norm(mid, axis=1); mid = mid / r[:, None]; wide = np.linalg.norm(A - A.mean(1)[:, None], axis=2).max(1) / np.maximum(r, .02) + .01
    for i, d in enumerate(D):
        k = np.nonzero(mid @ d > np.cos(np.minimum(wide, 1.5)))[0]
        if not len(k): continue
        h = np.cross(d, e2[k]); q = (e1[k] * h).sum(1); q = np.where(np.abs(q) < 1e-14, 1e-14, q); u = -(a[k] * h).sum(1) / q; w = np.cross(-a[k], e1[k]); v = (w @ d) / q; t = (e2[k] * w).sum(1) / q
        ok = (u >= -1e-4) & (v >= -1e-4) & (u + v <= 1.0002) & (t > .02)
        if ok.any(): R[i] = t[ok].min()
    return R

def limits(V, T, gap=.004, slope=.7, deepest=.05):
    """The limit gets larger with the distance from the edge outside of it and smaller inside, so that also the straight line between two hair points stays under the edge."""
    D = directions(); R = room(V, T); low = head(D) + .003; on = np.isfinite(R); L = np.zeros(len(D))
    if not on.any(): raise SystemExit('no mesh around the head')
    for i in range(len(D)):
        g = np.arccos(np.clip(D @ D[i], -1, 1))
        if on[i]: L[i] = min(R[i] - gap, max(low[i], R[i] - gap - (min(slope * g[~on].min() * R[i], deepest) if (~on).any() else 0)))      # not into the skin
        else: L[i] = (R[on] - gap + slope * np.maximum(g[on] - .03, 0) * R[on]).min()
    return L

def pack(L): return b'FIT1' + np.where(L > .505, 255, np.clip(np.floor(L * 500), 1, 254)).astype('u1').tobytes()

def clamp(P, L):
    """what ELSA does with the points of the hair"""
    q = P - C; r = np.linalg.norm(q, axis=1); g = cell(q); i = np.minimum(g.astype(int), N - 2); f = g - i; M = np.where(L > .505, .510, np.floor(L * 500) / 500).reshape(N, N)
    l = sum(M[i[:, 1] + b, i[:, 0] + a] * (f[:, 0] if a else 1 - f[:, 0]) * (f[:, 1] if b else 1 - f[:, 1]) for a in (0, 1) for b in (0, 1)); k = np.where((l < .5) & (r > l), l / np.maximum(r, 1e-9), 1); return C + q * k[:, None]
