"""More of Digital Card Battle's effect laws for wg_fx.py and fximpact.py, each read from dcb_decomp and put on them for one build (attack, impact):
  an effect taken off its bone (sug_effect_script.c, SUG_detachEffectToWorld: its live place, turn and size read back into the script's registers,
  the place and where it goes moved to the world through the bone, and the effect started again there);
  how bright one is, tick by tick (effect_object.c, updateEffectBrightness: fadeMode 2 adds its speed a tick from the brightness it is made with,
  a timed one (modes 69-75) fades out when its period is over, mode 63 moves as 70 does and fades once it is there, mode 56 hides at its period);
  streaks with a spin, which are dots on a sphere of that radius and not lines (effect_prims.c, createStreakParticles);
  a sprite sheet's frames that are the same texels at another brightness or another size (sug_sprite.c);
  and, for the page's sake, a texture that several of a pak's models wear goes into it once."""
import functools, hashlib, struct
import dcb2dw3 as D, dcbfx, fxflock, fximpact, fxparts, fxrun, fxsheet, pak, wg_fx
from fxpage import Page, put, quad, shape, tim, tinted, white

FAINT = 40      # an effect under this of DCB's 256 is not drawn: additive, it is next to nothing there, and here it would be drawn whole
WOBBLE = 0.04   # a sheet's frames in a row whose sizes are this near (Z Black Hole's pulsing sprite) are one frame: each is a bone
BORN = 4        # a sprite taken off its bone within these ticks of showing is born in the world instead: no bones for the moment it rides
DOT = 7.0       # half the side of a spinning streak's dot, in DCB's units (DCB's is a pixel)
ROOT = 200      # how high (DCB's units) the struck one's bones are taken to be, which has no skeleton here: where its scripts centre what they hang from nothing
SPACE = [a + '.' + x for a in ('pos', 'pos2', 'rot', 'scale') for x in 'xyz']      # what detaching rewrites in the registers


def level(f, t):
    """DCB's brightness (0-256) T ticks in for F: (the one it is made with, fadeMode, speed, period, whether it fades when the period is over)"""
    b, mode, speed, period, timed = f
    rise = lambda t: max(0, min(256, b + speed * t if mode == 2 else b))
    return max(0, rise(period) - abs(speed) * (t - period)) if timed and t > period else rise(t)


@functools.lru_cache(None)
def peak(f): return max(level(f, t) for t in range((f[3] if f[4] else 256) + 1))


@functools.lru_cache(None)
def gone(f):
    """the tick F is dark for good at"""
    top = peak(f); at = next(t for t in range(1200) if level(f, t) == top)
    return next((t for t in range(at, at + 1200) if level(f, t) <= 0), 10000) if top else 0


def glow(r, t, base=wg_fx.glow):
    """wg_fx.glow by DCB's whole law: the part of its brightest (which a model's tint is) the effect has T ticks in"""
    if 'fade' not in r: return base(r, t)
    top = peak(r['fade'])
    now = level(r['fade'], max(t, 0) + r.get('aged', 0))
    return 0.0 if r.get('faint') or now < FAINT else now / top


def lasts(r, base=wg_fx.lasts): return max(gone(r['fade']) - r.get('aged', 0), 0) if 'fade' in r else base(r)


def lawful(kind, r, struck, flat):
    """a creation's registers R the way wg_fx reads them, with its brightness law (R['fade'], glow)"""
    b, speed, mode = r.get('brightness', 255), r.get('speed', 0), r.get('mode', 0)
    if struck and kind == 'model' and 0 < b < 255 and speed: speed = r['speed'] = speed * b / 256      # fximpact.events' own scaling, undone
    for a in 'xyz':      # nothing is ever no size at all: a bone hidden by its parent's size alone shows on the model's first frames
        if not r.get('scale.' + a) and r.get('scale2.' + a, 0) > 0: r['scale.' + a] = 1
        if not r.get('scale2.' + a) and r.get('scale.' + a, 0) > 0: r['scale2.' + a] = 1
    if struck and (wg_fx.parent_of(r) or ('', 0))[0] == 'body':      # hung from the struck one: over its place
        r['target'] = -1; r['pos.y'] = r.get('pos.y', 0) - ROOT; r['pos2.y'] = r.get('pos2.y', 0) - ROOT
    period = r.get('period', 0); timed = 69 <= mode <= 75 and period > 0
    if mode == 63:      # there, then it fades
        r['mode'] = 70; s = wg_fx.spec(r); to = [float(c) for c in s['pos2']]
        period = r['period'] = next((t for t in range(600) if max(abs(a - b) for a, b in zip(dcbfx.state(s, t)[0], to)) < 0.5), 600); timed = True
    if mode == 56 and period: r['ends'] = period + 1; r['mode'] = 0
    if kind == 'sprite' and r.get('flipX') and r.get('flipY'): r['rot.z'] = r.get('rot.z', 0) + 2048      # mirrored both ways: half a turn
    r['fade'] = (b, r.get('fadeMode', 0), speed, period, timed)
    if peak(r['fade']) < FAINT: r['faint'] = 1
    if kind == 'model':
        r['brightness'] = min(255, peak(r['fade']))
        if r.get('flags', 0) & 1 and flat is not None: flat.add(r.get('id'))
    return r


def laws(events, body=None, struck=False, flat=None):
    """EVENTS (fxrun.run's, the clock already wg_fx's) by the laws above. BODY(bone, tick): wg_fx.build's, for what is taken off a bone;
    STRUCK: they are fximpact.events'; FLAT: a set that gets the models DCB turns to the camera (flags 1)"""
    out = []; cur = {}; swap = {}; lead = wg_fx.CLIP_AT
    for t, ev, i, kind, r in events:
        if r is not None and ev in ('create', 'start', 'detach'):
            for n, (old, new) in list(swap.items()):      # the registers still hold what the last detached effect left in them
                if r.get(n, 0) == old: r[n] = new
                else: del swap[n]
        if ev == 'create': cur[i] = [lawful(kind, r, struck, flat), None]
        elif ev == 'start': cur[i] = [lawful(kind, r, struck, flat), t]
        elif ev == 'on' and i in cur:
            if cur[i][1] is None: cur[i][1] = t
            if cur[i][0].get('ends'): out.append((t + cur[i][0]['ends'], 'off', i, kind, None))
        elif ev == 'detach' and i in cur:
            was, since = cur[i]; age = t - since if since is not None else 0; bone = r.get('target', -1); s = wg_fx.spec(was)
            m = body(bone, (t if age > BORN or kind != 'sprite' else t - age) + lead) if bone >= 0 and body else [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0]]
            pos, rot, scale = dcbfx.state(s, age); world = {}
            for name, v in (('pos', wg_fx.apply(m, pos)), ('pos2', wg_fx.apply(m, s['pos2'])), ('rot', rot), ('scale', scale)):
                world.update({name + '.' + x: int(round(c)) for x, c in zip('xyz', v)})
            swap = {n: (r.get(n, 0), world[n]) for n in SPACE}
            if kind == 'sprite' and age <= BORN and since is not None:      # born where its bone is when it shows
                was.update({n: world[n] for n in SPACE if n[:3] == 'pos'}, target=-1); continue
            r = lawful(kind, dict(r, target=-1, **world), struck, flat)
            if kind == 'sprite': r['aged'] = age      # its brightness and its sheet go on (SUG_tickSpriteEffect)
            cur[i] = [r, t]; ev = 'start'
        out.append((t, ev, i, kind, r))
    return sorted(out, key=lambda e: e[0])


def shared(base, flat=None):
    """wg_fx.model_of, a texture going into the page once however many of the pak's models wear it (X-Scissor Claw's two blades, Z Black Hole's
    discs), and a flat one-piece model that DCB turns to the camera (FLAT) as two planes square to each other, as wg_fx.sprite_frame's"""
    def spots(page):
        seen = []; place = page.place
        def placing(w, h): seen.append(place(w, h)); return seen[-1]
        page.place = placing; return seen

    def model_of(epak, sub, page, k, textures=None, brightness=255):
        b = open(epak, 'rb').read(); c = next(c for c in pak.chunks(b) if c[0] == 5 and c[1] == sub)
        key = hashlib.sha1(b[c[2]:c[2] + c[3]]).digest(); worn = page.__dict__.setdefault('worn', {})
        if key not in worn:
            seen = spots(page)
            try: bones, faces, clip = base(epak, sub, page, k, textures, brightness)
            finally: del page.place
            worn[key] = (sub, seen[0])
        else:
            first, (x, y) = worn[key]; spare = Page(); seen = spots(spare)
            bones, faces, clip = base(epak, sub, spare, k, None, brightness); dx, dy = 2 * (x - seen[0][0]), y - seen[0][1]
            faces = [(dict(f, uv=[[(u + dx) & 0xFF, (v + dy) & 0xFF] for u, v in f['uv']]), page.palette(spare.pals[p])) for f, p in faces]
            if textures is not None and first in textures: textures[sub] = textures[first]
        v = bones[0]['verts']
        if flat and sub in flat and len(bones) == 1 and v and 2 * len(v) < 256 and max(abs(p[2]) for p in v) * 20 < max(max(abs(c) for c in p) for p in v):
            bones = [dict(bones[0], verts=[list(p) for p in v] + [[p[2], p[1], p[0]] for p in v])]
            faces = faces + [(dict(f, v=[x + len(v) for x in f['v']]), p) for f, p in faces]
        return bones, faces, clip
    return model_of


class Frame(tuple): bright = 128      # wg_fx's sprite frame, and the brightness the sheet draws it with


def sprite_sheet(pak_path, page, sub=None, small=0):
    """wg_fx.sprite_sheet for sheets whose frames share their texels: put in the page once, each frame drawn as big (its w and h need not be the
    texels') and as bright as the sheet says"""
    b = open(pak_path, 'rb').read(); c = fxsheet.chunk(b, sub); a = b[c[2]:c[2] + c[3]]
    count = struct.unpack_from('<i', a, 0x14)[0]; sheet_y = struct.unpack_from('<H', a, 0x22)[0]
    pals, rows, _ = tim(pak_path, c[1]); frames = []; at = {}
    for n in range(count):
        dur, u0, u1, v0, v1, w, h, attr, bright, row = struct.unpack_from('<i4B2hh2B', a, 0x24 + 20 * n)
        tw, th = abs(u1 - u0) + 1, abs(v1 - v0) + 1; x = min(u0, u1) // 2; top = min(v0, v1) - sheet_y; key = (x, top, tw, th)
        if key not in at: at[key] = put(page, [line[x:x + (tw + 1) // 2] for line in rows[top:top + th][::1 + small]])
        f = Frame((dur, w, h, attr, fxsheet.corners(*at[key], tw, th >> small, u1 < u0, v1 < v0), page.palette(pals[min(row, len(pals) - 1)])))
        f.bright = bright; last = frames[-1] if frames else None
        if last and (last.bright, last[3:]) == (bright, f[3:]) and (w, h) != last[1:3] and max(abs(w - last.wide) / last.wide, abs(h - last.tall) / last.tall) <= WOBBLE:
            frames[-1] = Frame((last[0] + dur,) + last[1:]); frames[-1].bright, frames[-1].wide, frames[-1].tall = bright, last.wide, last.tall
        else: f.wide, f.tall = w, h; frames.append(f)
    return frames


def sprite_frame(f, k, base=wg_fx.sprite_frame):
    made = base(f, k); dim = getattr(f, 'bright', 128)
    if dim < 128:
        for face, _ in made[1]: face['tint'] = (90 * dim // 128,) * 3
    return made


def streaks(page, r, live, ages, sizes, k, rng, most, base=fxparts.streaks, **more):
    """fxparts.streaks, and the ones with a spin: particle I sits SPIN from the middle, turned as the spread says and I of COUNT of a turn about z
    (its pattern a multiple of 3) or any, and with a length of 1 it is a dot, drifting too slowly to tell. A mesh of dots, two crossed squares
    each, for every 31 of them; the swirl of flags 2 (a segment that turns about its middle) is drawn as plain streaks"""
    if not r.get('spin'): return base(page, r, live, ages, sizes, k, rng, most, **more)
    frames = max(r.get('frames', 1), 1); limit = (r.get('period', 0) + frames - 1) // frames * frames; count = min(r.get('streaks', 0), limit)
    uv, pal = white(page); tint = tinted([(r.get(c + '0', 0) + r.get(c + '1', 0)) / 2 for c in 'rgb'])
    on = [s for s, l in zip(sizes, live) if l]; w = DOT * k * 4096 / max((on[0] * max(on)) ** 0.5 if on else 4096, 1); dots = []
    for i in range(count):
        sx, sy = max(r.get('spreadX', 1), 1), max(r.get('spreadY', 1), 1)
        m = D.mat_zyx((rng.randrange(sy) - sy // 2, rng.randrange(sx) - sx // 2, 4096 * i // count if r.get('pattern', 0) % 3 == 0 else rng.randrange(4096)))
        c = [m[j][1] * r['spin'] * k for j in range(3)]
        for a in (0, 2):      # in the xy plane and in the zy one
            dots.append(quad([[int(round(c[j] + (u if j == a else v if j == 1 else 0))) for j in range(3)] for v in (-w, w) for u in (-w, w)], uv, pal, tint))
    zero = (0, 0, 0); keys = [(zero, zero, (4096, 4096, 4096) if l and 0 <= age < limit else zero) for l, age in zip(live, ages)]; out = []
    for n in range(0, len(dots), 2 * fxflock.HOLD):
        bo, faces, _ = shape(dots[n:n + 2 * fxflock.HOLD]); out.append((keys, bo[0], faces))
    return out


def tables(rig): return dict(BURSTS=getattr(rig, 'BURSTS', {}), FACING=getattr(rig, 'FACING', ()), DROP=getattr(rig, 'DROP', {}), RIBBON=getattr(rig, 'RIBBON', wg_fx.RIBBON))


def attack(rig):
    """-> a maker as wg_fx.build with these laws, and RIG's BURSTS, FACING, DROP (wg_fx's) and MANY (fxflock's) for its scripts"""
    def make(script_pak, sub, epak, out, k, shift, enemy, body, small=None):
        flat = set()
        def run(script_pak, sub): return laws(fxparts.aligned(fxrun.run(script_pak, sub)), body, False, flat)
        with fximpact.swapped(wg_fx, run=run, glow=glow, lasts=lasts, model_of=shared(wg_fx.model_of, flat), sprite_sheet=sprite_sheet, sprite_frame=sprite_frame,
                              **tables(rig)), fximpact.swapped(fxparts, streaks=streaks), fximpact.swapped(fxflock, MANY=getattr(rig, 'MANY', fxflock.MANY)):
            return wg_fx.build(script_pak, sub, epak, out, k, shift, enemy, body, small)
    return make


def impact(rig):
    """-> a maker as fximpact.build with these laws, and RIG's tables"""
    def make(script_pak, sub, epak, out, k=fximpact.SIZE):
        base = fximpact.events
        def events(script_pak, sub, still=None): return laws(base(script_pak, sub, still), None, True)
        own = tables(rig); own.pop('RIBBON')
        with fximpact.swapped(fximpact, events=events, MANY=getattr(rig, 'MANY', fximpact.MANY), **own), fximpact.swapped(fxparts, streaks=streaks), \
             fximpact.swapped(wg_fx, glow=glow, lasts=lasts, model_of=shared(wg_fx.model_of), sprite_sheet=sprite_sheet, sprite_frame=sprite_frame):
            return fximpact.build(script_pak, sub, epak, out, k)
    return make


def makers(rig):
    """-> {DCB effect script: its maker} for dcbattacks.build: RIG's EFFECTS and IMPACTS"""
    return {**{sub: attack(rig) for sub, _, _ in rig.EFFECTS.values()}, **{sub: impact(rig) for sub, _, _ in getattr(rig, 'IMPACTS', {}).values()}}
