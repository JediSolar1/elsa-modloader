"""Builds ELSA: python -I tools/build.py --exefs FOLDER_WITH_YOUR_OWN_main_AND_subsdk0     (needs devkitA64 with libnx tools, and the Python package lz4)

Result: build/sd/atmosphere/... to copy to the SD card. The game's own files are only read, to check the version and the places that are patched.
"""
import json, struct, subprocess, sys
from pathlib import Path
import lz4.block
ROOT = Path(__file__).resolve().parents[1]; SRC = ROOT / 'source'; OUT = ROOT / 'build'; DKP = 'C:/devkitPro' if sys.platform == 'win32' else '/opt/devkitpro'
T = DKP + '/devkitA64/bin/aarch64-none-elf-'; TITLE = '0100D2F00D5C0000'; BUILD = '2F6883E890A578CE341BF36530F0883B705C4834'
# place in main, instruction that is there now, entry in crt0.s
HOOKS = [(0x83c224, 0xd101c3ff), (0x83d5d4, 0xd10203ff), (0x845424, 0xd101c3ff), (0x84421c, 0x17ffffda), (0x844cb0, 0x17ffffda), (0x217d2c0, 0xf9400029), (0x229e674, 0xf9400009),
         (0xf2d534, 0xd10343ff), (0xf2f87c, 0xd101c3ff), (0x229e854, 0xf9400009),
         (0xc3a4d8, 0xd10303ff), (0x81bf94, 0xd10183ff), (0xbe37a4, 0x94000dd6), (0x845744, 0xd101c3ff),
         (0x8014c4, 0x940002e7), (0x8016d4, 0x94000263), (0x801860, 0x94000200), (0x801a70, 0x9400017c),
         (0x8baff8, 0xa9ba7bfd),
         (0xbdb7a0, 0xd10443ff), (0x1c62464, 0x14000035), (0x153f4c4, 0x97e6eb25),
         (0x8486f0, 0x94774f55), (0x85337c, 0x94772432)]
CALLS = {0xbe37a4, 0x8014c4, 0x8016d4, 0x801860, 0x801a70, 0x153f4c4, 0x8486f0, 0x85337c}                                                  # these are calls, not jumps
# plain changes: a Mii head is built with both hairs and both noses (nn::mii flags 1 hair, 2 hair for hats, 8 nose, 0x10 flat nose; the game asks for 9)
WORDS = [(0x272c240, 0xd2800128, 0xd2800368)]

def sizes(p):
    b = p.read_bytes(); assert b[:4] == b'NSO0', p
    return b, (struct.unpack_from('<I', b, 0x34)[0] + struct.unpack_from('<I', b, 0x38)[0] + struct.unpack_from('<I', b, 0x3c)[0] + 0xfff) & ~0xfff

def run(*a):
    r = subprocess.run([str(x) for x in a], cwd=SRC, capture_output=True, text=True)
    if r.returncode or r.stderr.strip(): print(r.stdout + r.stderr)
    if r.returncode: raise SystemExit(1)

def main():
    exefs = Path(sys.argv[sys.argv.index('--exefs') + 1]); m, main_size = sizes(exefs / 'main'); _, sub_size = sizes(exefs / 'subsdk0')
    if m[0x40:0x54].hex().upper() != BUILD: raise SystemExit('this is not Switch Sports 1.5.0')
    off, _, size = struct.unpack_from('<III', m, 0x10); t = lz4.block.decompress(m[off:off + struct.unpack_from('<I', m, 0x60)[0]], uncompressed_size=size)
    distance = main_size + sub_size                                    # the loader puts rtld, main, subsdk0, subsdk1 one after the other
    OUT.mkdir(exist_ok=True); objs = []; jobs = []
    flags = ['-O2', '-fPIC', '-fvisibility=hidden', '-ffreestanding', '-fno-builtin', '-fno-exceptions', '-fno-rtti', '-fno-stack-protector', '-fno-asynchronous-unwind-tables', '-fno-threadsafe-statics', '-ffixed-x18',
             '-mtune=cortex-a57', '-std=gnu++20', '-Wall', '-Wno-misleading-indentation', '-Wno-parentheses', '-Wno-dangling-else', f'-DMAIN_DISTANCE={distance:#x}']
    if '--version' in sys.argv: flags.append(f'-DELSA_VERSION="{sys.argv[sys.argv.index("--version") + 1]}"')      # only to test the update in the Store tab
    for f in ['crt0.s', 'modname.s', 'core.cpp', 'text.cpp', 'draw.cpp', 'gfx.cpp', 'menu.cpp', 'store.cpp', 'net.cpp', 'pad.cpp', 'courts.cpp', 'items.cpp', 'rackets.cpp', 'hands.cpp', 'hats.cpp', 'balls.cpp', 'gear.cpp', 'chip.cpp', 'speed.cpp', 'cpus.cpp']:
        o = OUT / (f + '.o'); objs.append(o); jobs.append((f, subprocess.Popen([T + 'g++', *(flags if f.endswith('cpp') else []), '-c', f, '-o', str(o)], cwd=SRC, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)))
    bad = False
    for f, p in jobs:
        s = p.communicate()[0]; bad |= p.returncode != 0
        if s: print(s)
    if bad: raise SystemExit(1)
    run(T + 'ld', '-shared', '-Bsymbolic', '--no-undefined-version', '-z', 'now', '-z', 'nodynamic-undefined-weak', '--hash-style=both', '-init=_init', '-fini=_fini', '-T', SRC / 'link.ld', '-o', OUT / 'elsa.elf', *objs)
    exe = '.exe' if sys.platform == 'win32' else ''
    sd = OUT / 'sd'; ex = sd / f'atmosphere/contents/{TITLE}/exefs'; pa = sd / 'atmosphere/exefs_patches/ELSA - Modloader'; ex.mkdir(parents=True, exist_ok=True); pa.mkdir(parents=True, exist_ok=True)
    run(DKP + '/tools/bin/elf2nso' + exe, OUT / 'elsa.elf', ex / 'subsdk1'); run(DKP + '/tools/bin/npdmtool' + exe, ROOT / 'source/npdm.json', ex / 'main.npdm')
    # imports must exist in the game's SDK
    from dynsym import imports, exports
    have = exports(exefs / 'sdk') | exports(exefs / 'subsdk0') | exports(exefs / 'rtld'); need = imports(ex / 'subsdk1'); miss = sorted(need - have)
    if miss: raise SystemExit('the SDK of the game does not have: ' + ', '.join(miss))
    parts = []
    for i, (a, old) in enumerate(HOOKS):
        assert struct.unpack_from('<I', t, a)[0] == old, hex(a); to = distance + 0x20 + 4 * i - a; assert 0 < to < 1 << 27; parts.append((a, struct.pack('<I', (0x94000000 if a in CALLS else 0x14000000) | to >> 2)))
    for a, old, new in WORDS: assert struct.unpack_from('<I', t, a)[0] == old, hex(a); parts.append((a, struct.pack('<I', new)))
    parts.sort(); (pa / f'{BUILD}.ips').write_bytes(b'IPS32' + b''.join(struct.pack('>IH', a + 0x100, 4) + d for a, d in parts) + b'EEOF')
    print('built', sd, 'plugin', (ex / 'subsdk1').stat().st_size, 'bytes, distance', hex(distance), 'imports', len(need))

if __name__ == '__main__':
    sys.path.insert(0, str(Path(__file__).resolve().parent)); main()
