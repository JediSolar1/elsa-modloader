"""python -I tests/save_check.py      (after tools/build.py; needs this repository inside switch-sports-decomp with local-only/work/main.img, and the package capstone)

Runs the game's own check before saving (CheckSavedOutfitOrders) for two to four accounts in a small interpreter, without and with ELSA's patch.
Added outfits and hats must not stop the game there, and a really broken save must still be found.
Not covered: errors 0x3e and 0x3f (a number in the list that the game does not know). They use a search tree that is not built here, so they are left out."""
import random, struct, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R.parent / 'mods/unlock-all-cosmetics/source')); import simulate as S
COUNT = [13, 0, 150, 50, 45, 30, 35, 32, 0, 10, 60]; DIST = 0x3dc8000; SIZES = {**{c: COUNT[c] for c in range(11)}, 8: 35}
elf = (R / 'build/elsa.elf').read_bytes(); plug = bytearray(0x40000)
for i in range(struct.unpack_from('<H', elf, 56)[0]):
    t, _, off, va, _, size, _, _ = struct.unpack_from('<IIQQQQQQ', elf, struct.unpack_from('<Q', elf, 32)[0] + i * 56)
    if t == 1 and va + size <= len(plug): plug[va:va + size] = elf[off:off + size]
nm = subprocess.run(['C:/devkitPro/devkitA64/bin/aarch64-none-elf-nm', str(R / 'build/elsa.elf')], capture_output=True, text=True).stdout.split('\n')
G_MAIN = next(int(l.split()[0], 16) for l in nm if l.endswith(' g_main')); IPS = next((R / 'build/sd').rglob('*.ips')).read_bytes()

class Check(S.Cpu):
    def __init__(s, patch, added, saves):
        img = bytearray(S.BASE); patch and S.apply(img, IPS); super().__init__(img); s.p2 = bytearray(plug) + bytearray(max(0, G_MAIN + 16 - len(plug))); s.err = []; w, A = s.wr, s.alloc
        s.saves = saves; w(0x366e210, 1, 1); cats = {k: sorted(v) for k, v in S.CATS.items()}
        for c, i in added: cats[c].append(i)
        for c in range(11): w(0x366e1e0 + 4 * c, c, 4); w(0x3669100 + 4 * c, 100 + c, 4)
        reg = A(0x600); pr = A(8); w(pr, reg, 8); w(0x3623db8, pr, 8)
        for c, l in cats.items():
            arr = A(8 * len(l) + 8); w(reg + 0x20 + c * 0x20 + 0x18, len(l), 4); w(reg + 0x400 + c * 16, len(l), 4); w(reg + 0x408 + c * 16, arr, 8)
            for j, i in enumerate(l): n = A(16); w(n, i, 1); w(n + 4, c, 4); w(arr + 8 * j, n, 8)
        gd = A(0x200); pg = A(8); w(pg, gd, 8); w(0x3623d88, pg, 8); st = gd + 0x128
        vt = A(0x40); w(vt + 0x20, 0x50000, 8); ve = A(0x40); w(ve + 0x20, 0x50010, 8); s.stub[0x50000] = lambda *a: 0; s.stub[0x50010] = lambda e, *a: s.rd(e + 0x20, 4)
        own, keys, ent = A(64 * 8), A(64 * 8), A(11 * 0x40); s.de = A(0x20); w(s.de + 8, own, 8); w(s.de + 0x14, 64, 4); w(st, vt, 8); w(st + 8, 11, 4); w(st + 0x10, ent, 8); w(st + 0x18, keys, 8); w(st + 0x24, 64, 4)
        for c in range(11):
            for t, k, v in ((own, 100 + c, 1000 + c), (keys, 1000 + c, c)): w(t + k % 64 * 8, k, 4); w(t + k % 64 * 8 + 4, v, 4)
            n = SIZES[c]; d = A(4 * n * 4 + 4); e = ent + c * 0x40; w(e, ve, 8); w(e + 0x10, n, 4); w(e + 0x20, 4 * n, 4); w(e + 0x28, d, 8)
            for p in range(4):
                for i in saves[p]['own'].get(c, ()): w(d + 4 * (p * n + i - 1), 2, 4)
        s.stub[0x285d110] = lambda a, v, n, *r: [s.wr(a + j, v & 255, 1) for j in range(n)] and 0
        s.stub[0x1714bc0] = lambda who, code, extra, f, line, *a: s.err.append((hex(s.rd(code, 4)), extra & 0xffffffff))
        s.stub[0x50020] = lambda dst, p, who, c, *a: [s.wr(s.rd(dst + 8, 8) + j, v, 1) for j, v in enumerate(s.saves[p & 3]['list'][c & 15])] and 0
        s.stub[0x50030] = lambda dst, p, who, c, *a: [(s.wr(s.rd(dst + 8, 8) + 2 * j, v[0], 1), s.wr(s.rd(dst + 8, 8) + 2 * j + 1, v[1], 1)) for j, v in enumerate(s.saves[p & 3]['list'][c & 15])] and 0
        s.stub[0x285e000] = lambda *a: 0; m, o = s.loc(DIST + G_MAIN, 8); m[o:o + 8] = bytes(8)           # the game's code is at 0 here
    def loc(s, a, n): return (s.p2, a - DIST) if DIST <= a < DIST + len(s.p2) else super().loc(a, n)
    def step(s):
        pc = s.pc
        if pc in s.stub: return super().step()
        t = s.cache.get(pc)
        if t is None: m, o = s.loc(pc, 4); i = next(s.md.disasm(bytes(m[o:o + 4]), pc)); q = [x.strip() for x in S.re.findall(r'\[[^\]]*\]!?|[^,\[\]]+', i.op_str) if x.strip()]; t = s.cache[pc] = (i.mnemonic, q)
        k, o = t
        if k in ('blr', 'br'): s.steps += 1; to = s.g(o[0]); s.x[30] = pc + 4 if k == 'blr' else s.x[30]; s.pc = to
        elif k == 'udiv': s.p(o[0], s.g(o[1]) // s.g(o[2]) if s.g(o[2]) else 0); s.pc += 4; s.steps += 1
        elif k == 'ldarb': s.p(o[0], s.rd(s.g(o[1].strip('[]')), 1)); s.pc += 4; s.steps += 1
        else: super().step()
    def player(s, p):
        s.err = []; c = s.alloc(0x20); s.wr(c, s.de, 8); s.wr(c + 8, p, 4); s.wr(c + 0xc, 1, 1); s.wr(c + 0x10, p, 4); s.wr(c + 0x18, p, 4)
        s.call(0x847ee4, c, 0x50020, 0x50030); return [e for e in s.err if e[0] not in ('0x3e', '0x3f')]

def save(rnd, share):                                                    # a correct save: everything owned is in the lists, nothing else
    own = {c: [i for i in l if i <= SIZES[c] and rnd.random() < share] for c, l in S.CATS.items()}; order = {c: rnd.sample(own[c], len(own[c])) for c in (0, 2, 3, 7, 9, 10)}
    order[5] = [(i, c) for c in (4, 5) for i in own[c]]; order[6] = [(i, c) for c in (6, 8) for i in own[c]]; return {'own': own, 'list': order}
def run(job): patch, added, saves, p = job; return Check(patch, added, saves).player(p)
def main():
    from concurrent.futures import ProcessPoolExecutor
    bad = 0; jobs = []; rnd = random.Random(5); empty = {'own': {}, 'list': {c: [] for c in range(11)}}; full = [save(rnd, 1) for _ in range(4)]; mixed = [save(rnd, .5) for _ in range(4)]
    clancy = [(2, 152)]; every = [(2, i) for i in (149, 152, 160, 161, 164, 200, 255)] + [(4, 162), (4, 148), (7, 163), (7, 148)]; none = lambda e: e == []
    def add(what, good, *job): jobs.append((what, good, job))
    add('without the fix, one account: no stop', none, 0, clancy, [full[0]] + [empty] * 3, 0)
    add('without the fix, two accounts: the stop of the crash report', lambda e: e == [('0x10', 152)], 0, clancy, full[:2] + [empty] * 2, 0)
    add('without the fix, four accounts, all numbers: stops', lambda e: len(e) > 1, 0, every, full, 0)
    add('without added items, four accounts: no stop', none, 0, [], full, 0)
    add('with the fix, two accounts, Clancy Breach: no stop', none, 1, clancy, full[:2] + [empty] * 2, 0)
    for name, saves in (('all owned', full), ('mixed', mixed)):
        for p in range(4): add(f'with the fix, four accounts, all numbers, {name}, account {p + 1}: no stop', none, 1, every, saves, p)
    for cat, first, what in ((2, 5, 'outfit'), (4, 7, 'hat'), (7, 3, 'mask')):                         # broken saves are still found, also on the last places
        for i in (first, max(x for x in S.CATS[cat] if x <= SIZES[cat])):
            s = save(random.Random(7), .3); s['own'][cat] = sorted({*s['own'][cat], i}); k = 5 if cat == 4 else cat; s['list'][k] = [x for x in s['list'][k] if x != ((i, 4) if k == 5 else i)]
            for q in s['own'][cat]:
                e = (q, 4) if k == 5 else q
                if q != i and e not in s['list'][k]: s['list'][k].append(e)
            for patch, items in ((0, []), (1, every)): add(f'{"with" if patch else "without"} the fix, broken save, {what} {i} missing in its list: found', lambda e, i=i, k=k: e == [('0xe' if k == 5 else '0x10', i)], patch, items, [mixed[0], s, mixed[2], mixed[3]], 1)
    with ProcessPoolExecutor(8) as ex:
        for (what, good, _), e in zip(jobs, ex.map(run, [j[2] for j in jobs])): ok = good(e); bad += not ok; print('ok   ' if ok else 'WRONG', what, e or '', flush=True)
    print('all checks passed' if not bad else f'{bad} WRONG'); raise SystemExit(bad > 0)
if __name__ == '__main__': main()
