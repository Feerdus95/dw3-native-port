"""A Digimon's attack as Digital Card Battle shows it, frame by frame, with no emulator: contact sheets to hold a conversion against.

    python tools/dcbmods/dcbview.py <digimon> <18|19|20> [--every 4] [--out DIR] [--dcb DIR] [--scripts A B]

    python tools/dcbmods/dcbview.py diaboromon 19 --every 4 --out C:\\Users\\claudevm\\mg\\ref

DIGIMON is a converter of this folder (install.py's DIGIMON), the number its attack as the converters number them (EFFECTS and IMPACTS give the
two scripts; --scripts names them outright). --dcb is the folder with DCB's F.DRV and E.DRV (dcb-extract/files of the workspace when left out).
It writes DIR/<digimon>_<attack>_<nn>.png, 24 frames a sheet, and DIR/<digimon>_<attack>.txt, every command the scripts gave with its tick.
Nothing it writes may be committed or published: it is all DCB's.

A frame of a sheet: its label ('A' the attacker's script, 'B' the script of the one that is hit, the tick, what the scripts did since the last
frame shown); the picture through DCB's own camera (320x240); and the same instant from the side, the attacker on the left (stage z +750) and
its rival on the right (-750), the floor the line they stand on (the view goes up with a
model that flies off its top). The red box is the Digimon DCB hides at that moment: the game shows the
attacker alone while its script runs and the one that is hit alone afterwards. The rival is not known here, so the attacker's own model
stands in for it. To look at a sheet from the VM, bring it as base64 (cmd's `type` would cut a PNG short) and decode it there:

    pc.sh 'C:\\Python314\\python.exe -c "import base64,sys;sys.stdout.write(base64.b64encode(open(sys.argv[1],chr(114)+chr(98)).read()).decode())" FILE.png' | base64 -d > sheet.png

What is DCB's, tick for tick (dcbscene.py, dcbanim.py, dcbmotion.py, dcbkinds.py, dcbvm.py say where each thing is read from): the script
machine with what it reads back from its effects, the bones' easing from clip to clip and the bones a key hides, the camera entry of the
model the camera follows, the effects' motion laws, rings, sprites, trails, streaks, model effects, screen fades, the textures and palettes
in video memory. What is not, and each sheet says so at the bottom: lighting (faces carry their texture or their own colour), the stage's
model, sounds (in the .txt only), the sphere and light-motion effects, the screen copies, texture animations of a model, the places in the
ordering table (faces go by depth), the game's random numbers, and the idle pose the Digimon had reached when the attack began (it starts on
the idle's first key)."""
import argparse, importlib, os, struct, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dcbdraw, dcbscene, install
from dcbanim import apply

COLS, ROWS, CELL_W, VIEW_H, SIDE_H, BAR = 6, 4, 320, 240, 150, 22
SIDE, FLOOR = CELL_W / 3200.0, SIDE_H - 14      # the side view: 3200 units of the stage across, the floor 14 rows from the bottom
ALWAYS = 'NOT DCB: lighting, stage model, sounds, ordering-table places, rand(), the idle pose at the start'


class Disc:
    """DCB's drives as files of a folder: disc(drive, name) -> the entry's bytes"""
    def __init__(s, folder): s.folder = folder; s.index = {}

    def __call__(s, drive, name):
        path = os.path.join(s.folder, drive + '.DRV')
        if drive not in s.index:
            s.index[drive] = found = {}
            with open(path, 'rb') as f:
                while True:
                    e = f.read(32)
                    if len(e) < 32 or struct.unpack_from('<i', e, 0)[0] == 0: break
                    found[e[16:32].split(b'\0')[0].decode('latin1')] = struct.unpack_from('<ii', e, 4)
        if name not in s.index[drive]: return None
        sector, size = s.index[drive][name]
        with open(path, 'rb') as f: f.seek(sector * 2048); return f.read(size)


def inverse(M):
    return [[M[0][i], M[1][i], M[2][i], -sum(M[k][i] * M[k][3] for k in range(3))] for i in range(3)]


def stage(view, hidden):
    """the battle's wire floor (createWireGrid(2000, 3000, 9, 13): sug_battle.c) and a box where each hidden Digimon stands, in the view"""
    out = []; seg = lambda a, b, c: out.append(('L', (apply(view, a), apply(view, b)), None, (c, c), None, None, 0, None))
    for i in range(9): x = -1000 + 250 * i; seg((x, 0, -1500), (x, 0, 1500), (40, 70, 110))
    for i in range(13): z = -1500 + 250 * i; seg((-1000, 0, z), (1000, 0, z), (40, 70, 110))
    for slot in hidden:
        z = dcbscene.PLACE if slot == 0 else -dcbscene.PLACE; c = [(x, y, z + d) for y in (0, -400) for x, d in ((-150, -150), (150, -150), (150, 150), (-150, 150))]
        for i in range(4): seg(c[i], c[(i + 1) % 4], (200, 40, 40)); seg(c[4 + i], c[4 + (i + 1) % 4], (200, 40, 40)); seg(c[i], c[4 + i], (200, 40, 40))
    return out


def brief(events):
    out = []
    for script, tick, name, args in events:
        if name in ('loadPak', 'rootGet', 'bgOn'): continue
        out.append(name + ''.join(' ' + str(a) for a in args[:2] if a is not None))
    return ' '.join(out)


def cell(scene, tex, name, tick, prims, view, shown, events):
    cv = dcbdraw.Canvas(CELL_W, BAR + VIEW_H + SIDE_H + 2, (0, 0, 0)); extra = stage(view, [n for n in (0, 1) if n not in shown])
    main = dcbdraw.Canvas(CELL_W, VIEW_H, (16, 16, 24)); dcbdraw.draw(main, extra + prims, tex); cv.blit(main, 0, BAR)
    inv = inverse(view); row = FLOOR; followed = scene.models.get(scene.target)
    if followed:      # the side view goes up with the model the camera follows, once it leaves the picture's top
        own = getattr(followed, 'owner', None); root = (scene.bones(('fx', own) if own else scene.target) or [own.m])[0]
        row = max(FLOOR, 50 - apply(inv, [root[i][3] for i in range(3)])[1] * SIDE)
    side = dcbdraw.Canvas(CELL_W, SIDE_H, (8, 20, 16)); dcbdraw.draw(side, dcbdraw.from_side(extra + prims, inv), tex, (SIDE, CELL_W / 2, row))
    cv.blit(side, 0, BAR + VIEW_H + 2)
    x = cv.text(2, 1, '%s %d' % (name, tick), (255, 230, 80) if name == 'A' else (90, 230, 255), 2)
    cv.text(x + 8, 3, 'cam ' + ('free' if scene.target < 0 else 'fx model' if scene.target > 1 else 'attacker' if scene.target == 0 else 'rival'), (170, 170, 170))
    cv.text(2, 14, brief(events)[:79], (230, 230, 230))
    return cv


def sheets(digimon, attack, scripts, dcb, every, out):
    disc = Disc(dcb); number = dict((d[0], d[2]) for d in install.DIGIMON)[digimon]; started = time.time()
    scene = dcbscene.Scene(disc, number, scripts[0], scripts[1]); tex = dcbdraw.Texels(scene.vram); cells = []; done = 0; paths = []; ticks = {}
    for name, tick, prims, view, shown in scene.frames():
        ticks[name] = tick + 1
        if tick % every: continue
        cells.append(cell(scene, tex, name, tick, prims, view, shown, scene.events[done:])); done = len(scene.events)
    lines = ['DCB REFERENCE: %s attack %d. A = script %s, the attacker alone (%d ticks). B = script %s, over the one that is hit (%d ticks, its stand-in is'
             ' the same model). 1 frame in %d.' % (digimon, attack, scripts[0], ticks.get('A', 0), scripts[1], ticks.get('B', 0), every),
             "Top: DCB's own camera. Bottom: from the side, attacker left (z +750), rival right (z -750). Red box: the Digimon DCB hides just then.",
             ALWAYS + ''.join(', ' + m for m in sorted(scene.missing))]
    per = COLS * ROWS; ch = cells[0].h + 2
    for n in range(0, len(cells), per):
        part = cells[n:n + per]; rows = (len(part) + COLS - 1) // COLS
        sheet = dcbdraw.Canvas(COLS * (CELL_W + 2), rows * ch + 12 * len(lines) + 4, (50, 50, 50))
        for i, c in enumerate(part): sheet.blit(c, i % COLS * (CELL_W + 2), i // COLS * ch)
        for i, text in enumerate(lines): sheet.text(4, rows * ch + 2 + 12 * i, text, (255, 255, 255) if i < 2 else (255, 170, 90), 2)
        path = os.path.join(out, '%s_%d_%02d.png' % (digimon, attack, n // per + 1)); sheet.png(path + '.tmp'); os.replace(path + '.tmp', path); paths.append(path)
    log = os.path.join(out, '%s_%d.txt' % (digimon, attack))
    with open(log + '.tmp', 'w', encoding='utf-8', newline='\n') as f:
        for script, tick, name, args in scene.events: f.write('%s %4d %s %s\n' % (script, tick, name, ' '.join(str(a) for a in args)))
    os.replace(log + '.tmp', log)
    return paths, ticks, time.time() - started


def main():
    ap = argparse.ArgumentParser(description="contact sheets of a Digimon's attack as Digital Card Battle shows it")
    ap.add_argument('digimon'); ap.add_argument('attack', type=int); ap.add_argument('--every', type=int, default=4); ap.add_argument('--out', default='.')
    ap.add_argument('--dcb'); ap.add_argument('--scripts', type=int, nargs=2, metavar=('ATTACK', 'IMPACT'))
    a = ap.parse_args(); here = os.path.dirname(os.path.abspath(__file__)); dcb = a.dcb
    for up in range(2, 6):
        if dcb: break
        guess = os.path.join(here, *['..'] * up, 'dcb-extract', 'files')
        if os.path.exists(os.path.join(guess, 'F.DRV')): dcb = guess
    if not dcb: sys.exit("DCB's F.DRV and E.DRV were not found: name their folder with --dcb")
    scripts = a.scripts
    if not scripts:
        rig = importlib.import_module(a.digimon); scripts = (rig.EFFECTS[a.attack][0], getattr(rig, 'IMPACTS', {}).get(a.attack, (None,))[0])
    os.makedirs(a.out, exist_ok=True)
    paths, ticks, took = sheets(a.digimon, a.attack, scripts, dcb, a.every, a.out)
    print('%s %d: %s ticks, %d sheets in %.0f s' % (a.digimon, a.attack, ticks, len(paths), took))
    for p in paths: print(' ', p)


if __name__ == '__main__':
    main()
