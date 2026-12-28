"""A Digital Card Battle attack's effects as one DW3 effect model file: one piece for each effect its script creates (models and rings),
keyed tick by tick with DCB's own motion law (dcb_decomp effect_object.c) from the script's registers (fxrun.py). One file holds them all, so
DW3's limit of effect models at once doesn't bite; their textures share its one page. Screen fades become the script's white flashes.
Everything is read from the player's own disc."""
import math, os, random, struct, sys
import dcb2dw3 as D, todcbm, dcbfx, fxrun, pak      # (DCB's light is not carried over)
import fxsheet, fxflock
import fxparts
import fxflip

CLIP_AT = 10 - 1        # script tick = DCB tick + the motion's blend - the script's own wait before its clip
FLIGHT = 33             # ticks a thrown effect takes to the enemy (DCB's own to its 5000 units at 150)
MOVING = (1, 11, 12, 13, 70)
RING_N = 16
# Terra Force's ball (script 1105), bigger and quicker than DCB's: ours is seen from farther than it looks in DW3's own
BALL, RING, SWIRLS = 0, 10, (20, 21)      # its effects
HOLD, RISE, THROW, LIFT = 1.3, 10, 2.0, 1500      # held size over DCB's, ticks to fill, times it grows as it flies, raised (ours) off the head
DIM = {(1106, 'model'): 0.55, (1106, 'ring'): 0.3}      # the tornado's layers add up to solid white seen from below (DCB never looks from there)
DROP = {1106: (100,)}   # effects left out: Great Tornado's burst of lines only ever peeks into a corner of DW3's framing
BURSTS = {507: 36}      # scripts whose streaks follow DCB's own law (fxparts.streaks): the most lines one of their effects draws
FACING = (507,)         # scripts whose camera-facing rings (flags 1) are crossed discs (fxparts.crossed)


def mesh_archive(bone):      # as dw2todw3.mesh_archive, unlit; a face's 'tint' is its colour (128 as drawn)
    v = bone['verts']
    vb = struct.pack('<h4x', len(v)) + b''.join(struct.pack('<3h', *p) for p in v); nb = struct.pack('<h4x', 0)
    groups = {}
    for f in bone['faces']: groups.setdefault((len(f['v']) == 4, f['abr'] + 1 if f['blend'] else 0, f['clut'], f.get('tint', (128, 128, 128))), []).append(f)      # 0 opaque, else the PSX mode + 1
    cmd = bytearray()
    for (quad, semi, clut, tint), fs in sorted(groups.items()):
        cmd += bytes([0xD0, 0x80 | (1 if quad else 0), 0x91, 0xC0, 0xE0 | semi, 0x02, *tint, 0xA0, 0xB0, 0x01, 0, 0, 0, (clut & 63) * 16, clut >> 6, 0])
        for f in fs:
            cmd += bytes([0]) + bytes(f['v'])
            for u, w in f['uv']: cmd += bytes([u, w])
    cmd.append(0xFF)
    return D.archive([vb, nb, bytes(cmd)], 6)


class Page:
    """the file's one texture page: 256 wide, 4 bits, rows of pieces side by side, then the 16 palettes"""
    def __init__(s): s.rows = [bytearray(128) for _ in range(252)]; s.pals = []; s.x = s.y = s.h = 0
    def place(s, w, h):      # w in bytes (two texels each)
        if s.x + w > 128: s.x = 0; s.y += s.h; s.h = 0
        at = (s.x, s.y); s.x += w; s.h = max(s.h, h); assert s.y + h <= 252, 'the texture page is full'
        return at
    def palette(s, colours):
        if colours not in s.pals: s.pals.append(colours); assert len(s.pals) <= 16
        return s.pals.index(colours)
    def image(s):
        h = s.y + s.h; pr = [bytearray(128) for _ in range(4)]
        for r, p in enumerate(s.pals): pr[r // 4][(r % 4) * 32:(r % 4) * 32 + 32] = p
        return b''.join(s.rows[:h] + pr), h


def model_of(epak, sub, page, k, textures=None, brightness=255):
    """the E pak's model SUB with its texture moved into the page -> (bones (verts K times), [(face, palette)], its animation or None)"""
    orig = D.chunks
    D.chunks = lambda b: [c for c in orig(b) if c[1] == sub]
    try: model, image, clips, _ = D.load_dcb(epak, None, {})
    finally: D.chunks = orig
    b = open(epak, 'rb').read(); c = next(c for c in orig(b) if c[0] == 5 and c[1] == sub); t = b[c[2]:c[2] + c[3]]
    ix, iy, iw, ih = struct.unpack_from('<4H', t, 8 + struct.unpack_from('<I', t, 8)[0] + 4)
    iy %= 256; half = 2 if ih > 100 else 1      # a tall texture at half its height: the page is small
    xoff, yoff = page.place(iw * 2, ih // half); ox = (ix % 64) * 2
    if textures is not None: textures[sub] = (xoff // 2, yoff, half, iy)
    for y in range(ih // half): page.rows[yoff + y][xoff:xoff + iw * 2] = image[128 * y * half + ox:128 * y * half + ox + iw * 2]
    pals = image[128 * ih:]; moved = {}
    def clut(old):
        if old not in moved:
            r = ((old >> 6) - ih) * 4 + (old & 3); moved[old] = page.palette(bytes(pals[128 * (r // 4) + 32 * (r % 4):][:32]))
        return moved[old]
    faces = []
    for n, bo in enumerate(model['bones']):
        for f in bo['faces']:
            f['bone'] = n
            if brightness < 255: f['tint'] = (128 * brightness // 255,) * 3      # DCB darkens the model's palette
            f['uv'] = [[(u + (xoff - ox) * 2) & 0xFF, (((v - iy) & 0xFF) // half + yoff) & 0xFF] for u, v in f['uv']]; faces.append((f, clut(f['clut'])))
    for bo in model['bones']:
        bo['verts'] = [[int(round(c * k)) for c in v] for v in bo['verts']]; bo['pos'] = [int(round(c * k)) for c in bo['pos']]
    return model['bones'], faces, clips.get(sub)


def ring_of(r, page, k):
    """DCB's untextured ring (primKind 9): inner, middle and outer colours, as a strip of the page shaded by its own palette"""
    cols = [(r.get('r%d' % i, 0), r.get('g%d' % i, 0), r.get('b%d' % i, 0)) for i in range(3)]
    mix = lambda a, b, u: tuple(x + (y - x) * u for x, y in zip(a, b))
    pal = b''.join(struct.pack('<H', 0x8000 | sum((max(0, min(255, int(c))) >> 3) << (5 * n) for n, c in enumerate(mix(cols[0], cols[1], i / 8) if i < 8 else mix(cols[1], cols[2], (i - 8) / 7)))) for i in range(16))
    xoff, yoff = page.place(8, 1); page.rows[yoff][xoff:xoff + 8] = bytes((2 * i) | (2 * i + 1) << 4 for i in range(8))
    n = page.palette(pal); u = lambda i: [xoff * 2 + i, yoff]
    outer = r.get('outerR', 0); mid = r.get('innerR', 0) + (outer - r.get('innerR', 0)) * r.get('r69', 50) / 100
    zi, zo = r.get('innerZ', 0), r.get('outerZ', 0)
    point = lambda rad, z, i: [int(round(c * k)) for c in (rad * math.cos(math.tau * i / RING_N), rad * math.sin(math.tau * i / RING_N), z)]
    verts = [[0, 0, int(zi * k)]] + [point(mid, (zi + zo) / 2, i) for i in range(RING_N)] + [point(outer, zo, i) for i in range(RING_N)]
    faces = []
    for i in range(RING_N):
        j = (i + 1) % RING_N; a, b, c, d = 1 + i, 1 + j, 1 + RING_N + i, 1 + RING_N + j
        for tri, uv in (((0, a, b), (0, 8, 8)), ((a, c, b), (8, 15, 8)), ((b, c, d), (8, 15, 15))):
            for o in ((0, 1, 2), (0, 2, 1)):      # seen from both sides
                faces.append((dict(v=[tri[x] for x in o], uv=[u(uv[x]) for x in o], blend=bool(r.get('semiTrans')), abr=r.get('abr', 0), bone=0), n))
    return [dict(parent=-1, verts=verts, pos=[0, 0, 0])], faces, None


def tim(pak_path, sub):
    """the pak's TIM SUB, 4 bits -> (palettes, pixel rows, bytes a row)"""
    b = open(pak_path, 'rb').read(); c = next(c for c in pak.chunks(b) if c[0] == 5 and c[1] == sub); t = b[c[2]:c[2] + c[3]]
    cl, _, _, cw, ch = struct.unpack_from('<I4H', t, 8); iw, ih = struct.unpack_from('<2H', t, 8 + cl + 8); at = 8 + cl + 12
    return [t[20 + 2 * cw * r:20 + 2 * cw * r + 32] for r in range(ch)], [t[at + 2 * iw * y:at + 2 * iw * (y + 1)] for y in range(ih)], 2 * iw


def put(page, rows):
    """4-bit pixel rows (a list of equal byte strings) into the page -> (u, v) of their top left"""
    w = len(rows[0]); x, y = page.place(w, len(rows))
    for n, row in enumerate(rows): page.rows[y + n][x:x + w] = row
    return x * 2, y


def white(page):
    """a white palette over a solid texel block, for what DCB draws untextured: its colour is the face's tint"""
    if not hasattr(page, 'solid'):
        u, v = put(page, [b'\x11' * 2] * 4); page.solid = ([[u + 1, v + 1]] * 4, page.palette(struct.pack('<2H', 0, 0xFFFF) + bytes(28)))
    return page.solid


def quad(corners, uv, pal, tint, abr=1):
    """a quad seen from both sides (the game culls one of them), corners in strip order"""
    return [(dict(v=[0, 1, 2, 3], uv=uv, blend=True, abr=abr, tint=tint, bone=0), pal), (dict(v=[1, 0, 3, 2], uv=[uv[1], uv[0], uv[3], uv[2]], blend=True, abr=abr, tint=tint, bone=0), pal)], corners


def shape(faces_verts):
    """[(faces, corners)] as one bone"""
    verts = []; faces = []
    for fs, corners in faces_verts:
        o = len(verts); verts += corners
        for f, p in fs: f['v'] = [o + x for x in f['v']]; faces.append((f, p))
    return [dict(parent=-1, verts=verts, pos=[0, 0, 0])], faces, None


def tinted(rgb, a=1.0): return tuple(max(0, min(255, int(c * a / 2))) for c in rgb)


def textured_ring(r, pak_path, page, k):
    pals, rows, w = tim(pak_path, r['uploaded'])
    half = [bytes((row[2 * i] & 0x0F) | (row[2 * i + 1] & 0x0F) << 4 for i in range(w // 2)) for row in rows[::2]]      # every other texel: the page is small
    if not hasattr(page, 'strip'): page.strip = put(page, half)
    u, v = page.strip; p = page.palette(pals[0]); wide = len(half[0]) * 2 - 1; tall = len(half) - 1
    n = max(r.get('count', 12), 3); ri, ro = r.get('innerR', 0), r.get('outerR', 0); zi, zo = r.get('innerZ', 0), r.get('outerZ', 0)
    point = lambda rad, z, i: [int(round(c * k)) for c in (rad * math.cos(math.tau * i / n), rad * math.sin(math.tau * i / n), z)]
    tint = tinted((r.get('r1', 255), r.get('g1', 255), r.get('b1', 255)), r.get('dim', 1.0))
    return shape([quad([point(ri, zi, i), point(ri, zi, i + 1), point(ro, zo, i), point(ro, zo, i + 1)],
                       [[u + wide * i // n, v], [u + wide * (i + 1) // n, v], [u + wide * i // n, v + tall], [u + wide * (i + 1) // n, v + tall]], p, tint, r.get('abr', 1)) for i in range(n)])


def sprite_sheet(pak_path, page, sub=None, small=0):
    """the pak's sprite SUB, else its first (chunk 3, its TIM of the same number) -> [(ticks, width, height, (faces, verts) builder)] per frame;
    SMALL: with every other row of its texture"""
    b = open(pak_path, 'rb').read(); c = fxsheet.chunk(b, sub); a = b[c[2]:c[2] + c[3]]
    count = struct.unpack_from('<i', a, 0x14)[0]; sheet_y = struct.unpack_from('<H', a, 0x22)[0]
    pals, rows, _ = tim(pak_path, c[1]); frames = []
    for n in range(count):
        dur, u0, u1, v0, v1, w, h, attr, _, row = struct.unpack_from('<i4B2hh2B', a, 0x24 + 20 * n)
        bw = (w + 1) // 2; x = (min(u0, u1) // 2); top = min(v0, v1) - sheet_y
        u, v = put(page, [line[x:x + bw] for line in rows[top:top + h][::1 + small]]); p = page.palette(pals[min(row, len(pals) - 1)])
        frames.append((dur, w, h, attr, fxsheet.corners(u, v, w, h >> small, u1 < u0, v1 < v0), p))
    return frames


def sprite_frame(f, k):
    """DCB's camera-facing sprite (4 units a texel) as two crossed planes"""
    dur, w, h, attr, uv, p = f; x, y = 2 * w * k, 2 * h * k
    a = [[int(c) for c in v] for v in ((-x, -y, 0), (x, -y, 0), (-x, y, 0), (x, y, 0))]; b = [[v[2], v[1], v[0]] for v in a]
    return shape([quad(a, uv, p, (90, 90, 90), max(attr, 0) & 3), quad(b, uv, p, (90, 90, 90), max(attr, 0) & 3)])


def spec(r):
    v = lambda n: tuple(r.get(n + '.' + a, 0) for a in 'xyz')
    mode = r.get('mode', 0)
    return dict(mode=70 if mode in MOVING and r.get('moveSpeed') else 0, pos=v('pos'), pos2=v('pos2'), speed=r.get('moveSpeed', 0), acc=r.get('moveAccel', 0),
                rot=v('rot'), rot2=v('rot2'), rotacc=v('rotAcc'), scale=v('scale'), scale2=v('scale2'), step=v('scStep'))


def glow(r, t):
    """how bright the effect is T ticks in: DCB fades a timed one (modes 69-75) out after its period"""
    if not (69 <= r.get('mode', 0) <= 75 and r.get('period')): return 1.0
    return max(0.0, 1.0 - max(t - r['period'], 0) * max(abs(r.get('speed', 0)), 1) / 256)


def lasts(r):
    """ticks a timed effect shows"""
    return r['period'] + 256 // max(abs(r.get('speed', 0)), 1) if 69 <= r.get('mode', 0) <= 75 and r.get('period') else 10000


def instances(events):
    """-> [phase: a live effect started again is a new one] and the DCB tick the attack ends"""
    made = {}; out = []; end = 0
    for t, ev, i, kind, r in events:
        if ev == 'create': made[i] = (kind, r)
        elif ev == 'on' and i in made and not any(p['id'] == i and p['end'] is None and p.get('on') for p in out):      # on again while it is on: nothing, as in DCB
            out.append(dict(id=i, kind=made[i][0], regs=made[i][1], start=t, end=None, on=1))
        elif ev in ('start', 'off'):
            for p in out:
                if p['id'] == i and p['end'] is None: p['end'] = t
            if ev == 'start': out.append(dict(id=i, kind=kind, regs=r, start=t, end=None))
        elif ev == 'anim' and i == 0: end = t      # back to the idle: the attack is over
    for p in out: p['end'] = min(p['end'] or end, end); p['made'] = made[p['id']][1]
    return out, end


def run(script_pak, sub): return fxparts.aligned(fxrun.run(script_pak, sub))      # fxrun.run's, the clip's start where CLIP_AT counts from


def duration(script_pak, sub): return instances(run(script_pak, sub))[1] + CLIP_AT


def tune(phases, k):
    """Terra Force's ball: full almost at once, bigger, clear of the head, and growing while it is thrown"""
    for p in phases:
        r = p['regs']
        if p['id'] in (BALL, RING) + SWIRLS and r.get('target', 0) < 0: r['pos.y'] -= round(LIFT / k); r['pos2.y'] -= round(LIFT / k)
        if p['id'] not in (BALL, RING): continue
        thrown = r.get('pos2.z', 0) <= -3000
        for a in 'xyz':
            r['scale.' + a] = int(r['scale.' + a] * (HOLD if thrown or p['id'] == RING else 1))
            r['scale2.' + a] = int(r['scale.' + a] * THROW) if thrown else int(r['scale2.' + a] * HOLD)
            r['scStep.' + a] = (r['scale2.' + a] - r['scale.' + a]) // (FLIGHT if thrown else RISE) + 1


def thrown_at(from0, enemy, u):
    """where a thrown effect is U of the way: forward early and down late, so a big one passes over the fighter's head"""
    way = (u, u * u, 1 - (1 - u) ** 1.5)
    return [a + (b - a) * w for a, b, w in zip(from0, enemy, way)]


def parent_of(r):
    """what the effect hangs from: nothing, another effect ('slot'), or a bone of the fighter ('body')"""
    target = r.get('target', 0); source = r.get('source', 0)
    if target < 0: return None
    if source == -1: return 'slot', target
    if source < -1: return 'slot', -source - 2
    return 'body', target


def apply(m, p): return [sum(m[i][j] * p[j] for j in range(3)) + m[i][3] for i in range(3)]


def frame_of(x, z):
    """the turn whose x axis is along X and z axis along Z (made square to x)"""
    unit = lambda v: [c / (math.sqrt(sum(d * d for d in v)) or 1.0) for c in v]
    x = unit(x); d = sum(a * b for a, b in zip(x, z)); z = unit([b - d * a for a, b in zip(x, z)])
    y = [z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0]]
    return todcbm.euler_zyx([[x[i], y[i], z[i]] for i in range(3)])


def build(script_pak, sub, epak, out, k, shift, enemy, body, small=None):
    """-> dict(flashes [(tick, frames)], thrown (tick it leaves, tick it lands), ...) and writes OUT. K, SHIFT: the body's (wg_dcb.py); ENEMY: where a
    thrown effect lands, in the fighter's own space; BODY(bone, tick) -> the fighter's DCB bone as a 4x4 in DCB's space. SMALL: 1 for sprites of
    half the rows, None for that only when the page is full otherwise"""
    if small is None: return fxsheet.fit(lambda small: build(script_pak, sub, epak, out, k, shift, enemy, body, small))
    phases, end = instances(run(script_pak, sub)); ticks = end + CLIP_AT
    if sub == 1105: tune(phases, k)
    page = Page(); shapes = {}; flashes = []; thrown = []; bones = []      # a bone: (parent, [(pos, rot, scale) a tick], shape bone, faces)
    rng = random.Random(sub); zero = (0, 0, 0); one = (4096, 4096, 4096); none = dict(verts=[[0, 0, 0]] * 3)
    clamp = lambda p: tuple(int(round(max(-32000, min(32000, c)))) for c in p)
    turn = lambda r: tuple(int(c) % 4096 for c in r)

    def add(parent, keys, mesh=none, faces=()):
        bones.append((parent, keys, mesh, list(faces))); return len(bones)      # -> its number as a parent

    def get(key, make):
        if key not in shapes: shapes[key] = make()
        return shapes[key]

    def body_keys(bone):
        out = []
        for t in range(ticks + 1):
            m = body(bone, t)
            cols = [[m[i][j] for i in range(3)] for j in range(3)]
            out.append((clamp([k * m[i][3] + shift[i] for i in range(3)]), turn(frame_of(cols[0], cols[2])), one))
        return out

    slots = {}; trails = []; textures = {}
    for p in phases:
        if p['kind'] == 'fadeRect': flashes.append((p['start'] + CLIP_AT, max(4, 255 // max(p['regs'].get('rate', 16), 1) // 4))); continue
        if p['kind'] in ('scrollTex', 'lightMotion'): continue
        slots.setdefault((p['id'], parent_of(p['regs'])), []).append(p)
    # an effect others hang from but that never shows (DCB's 'object') still needs its motion
    anchors = {}; bodies = {}

    def state(ps, t, root):
        """the transform at tick T of an effect whose phases are PS, and the phase that shows it (or None)"""
        p = next((q for q in reversed(ps) if q['start'] + CLIP_AT <= t), ps[0]); r = p['regs']; s = spec(r); a = p['start'] + CLIP_AT
        pp, rr, sc = dcbfx.state(s, max(t - a, 0))
        pos = [k * pp[x] + (shift[x] if root else 0) for x in range(3)]
        if root and s['mode'] == 70 and s['pos2'][2] <= -3000:      # thrown at the enemy: ours stands farther than DCB's
            from0 = [k * s['pos'][x] + shift[x] for x in range(3)]; u = min(max(t - a, 0) / FLIGHT, 1.0)
            pos = thrown_at(from0, enemy, u); thrown.append((a, a + FLIGHT))
        showing = p if a <= t < p['end'] + CLIP_AT and glow(r, t - a) > 0 else None
        return (clamp(pos), turn(rr), tuple(sc)), showing, t - a

    def anchor(ident):
        """the bone carrying effect IDENT's motion (made on demand, its parent first)"""
        if ident not in anchors:
            key = next((key for key in slots if key[0] == ident), None)
            if key is None: return 0
            anchors[key[0]] = make_anchor(key)
        return anchors[ident]

    def make_anchor(key):
        ident, par = key; up = 0
        if par and par[0] == 'slot': up = anchor(par[1])
        elif par:
            if par[1] not in bodies: bodies[par[1]] = add(0, body_keys(par[1]))
            up = bodies[par[1]]
        return add(up, [state(slots[key], t, par is None)[0] for t in range(ticks + 1)])

    def under(par):
        """the bone what hangs from PAR goes under (as make_anchor's own)"""
        if par and par[0] == 'slot': return anchor(par[1])
        if par and par[1] not in bodies: bodies[par[1]] = add(0, body_keys(par[1]))
        return bodies[par[1]] if par else 0

    # one effect set for those that look alike and never show at once (a string of rings, the sparks of a later wave)
    hung = {par[1] for _, par in slots if par and par[0] == 'slot'}
    def window(ps): return ps[0]['start'], max(min(p['end'], p['start'] + lasts(p['regs'])) for p in ps)
    pool = []
    for key in sorted((key for key in slots if key[0] not in hung and slots[key][0]['kind'] in ('ring', 'sprite')), key=lambda key: slots[key][0]['start']):
        look = slots[key][0]['kind'], slots[key][0]['made'].get('id'), key[1]
        free = next((other for l, other in pool if l == look and window(slots[other])[1] <= slots[key][0]['start']), None)
        if free: slots[free] += slots.pop(key)
        else: pool.append((look, key))
    flock = {}; many = sum(ps[0]['kind'] == 'sprite' for ps in slots.values()) > fxflock.MANY
    for key, ps in slots.items():
        if key[0] in DROP.get(sub, ()): continue
        ident, par = key; kind = ps[0]['kind']; r = ps[0]['made']
        if (sub, kind) in DIM: r = dict(r, brightness=int(r.get('brightness', 255) * DIM[sub, kind]), dim=DIM[sub, kind])
        states = [state(ps, t, par is None) for t in range(ticks + 1)]
        if kind == 'trail':
            trails.append((r, par, states)); continue
        if kind == 'sprite' and many:      # too many for a bone a frame each: fxflock draws them
            frames = get(('sheet', r.get('id')), lambda: sprite_sheet(epak, page, r.get('id'), small))
            flock.setdefault(par, []).append((r, states, frames, get(('loop', r.get('id')), lambda: fxsheet.loop(epak, r.get('id'))))); continue
        if kind not in ('model', 'ring', 'sprite', 'streaks'): continue
        a = make_anchor(key); anchors.setdefault(ident, a)
        vis = [s[1] is not None for s in states]
        if kind == 'streaks' and sub in BURSTS:
            on = [any(p['start'] + CLIP_AT <= t < p['end'] + CLIP_AT for p in ps) for t in range(ticks + 1)]
            for keys, mesh, faces in fxparts.streaks(page, r, on, [s[2] for s in states], [s[0][2][0] for s in states], k, rng, BURSTS[sub]): add(a, keys, mesh, faces)
            continue
        if kind == 'streaks':
            u, pal = white(page); tint = tinted((r.get('r1', 255), r.get('g1', 255), r.get('b1', 255)))
            thick, long = 2 * k, max(r.get('length', 20), 4) * 6 * k
            line = shape([quad([[int(c) for c in v] for v in ((-thick, 0, 0), (thick, 0, 0), (-thick, 0, long), (thick, 0, long))], u, pal, tint)])
            for n in range(min(r.get('streaks', 12), 14)):
                way = (rng.randrange(max(r.get('spreadX', 4096), 1)), rng.randrange(max(r.get('spreadY', 4096), 1)), 0); speed = rng.randrange(max(r.get('speedRng', 30), 1)) + 20
                period = max(r.get('frames', 10), 2); m = D.mat_zyx(way)
                add(a, [(clamp([m[i][2] * speed * ((t + n) % period) * 3 * k for i in range(3)]), way, one if vis[t] else zero) for t in range(ticks + 1)], line[0][0], line[1])
            continue
        if kind == 'sprite':
            frames = get(('sheet', r.get('id')), lambda: sprite_sheet(epak, page, r.get('id'), small)); at = 0
            again = get(('loop', r.get('id')), lambda: fxsheet.loop(epak, r.get('id'))); runs = [f[0] for f in frames]
            for n, f in enumerate(frames):
                bo, faces, _ = get(('sprite', r.get('id'), n), lambda: sprite_frame(f, k))
                keys = []
                for t in range(ticks + 1):
                    _, p, age = states[t]; g = glow(r, age) if p else 0
                    on = p is not None and at <= fxsheet.wrap(age, runs, again) < at + f[0]
                    keys.append((zero, zero, tuple(int(4096 * g) for _ in range(3)) if on else zero))
                add(a, keys, bo[0], faces); at += f[0]
            continue
        if kind == 'ring':
            look = tuple(r.get(n, 0) for n in ('primKind', 'count', 'innerR', 'outerR', 'innerZ', 'outerZ', 'r0', 'g0', 'b0', 'r1', 'g1', 'b1', 'r2', 'g2', 'b2'))
            model, faces, clip = get(('ring', look), lambda: (textured_ring if r.get('primKind') == 13 else ring_of)(*((r, epak) if r.get('primKind') == 13 else (r,)), page, k))
            if sub in FACING and r.get('flags', 0) & 1 and r.get('primKind') != 13: model, faces, clip = get(('facing', look), lambda: fxparts.crossed(model, faces))
        else: model, faces, clip = get(('model', r['id'], r.get('brightness', 255)), lambda: model_of(epak, r['id'], page, k, textures, r.get('brightness', 255)))
        if kind == 'model' and r.get('mTexAnim', -1) >= 0: fxflip.strip(epak, r['id'], page, faces, textures, tim)      # its texture plays frames
        base = len(bones)
        for n, bo in enumerate(model):
            keys = []
            for t in range(ticks + 1):      # the effect's own motion and scale are its anchor's
                if clip:
                    pos, rot, scl = clip[max(states[t][2], 0) // 2 % len(clip)][n]
                    pos = clamp([k * c for c in pos]); rot = turn(rot)
                else: pos, rot, scl = tuple(bo['pos']), zero, one      # the effect's own scale is its anchor's
                if bo['parent'] < 0: scl = scl if vis[t] else zero
                keys.append((pos, rot, tuple(int(c) for c in scl)))
            add(a if bo['parent'] < 0 else base + bo['parent'] + 1, keys, bo, [(f, pal) for f, pal in faces if f['bone'] == n])

    ribbons(trails, ticks, k, shift, body, add, page)
    fxflock.build(flock, ticks, add, under, glow, lambda f: sprite_frame(f, k))
    image, rows = page.image()
    entries = [D.archive([struct.pack('<4h', 0, ticks, 0, ticks) + struct.pack('<4h', 1, 0, -1, 0) + struct.pack('<4h', 0x7FFF, 0, 0, 0)])]
    keys_at = []; meshes_at = []
    for parent, keys, mesh, faces in bones:
        pos, rot, scl = ([key[x] for key in keys] for x in range(3))
        un = [D.unwrap([q[ax] for q in rot]) for ax in range(3)]
        tracks = [D.track([(t, v, 0) for t, v in enumerate(series)], tol) for series, tol in
                  ((pos, D.TOL_POS), ([tuple(un[ax][t] for ax in range(3)) for t in range(ticks + 1)], D.TOL_ROT), (scl, D.TOL_SCALE))]
        keys_at.append(len(entries)); entries.append(D.keys_archive(*tracks))
    for parent, keys, mesh, faces in bones:
        meshes_at.append(len(entries))
        entries.append(mesh_archive(dict(verts=mesh['verts'], faces=[dict(f, clut=((rows + pal // 4) << 6) | (pal % 4)) for f, pal in faces])))
    tex = len(entries); entries.append(D.tim_archive(image))
    events = run(script_pak, sub)
    entries.append(scrolls(events, ticks, textures))
    bl = struct.pack('<II', tex, len(bones))
    for n, (parent, _, _, _) in enumerate(bones): bl += struct.pack('<III', parent, meshes_at[n], keys_at[n])
    entries.append(bl)
    data = D.archive(entries); open(out, 'wb').write(data)
    return dict(size=len(data), bones=len(bones), rows=rows, palettes=len(page.pals), flashes=flashes, thrown=thrown[0] if thrown else None, ticks=ticks,
                sounds=[(t + CLIP_AT, i) for t, ev, i, _, _ in events if ev == 'sound'], voices=fxparts.voices(events, CLIP_AT))


def blade(page):
    """a ribbon's cross section: dark at one edge (additive: nothing there), brightest near the other, so it reads as a light and not a card"""
    if not hasattr(page, 'edge'):
        u, v = put(page, [bytes((2 * i) | (2 * i + 1) << 4 for i in range(8))] * 2)
        level = lambda i: (i / 12) ** 2 if i <= 12 else (15 - i) / 4
        pal = page.palette(b''.join(struct.pack('<H', 0x8000 | int(31 * level(i)) * 0x421) for i in range(16)))
        page.edge = ([[u, v], [u + 15, v], [u, v], [u + 15, v]], pal)
    return page.edge


def ribbons(trails, ticks, k, shift, body, add, page):
    """DCB's ribbons behind the bones: the two edges of an effect hung from one, the last COUNT ticks of them kept. Here each stretch of STEP ticks
    is a still quad with its four corners exactly there, shown while DCB would keep it: the trails born at one tick share a bone"""
    step = 2; u, pal = blade(page); born = {}
    for r, par, states in trails:
        if not par or par[0] != 'body': continue
        edge = [r.get('r90', 0), r.get('r91', 50)]; hist = []
        for t in range(ticks + 1):
            m = body(par[1], t); pos, rot, _ = states[t][0]; local = D.mat_zyx(rot)
            hist.append([[int(round(max(-32000, min(32000, k * c + shift[i])))) for i, c in enumerate(apply(m, [local[i][0] * e + pos[i] / k for i in range(3)]))] for e in edge])
        tint = tinted((r.get('r0', 255), r.get('g0', 255), r.get('b0', 255))); keep = max(r.get('count', 8), 2 * step)
        for t in range(step, ticks + 1, step):
            if states[t][1] is None or states[t - step][1] is None or glow(r, states[t][2]) <= 0 or hist[t] == hist[t - step]: continue
            born.setdefault((t, keep), []).append(quad([hist[t - step][0], hist[t - step][1], hist[t][0], hist[t][1]], u, pal, tint))
    for (t, keep), quads in sorted(born.items()):
        bo, faces, _ = shape(quads)
        add(0, [((0, 0, 0), (0, 0, 0), (4096, 4096, 4096) if t <= now < t + keep else (0, 0, 0)) for now in range(ticks + 1)], bo[0], faces)


def scrolls(events, ticks, at):
    """DCB's scrolling textures (SUG_scrollTexture) as the file's own table: b'SCRL', a count, then a row each of x, y, w, h (halfwords and rows of
    the effect's image), dx, dy, period and the ticks it starts and stops at. AT: model id -> where its texture went in the page"""
    made = {}; rows = {}
    for t, ev, i, kind, r in events:
        if ev == 'create' and kind == 'scrollTex': made[i] = r
        elif ev == 'on' and i in made:
            r = made[i]
            if r.get('id') not in at or not r.get('rate'): continue
            x, y, half, iy = at[r['id']]; w, h = r.get('texW', 0) // 4, r.get('texH', 0) // half
            mode = r.get('variant', 0); speed = r['rate']
            dx, dy = (0, int(speed / half) or (1 if speed > 0 else -1)) if mode & 1 else (speed, 0)
            key = (x + r.get('texX', 0) % 64, y + max(r.get('texY', 128) % 256 - iy, 0) // half, w, h)
            rows.setdefault(key, key + (dx, dy, max(mode // 2 * 2, 1), t + CLIP_AT, ticks))
    fxflip.rolls(events, ticks, at, rows, CLIP_AT)
    return b'SCRL' + struct.pack('<I', len(rows)) + b''.join(struct.pack('<9h', *row) for row in rows.values())
