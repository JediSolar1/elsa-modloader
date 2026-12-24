"""Small PNG reader and writer (8-bit grey, RGB, RGBA, palette; not interlaced). Needs only numpy."""
import struct
import zlib
import numpy as np


def read(path):
    """Returns an (h, w, 4) uint8 array."""
    d = open(path, 'rb').read()
    if d[:8] != b'\x89PNG\r\n\x1a\n':
        raise SystemExit(f'{path} is not a PNG file')
    q, idat, pal, trns = 8, b'', None, b''
    while q < len(d):
        n, k = struct.unpack_from('>I4s', d, q)
        c = d[q + 8:q + 8 + n]
        q += 12 + n
        if k == b'IHDR':
            w, h, depth, kind, _, _, inter = struct.unpack('>IIBBBBB', c)
        elif k == b'PLTE':
            pal = np.frombuffer(c, np.uint8).reshape(-1, 3)
        elif k == b'tRNS':
            trns = c
        elif k == b'IDAT':
            idat += c
    if depth != 8 or inter or kind not in (0, 2, 3, 4, 6):
        raise SystemExit(f'{path}: save it as a normal 8-bit PNG without interlacing')
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[kind]
    raw = np.frombuffer(zlib.decompress(idat), np.uint8).reshape(h, w * ch + 1)
    out = np.zeros((h, w * ch), np.uint8)
    prev = np.zeros(w * ch, np.uint8)
    for y in range(h):
        f, line = raw[y, 0], raw[y, 1:].copy()
        if f == 1:
            line = np.cumsum(line.reshape(w, ch), 0, dtype=np.uint8).reshape(-1)
        elif f == 2:
            line = line + prev
        elif f in (3, 4):
            a, p = bytearray(line.tobytes()), prev.tobytes()
            for i in range(len(a)):
                left = a[i - ch] if i >= ch else 0
                if f == 3:
                    a[i] = (a[i] + (left + p[i]) // 2) & 255
                else:
                    ul = p[i - ch] if i >= ch else 0
                    e = left + p[i] - ul
                    pa, pb, pc = abs(e - left), abs(e - p[i]), abs(e - ul)
                    a[i] = (a[i] + (left if pa <= pb and pa <= pc else p[i] if pb <= pc else ul)) & 255
            line = np.frombuffer(bytes(a), np.uint8)
        out[y] = prev = line
    px = out.reshape(h, w, ch)
    a = np.full((h, w), 255, np.uint8)
    if kind == 3:
        t = np.full(256, 255, np.uint8)
        t[:len(trns)] = np.frombuffer(trns, np.uint8)
        a = t[px[..., 0]]
        px = pal[px[..., 0]]
    elif kind in (0, 4):
        a = px[..., 1] if kind == 4 else a
        px = np.repeat(px[..., :1], 3, 2)
    elif kind == 6:
        a = px[..., 3]
    return np.dstack([px[..., :3], a])


def write(path, px):
    """px: (h, w, 3 or 4) uint8 array."""
    h, w, ch = px.shape
    raw = np.zeros((h, w * ch + 1), np.uint8)
    raw[:, 1:] = px.reshape(h, -1)
    chunk = lambda k, c: struct.pack('>I', len(c)) + k + c + struct.pack('>I', zlib.crc32(k + c))
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, {3: 2, 4: 6}[ch], 0, 0, 0))
                           + chunk(b'IDAT', zlib.compress(raw.tobytes(), 9)) + chunk(b'IEND', b''))
