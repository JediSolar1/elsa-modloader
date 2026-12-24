def fnv(b):
    h = 0xcbf29ce484222325
    for c in b: h = (h ^ c) * 0x100000001b3 & 0xffffffffffffffff
    return h
