"""python -I tests/make_gear.py OUT_MODS      a mod with invented numbers for tests/gear.hpp"""
import struct, sys
from pathlib import Path
import numpy as np
o = Path(sys.argv[1]) / 'test.headwear'; o.mkdir(parents=True, exist_ok=True)
eye = np.array([[(e / 100, .5) for e in range(19)] for f in range(12)], '<f4'); mouth = np.array([[(m / 50, .25) for m in range(19)] for f in range(12)], '<f4')
hair = np.array([[[(h, k, s) for s in range(3)] for k in range(2)] for h in range(132)], '<f4')
m = np.zeros((12, 3, 4), '<f4')
for f in range(12): m[f, :, :3] = np.eye(3) * (1 + f / 10); m[f, 0, 3] = f
# at 99 the plugin takes eye 12, mouth 13; hair 0 for an unknown number
P = [(4, 1, 1, 1, 255, 0), (6, 1, 4, 0, 255, 1), (7, 1, 2, 2, 255, 2), (5, 2, 0, 0, 1, 0), (8, 15, 4, 0, 255, 1)]
b = struct.pack('<4sIII', b'HWR1', len(P), 2, 0) + eye.tobytes() + mouth.tobytes() + hair.tobytes() + b''.join(struct.pack('<8B', *p, 0, 0) + m.tobytes() for p in P) + bytes([100]) * 8192
(o / 'headwear.bin').write_bytes(b); (o / 'mod.ini').write_text('format = 2\nid = test.headwear\nname = Test Headwear\nauthor = Test\nversion = 1.0.0\ncategory = customization\ntype = headwear\nabout = Test\n')
