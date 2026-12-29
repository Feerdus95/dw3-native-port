"""A Digital Card Battle effect script's effects as the game itself moves them, tick by tick, for wg_fx.py and fximpact.py.

fxrun.py tells what a script creates and when; how each effect then moves, waits, fades, is taken off what it hangs from or is started again
from registers read back is the game's own machine, which dcbscene.py runs whole (dcbvm.py, dcbmotion.py, dcbkinds.py: the reference
viewer's). A Take is one script played there: every effect object's place, turn, size and brightness at every tick, what it hangs from, whether
the game draws it, and the bones of a model effect as its clip leaves them. events() puts that on fxrun's telling: an effect is started at each
stretch of ticks the game draws it, with the stretch's record (a Rec) in its registers, which a Digimon's spec, state, glow and lasts read
instead of a law of their own; model_of() gives wg_fx.model_of a model's bones as recorded for its clip.
Left to the laws: streaks and trails (their own drawing), and what a Digimon's module keeps out (SKIP)."""
import os
import dcbscene, todcbm
from dcbanim import rot_xyz, rot_yxz
from dcbmotion import Fx

KINDS = ('model', 'ring', 'sprite', 'object')      # the effect objects taken from the machine
FAINT = 40      # a model or a ring under this of DCB's 256 is not drawn: additive, it is next to nothing there, and here it would be drawn whole
TAKES = {}


def turn(rot, matrix=rot_xyz):
    """DCB's angles (libgte's RotMatrix, x of y of z; a model's bones RotMatrixYXZ) -> a DW3 bone's, which turns z of y of x"""
    if matrix is rot_xyz and sum(1 for c in rot if c % 4096) < 2: return tuple(rot)
    return tuple(todcbm.euler_zyx(matrix(rot)))


class Take:
    """the script SUB of the F entry PAK (its E paks in ../E) played alone, as the attacker's or as the one's that is hit (STRUCK)"""
    def __init__(s, pak, sub, struck):
        root = os.path.dirname(os.path.dirname(os.path.abspath(pak)))

        def disc(drive, name):
            path = os.path.join(root, drive, name)
            return open(path, 'rb').read() if os.path.isfile(path) else None

        scene = dcbscene.Scene(disc, os.path.basename(pak), None if struck else sub, sub if struck else None)
        s.rows = {}; s.clips = {}; s.on = {}; s.leads = {}
        for name, tick, prims, view, shown in scene.frames():
            host = scene.hosts_now
            for i in sorted(host.active):
                fx = host.slots[i]
                if not isinstance(fx, Fx): continue
                model = getattr(fx, 'model', None); level = getattr(fx, 'level', 256)
                if hasattr(fx, 'shown'): drawn = fx.shown == 2 and model is not None
                elif hasattr(fx, 'sheet'): drawn = bool(fx.moves and fx.sheet and fx.frame >= 0 and not fx.suspended and level > 0)
                else: drawn = not fx.suspended and level > 0 and any(fx.size)     # shrunk to nothing, DCB draws nothing; here it would leave a speck
                s.rows.setdefault(i, {})[tick] = (drawn, fx.target, fx.source, tuple(fx.pos), tuple(fx.rot), tuple(fx.size), level)
                if drawn and model:
                    s.clips.setdefault(i, (model.id, tick, []))[2].append(
                        [(model.trans[b], model.rots[b], model.sizes[b], model.attr[b]) for b in range(model.nobj)])
        for script, tick, what, args in scene.events:
            if what == 'fxOn': s.on.setdefault(args[0], tick)
        for rows in s.rows.values():      # a tick it is turned off for: as the tick before, not drawn
            for t in range(min(rows), max(rows)):
                if t + 1 not in rows: rows[t + 1] = (False,) + rows[t][1:]


def take(pak, sub, struck=False):
    key = (os.path.abspath(pak), sub, struck)
    if key not in TAKES: TAKES[key] = Take(pak, sub, struck)
    return TAKES[key]


class Rec:
    """an effect's record from the tick START on, for N ticks drawn; held to the ticks LO-HI, through which it hangs from one thing"""
    def __init__(s, rows, start, lo, hi, n): s.rows, s.start, s.lo, s.hi, s.n = rows, start, lo, hi, n

    def at(s, t):
        """-> (place, turn, size, brightness) T ticks in"""
        row = s.rows[min(max(s.start + int(t), s.lo), s.hi)]
        return list(row[3]), list(turn(row[4])), list(row[5]), row[6]


def stretches(rows, kind, edges):
    """-> [(band, first, last tick, lo, hi)]: the stretches of ticks the game draws the effect hanging from one thing (LO-HI: all its ticks
    there) and, a model or a ring, at a brightness of one band (EDGES: the least of each, of DCB's 256, brightest first; under the last it is
    not drawn). A model's is one a band, first to last (its clip goes on meanwhile); an object's is every tick"""
    ticks = sorted(rows); out = []; hang = lambda t: rows[t][1:3]

    def band(t):
        if kind == 'object': return 0
        if not rows[t][0]: return None
        return 0 if kind == 'sprite' else next((n for n, least in enumerate(edges) if rows[t][6] >= least), None)
    a = 0
    while a < len(ticks):
        b = a
        while b + 1 < len(ticks) and hang(ticks[b + 1]) == hang(ticks[a]): b += 1
        runs = []
        for t in ticks[a:b + 1]:
            n = band(t); last = next((r for r in reversed(runs) if r[0] == n), None) if kind == 'model' else runs[-1] if runs else None
            if n is None: continue
            if last and last[0] == n and (t == last[2] + 1 or kind == 'model'): last[2] = t
            else: runs.append([n, t, t])
        out += [(n, t0, t1, ticks[a], ticks[b]) for n, t0, t1 in runs]; a = b + 1
    return out


def events(shot, told, skip=(), edges=(FAINT,), clips=True, banded=('model', 'ring')):
    """TOLD (fxrun.run's events, by way of wg_fx.run or fximpact.events) with each effect object the Take SHOT has started and stopped as the
    game draws it; its `on`, `off` and `start` are left out. SKIP: the effects left as they are told. With more EDGES than one a model or a
    ring that fades is an effect a band, each as bright as the band's ticks are on average: the first keeps its number, what hangs from it too
    (a model whose bones move only where the caller's model_of is this file's: CLIPS). BANDED: the kinds that are"""
    late = next((t - shot.on[i] for t, ev, i, kind, r in told if ev == 'on' and i in shot.on), 0)      # TOLD's clock against the machine's
    made = {}; out = []
    for t, ev, i, kind, r in told:
        if ev == 'create' and kind in KINDS and i in shot.rows and i not in skip: made[i] = (kind, r, t); continue
        if ev in ('on', 'off', 'start') and i in made and kind == made[i][0]: continue
        out.append((t, ev, i, kind, r))
    for i, (kind, r, born) in made.items():
        rows = shot.rows[i]; runs = stretches(rows, kind, edges if kind in banded and (kind == 'ring' or clips or still(shot, i)) else edges[-1:]); bands = sorted({run[0] for run in runs}) or [0]
        for n, band in enumerate(bands):
            mine = [run for run in runs if run[0] == band]; ident = i + 1000 * n; look = r
            if len(bands) > 1:
                lit = [rows[t][6] for _, t0, t1, _, _ in mine for t in range(t0, t1 + 1)]; dim = min(sum(lit) / len(lit) / 256, 1.0)
                if kind == 'model': look = dict(r, brightness=max(int(255 * dim), 1))
                else: look = dict(r, id=-ident - 1, **{c + str(m): int(r.get(c + str(m), 0) * dim) for c in 'rgb' for m in range(3)})
            out.append((born, 'create', ident, kind, look))
            for m, (_, t0, t1, lo, hi) in enumerate(mine):
                regs = dict(look, target=rows[t0][1], source=rows[t0][2], rec=Rec(rows, t0, lo, hi, t1 - t0 + 1))
                out.append((t0 + late, 'start', ident, kind, regs))
                if i in shot.clips: shot.leads.setdefault((shot.clips[i][0], look.get('brightness', 255)), t0 - shot.clips[i][1])
                if kind != 'object' and not (m + 1 < len(mine) and mine[m + 1][1] == t1 + 1): out.append((t1 + 1 + late, 'off', ident, kind, None))
    return sorted(out, key=lambda e: e[0])


def still(shot, i):
    """whether the model effect I's bones never move while the game draws it"""
    return i not in shot.clips or all(frame == shot.clips[i][2][0] for frame in shot.clips[i][2])


def model_of(shot, base):
    """-> wg_fx.model_of's stand-in: BASE's, a model's clip being its bones as SHOT has them, a pose every two ticks from the first one the
    game draws it at (the clip's ease into its first key and its end are the machine's); a bone the clip hides has no size. A model drawn at
    several brightnesses (events' bands) is in the page once, its faces tinted for each"""
    once = {}

    def made(epak, sub, page, k, textures=None, brightness=255):
        if once.get(sub, (None,))[-1] is not page:      # (a build that starts over has a new page) DCB draws a model effect's faces from both sides: here each also wound the other way
            bones, faces, clip = base(epak, sub, page, k, textures, 255); turned = lambda f: dict(f, v=[f['v'][n] for n in (0, 2, 1)], uv=[f['uv'][n] for n in (0, 2, 1)])
            once[sub] = bones, [(g, pal) for f, pal in faces for g in (f, turned(f))], clip, page
        bones, faces, clip, _ = once[sub]
        if brightness < 255: faces = [(dict(f, tint=(128 * brightness // 255,) * 3), pal) for f, pal in faces]
        frames = next((f for ident, _, f in shot.clips.values() if ident == sub), None)
        if not frames: return bones, faces, clip
        pose = lambda row: [(p, turn(r, rot_yxz), s if not hidden else (0, 0, 0)) for p, r, s, hidden in row]
        lead = max(shot.leads.get((sub, brightness), 0), 0)      # the ticks before this brightness
        return bones, faces, [pose(frames[min(2 * j + lead, len(frames) - 1)]) for j in range(len(frames) // 2 + 2)]
    return made
