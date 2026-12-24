"""Plays Nintendo Switch Sports from a PC. The game needs ELSA and the mod "Test Controls"; no controller has to be connected.

    python -I tools/pad.py --ftp 192.168.0.10:5000 "connect 1; press A; wait 60; stick R down; press A"
    python -I tools/pad.py --put "copy-to-switch {pc} {sd}" --get "copy-from-switch {sd} {pc}" "swing forehand"
    python -I tools/pad.py --show "swing forehand"            only prints the file that would be sent

Commands, separated by ; and played one after the other (60 frames = 1 second):
    connect 1 2 ...   these players have a pair of Joy-Con held by the PC (connect none = give them back)
    player N          the next commands are for this player (1 at the start)
    press A+B [F]     holds buttons for F frames (6), then lets go for 6
    hold ZR / let     keeps buttons down during the next commands / lets go
    stick L|R left|right|up|down [F]   pushes a stick for F frames (6), then lets go for 12
    grip              answers the page "Press the buttons" before a match (all four buttons and ZR)
    wait F            waits
    level             the controller lies level and points forward again
    move F AX AY AZ GX GY GZ           own movement for F frames: g without gravity, turns per second (right hand)
    swing forehand|backhand|down|up|throw [POWER]      a ready-made swing, POWER 1 = normal
Buttons: A B X Y L R ZL ZR PLUS MINUS LS RS LEFT UP RIGHT DOWN SL SR
Works offline only: do not use it in Play Globally or with friends.
"""
import argparse, io, math, os, shlex, subprocess, sys, tempfile, time
BUTTONS = {k: 1 << i for i, k in enumerate('A B X Y LS RS L R ZL ZR PLUS MINUS LEFT UP RIGHT DOWN'.split())} | {'SL': 1 << 26, 'SR': 1 << 27}
STICK = {'left': (-32767, 0), 'right': (32767, 0), 'up': (0, 32767), 'down': (0, -32767)}
# axis the hand turns around (x right, y out of the front end, z out of the buttons) and its direction
SWINGS = {'forehand': (2, 1), 'backhand': (2, -1), 'down': (0, -1), 'up': (0, 1), 'throw': (0, 1)}


class Script:
    def __init__(s): s.lines, s.player, s.held = [], 1, 0
    def step(s, frames, buttons=0, stick=(0, 0, 0, 0), move=None):
        t = f's {max(1, int(frames))} {s.player} {s.held | buttons:x} ' + ' '.join(str(v) for v in stick)
        s.lines.append(t + (' ' + ' '.join(str(round(v * 1000)) for v in move) if move else ''))
    def swing(s, kind, power=1.0):
        axis, sign = SWINGS[kind]
        for frames, turn in ((14, -.9), (12, 4.2 * power)):                # back slowly, then through
            for i in range(frames):
                k = math.sin(math.pi * (i + .5) / frames); g = [0, 0, 0]; g[axis] = sign * turn * k
                w = g[axis] * 2 * math.pi; pull = w * w * .45 / 9.81       # the hand moves on a circle of about 45 cm
                s.step(1, move=[0, -min(pull, 7.5), 0, *g])
        s.step(30)
    def add(s, text):
        for part in text.replace('\n', ';').split(';'):
            w = part.split()
            if not w or w[0][0] == '#': continue
            c, a = w[0].lower(), w[1:]
            try:
                if c == 'connect': s.lines.append(f'p {0 if a == ["none"] else sum(1 << int(x) - 1 for x in a)}'); s.step(2)
                elif c == 'player': s.player = int(a[0]); assert 1 <= s.player <= 4
                elif c == 'press': s.step(int(a[1]) if len(a) > 1 else 6, sum(BUTTONS[b] for b in a[0].upper().split('+'))); s.step(6)
                elif c == 'hold': s.held |= sum(BUTTONS[b] for b in a[0].upper().split('+')); s.step(1)
                elif c == 'let': s.held = 0; s.step(1)
                elif c == 'stick': x, y = STICK[a[1].lower()]; s.step(int(a[2]) if len(a) > 2 else 6, stick=(x, y, 0, 0) if a[0].upper() == 'L' else (0, 0, x, y)); s.step(12)
                elif c == 'grip': s.step(60, sum(BUTTONS[b] for b in ('A', 'B', 'X', 'Y', 'ZR'))); s.step(30)
                elif c == 'wait': s.step(int(a[0]))
                elif c == 'level': s.lines.append(f'o {s.player}')
                elif c == 'move': v = [float(x) for x in a[1:]]; assert len(v) == 6; s.step(int(a[0]), move=v)
                elif c == 'swing': s.swing(a[0].lower(), float(a[1]) if len(a) > 1 else 1.0)
                else: raise KeyError(c)
            except (KeyError, IndexError, ValueError, AssertionError): raise SystemExit(f'not understood: "{part.strip()}"')
        return s
    def text(s, number):
        if len(s.lines) > 2048: raise SystemExit('too long: at most 2048 steps in one go')
        return f'id {number}\n' + '\n'.join(s.lines) + '\nend\n'
    def seconds(s): return sum(int(l.split()[1]) for l in s.lines if l[0] == 's') / 60


def send(text, seconds, put, get):
    """put(text) and get() -> text move the two files. Waits until the game has played everything."""
    number = text.split('\n', 1)[0].split()[1]; put(text); end = time.time() + seconds * 1.5 + 30; time.sleep(min(seconds, 30))
    while time.time() < end:
        r = get()
        if f'done {number}' in r: return True
        if f'bad {number}' in r: raise SystemExit('ELSA refused it: ' + r)
        time.sleep(.3)
    raise SystemExit('no answer from the game. Is it running, with the mod "Test Controls" on?')


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('commands'); a.add_argument('--ftp'); a.add_argument('--put'); a.add_argument('--get'); a.add_argument('--show', action='store_true'); a = a.parse_args()
    s = Script().add(a.commands); text = s.text(int(time.time() * 10) % 100000000)
    if a.show: print(text); return
    if a.ftp:
        import ftplib
        host, _, port = a.ftp.partition(':'); f = ftplib.FTP(); f.connect(host, int(port or 21), 10); f.login()
        def put(t): f.storbinary('STOR /elsa/control/in.txt', io.BytesIO(t.encode()))
        def get():
            b = io.BytesIO()
            try: f.retrbinary('RETR /elsa/control/out.txt', b.write)
            except ftplib.error_perm: pass
            return b.getvalue().decode()
    elif a.put and a.get:
        d = tempfile.mkdtemp(); pc = os.path.join(d, 'c.txt').replace('\\', '/')
        def run(t, sd): return subprocess.run([x.format(pc=pc, sd=sd) for x in shlex.split(t)], capture_output=True)
        def put(t):
            with open(pc, 'w', newline='\n') as o: o.write(t)
            for _ in range(10):                                            # the game reads the file ten times a second
                r = run(a.put, 'elsa/control/in.txt')
                if not r.returncode: break
                time.sleep(.13)
            if r.returncode: raise SystemExit(f'could not send: {r.stdout} {r.stderr}')
        def get():
            run(a.get, 'elsa/control/out.txt')
            with open(pc) as i: return i.read()
    else: raise SystemExit('say how to reach the SD card: --ftp or --put and --get')
    send(text, s.seconds(), put, get); print('played')


if __name__ == '__main__': main()
