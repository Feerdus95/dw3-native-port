"""What Digital Card Battle turns to the camera, turned to the camera: for wg_fx.py and fximpact.py, put on them for one build (attack, impact).

DCB draws a ring or a model of flags 1 with no turn but its own about the view's axis (main/gfx/transform.c, constrainRotationAxis: mode 1), and
a ring or a burst of streaks with a place of its own in the ordering table (fixedOtz, effect_prims.c) at that depth whatever is around it: 1 is
over everything. An effect model file has no such thing as a face to the camera, but an attack's camera is the script's own, known tick by tick
(dcbcamera.py), so each such effect is keyed to face it, and one that DCB draws over everything is brought toward the eye along its line of
sight, as much smaller, which looks the same and is in front (one that darkens, abr 2, goes behind the fighter instead: over it, it left
nothing of it to see). Over the Digimon that is hit the camera is the enemy's own, which is not the
script's: the middle one of the fighters' file (460) stands for it. Three discs square to each other (fxparts.crossed) cut through the
fighter and hide it; these don't.
Also here, as DCB's laws say: a ring is as bright as its brightness says (renderRingEffect: colour x brightness / 256), and a trail's colour
is what its registers hold, none where they hold nothing."""
import math, struct
import dcb2dw3 as D, fxlaws, pak, todcbm, wg_fx
from fxpage import put, quad, tim, tinted

NEAR = 0.3      # how far from the eye, of its own distance, goes what DCB draws over everything
FAR = 1.7       # and what it darkens everything with (abr 2): behind the fighter here, which it would leave a shadow of
# the enemy's own first camera at the middle of the fighters' file, in the struck one's space (x, y down, z; its spot the origin, the attacker
# at -z): the eye and what it looks at
STRUCK = ((-4096.0, -2432.0, -6016.0), (0.0, -2304.0, 0.0))
TRAIL = 0.5     # a trail's colour here, of DCB's: it fades from its own to none along its length, and a stretch here is one flat colour
FACED = ('ring', 'model')
VIEW = {}       # the build's: 'now' is the camera of the attack whose effects are being made


def unit(v): n = math.sqrt(sum(c * c for c in v)) or 1.0; return [c / n for c in v]


def cross(a, b): return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def basis(eye, at):
    """-> the turn of what faces a camera at EYE that looks at AT with no roll (the game's): its columns are the view's right, down and forward"""
    f = unit([b - a for a, b in zip(eye, at)]); right = unit(cross([0.0, 1.0, 0.0], f)); down = cross(f, right)
    return [[right[i], down[i], f[i]] for i in range(3)]


def camera(frames, lead=10, ticks=2):
    """FRAMES [(eye, target)], one each TICKS ticks after LEAD (dcbscript's clock) -> view(tick) -> (eye, turn)"""
    def view(tick):
        x = min(max((tick - lead) / ticks, 0.0), len(frames) - 1.0); i = min(int(x), len(frames) - 2) if len(frames) > 1 else 0; u = x - i
        a, b = frames[i], frames[min(i + 1, len(frames) - 1)]
        eye, at = ([p + (q - p) * u for p, q in zip(a[n], b[n])] for n in (0, 1))
        return eye, basis(eye, at)
    return view


def still(size):
    """the enemy's own camera over the Digimon that is hit, in DCB's units of a file SIZE times them"""
    eye, at = ([c / size for c in p] for p in STRUCK)
    return lambda tick: (eye, basis(eye, at))


def seen(kind, r):
    """-> (whether DCB turns the effect to the camera, how far from the eye it goes of its own distance: NEAR for what DCB draws over
    everything, FAR for what it darkens everything with), or None when it is neither turned nor moved"""
    flat = kind in FACED and bool(r.get('flags', 0) & 1); front = kind == 'ring' and r.get('otz', 0) == 1
    return (flat, (FAR if r.get('abr') == 2 else NEAR) if front else 1.0) if flat or front else None


def faced(events, sheet=None):
    """EVENTS (wg_fx.run's) with each showing of an effect DCB turns to the camera a start of its own that knows its tick (R['born']), the
    rings as bright as DCB has them at their brightest, the trails in their own colour, and a scrolling texture's rows no more than its
    sheet has from where it is in video memory (SHEET(id) -> its y there and its rows): wg_fx.scrolls takes the rest from the page's others"""
    out = []; made = {}; on = set()
    for t, ev, i, kind, r in events:
        if ev == 'create':
            made[i] = (kind, r)
            if kind == 'scrollTex' and sheet and r.get('id') is not None:
                top, rows = sheet(r['id']); r.setdefault('texY', top); r['texH'] = max(min(r.get('texH', 0), top + rows - r['texY'] % 256), 0)
            if kind == 'trail':
                for c in 'rgb': r[c + '0'] = int(r.get(c + '0', 0) * TRAIL)
            if kind == 'ring' and 'fade' in r:
                dim = min(fxlaws.peak(r['fade']), 256) / 256
                if r.get('primKind') == 13: r['dim'] = r.get('dim', 1.0) * dim
                else: r.update({c + n: int(r.get(c + n, 0) * dim) for c in 'rgb' for n in '012'})
        if ev == 'on' and i in made and seen(*made[i]):
            if i in on: continue      # on again while it is on: nothing, as in DCB
            on.add(i); ev = 'start'; r = dict(made[i][1], born=t, seen=seen(*made[i]))
        elif ev == 'start' and seen(kind, r): r = dict(r, born=t, seen=seen(kind, r)); on.add(i)
        elif ev == 'off': on.discard(i)
        out.append((t, ev, i, kind, r))
    return out


def spec(base):
    """wg_fx.spec with what state() needs of an effect that faces the camera: its tick, whether it is turned, how far it goes, the bone it hangs from"""
    def made(r):
        s = base(r)
        if 'born' in r:
            par = wg_fx.parent_of(r)
            s['face'] = (r['born'],) + tuple(r['seen']) + (par[1] if par and par[0] == 'body' else None,)
        return s
    return made


def state(base, view, body=None):
    """dcbfx.state for the effects that face the camera VIEW(tick) -> (eye, turn), in DCB's units; BODY(bone, tick): wg_fx.build's"""
    def at(s, t):
        pos, rot, scale = base(s, t)
        if not s.get('face'): return pos, rot, scale
        born, flat, depth, bone = s['face']; tick = born + t + wg_fx.CLIP_AT; eye, turn = view(tick)
        turn = todcbm.mul(turn, D.mat_zyx((0, 0, int(rot[2]) % 4096))) if flat else D.mat_zyx([int(c) % 4096 for c in rot])
        hung = bone is not None and body is not None
        if hung:      # as wg_fx.build's body_keys has the bone: its joint, and the turn its x and z axes make
            m = body(bone, tick); cols = [[m[i][j] for i in range(3)] for j in range(3)]; up = D.mat_zyx(wg_fx.frame_of(cols[0], cols[2]))
            pos = [m[i][3] + sum(up[i][j] * pos[j] for j in range(3)) for i in range(3)]
        pos = [e + (p - e) * depth for e, p in zip(eye, pos)]; scale = [c * depth for c in scale]
        if hung:
            back = [[up[j][i] for j in range(3)] for i in range(3)]; turn = todcbm.mul(back, turn) if flat else turn
            pos = [sum(back[i][j] * (pos[j] - m[j][3]) for j in range(3)) for i in range(3)]
        return pos, list(todcbm.euler_zyx(turn)), [int(round(c)) or (1 if c else 0) for c in scale]
    return at


def sheet_of(epak):
    """-> sheet(id) -> (the y in video memory of the pak's TIM, its rows)"""
    def sheet(sub):
        b = open(epak, 'rb').read(); c = next((c for c in pak.chunks(b) if c[0] == 5 and c[1] == sub), None)
        if c is None: return 0, 0
        t = b[c[2]:c[2] + c[3]]; _, y, _, h = struct.unpack_from('<4H', t, 8 + struct.unpack_from('<I', t, 8)[0] + 4)
        return y % 256, h
    return sheet


def textured_ring(r, pak_path, page, k):
    """wg_fx.textured_ring as DCB draws it (effect_prims.c, renderRingEffect): the whole texture on each of a segment's two quads, the inner
    one and the outer one, shaded from the inner colour to the middle one and from it to the outer one: here each quad in one colour between the mean of its two and the brighter (its dots are what is seen of it)"""
    pals, rows, w = tim(pak_path, r['uploaded'])
    half = [bytes((row[2 * i] & 0x0F) | (row[2 * i + 1] & 0x0F) << 4 for i in range(w // 2)) for row in rows[::2]]      # every other texel: the page is small
    strips = page.__dict__.setdefault('strips', {})
    if r['uploaded'] not in strips: strips[r['uploaded']] = put(page, half)
    u, v = strips[r['uploaded']]; p = page.palette(pals[0]); wide = len(half[0]) * 2 - 1; tall = len(half) - 1
    n = min(max(r.get('count', 12), 3), 85); ri, ro = r.get('innerR', 0), r.get('outerR', 0); zi, zo = r.get('innerZ', 0), r.get('outerZ', 0)
    mid = r.get('r69', 50) / 100; rings = ((ri, zi), (ri + (ro - ri) * mid, zi + (zo - zi) * mid), (ro, zo))
    point = lambda ring, i: [int(round(c * k)) for c in (ring[0] * math.cos(math.tau * i / n), ring[0] * math.sin(math.tau * i / n), ring[1])]
    shade = [[r.get(c + n, 0) for c in 'rgb'] for n in '012']      # inner, middle, outer: a register nothing was put in holds 0
    tints = [tinted([(a + b + 2 * max(a, b)) / 4 for a, b in zip(*pair)], r.get('dim', 1.0)) for pair in zip(shade, shade[1:])]; uv = [[u, v], [u + wide, v], [u, v + tall], [u + wide, v + tall]]
    verts = [point(ring, i) for ring in rings for i in range(n)]; faces = []      # shared between the quads: a bone has 255 at most
    for i in range(n):
        for a in (0, 1):
            fs, _ = quad(None, [list(c) for c in uv], p, tints[a], r.get('abr', 1)); own = [a * n + i, a * n + (i + 1) % n, (a + 1) * n + i, (a + 1) * n + (i + 1) % n]
            for f, pal in fs: f['v'] = [own[x] for x in f['v']]; faces.append((f, pal))
    return [dict(parent=-1, verts=verts, pos=[0, 0, 0])], faces, None
