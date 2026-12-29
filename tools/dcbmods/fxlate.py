"""More of Digital Card Battle's effect laws for wg_fx.py and fximpact.py, put on them for a build only (as fximpact.py does its own), for the
scripts that need them (Imperialdramon's). Each is read from dcb_decomp:
 - modes 91 and up wait wavePhase ticks out of sight, then run as the mode less 100 (effect_object.c: tickEffectStartDelay, restartEffectMotion);
 - modes 2, 14-16, 32-34, 51, 58, 64, 71, 77 and 84 are the line with a hop on y, -speed * t + speed * t^2 / 56 (updateEffectArcMotion);
 - mode 83 moves as 70 and, its period over, stays where and as it is while it fades (tickEffectMotion);
 - a moving effect goes on past pos2 (updateEffectLinearMotion has no end: only modes 12 and 76-81 stop there), and moves with an acceleration
   and no speed too;
 - mode 56 hides the effect when its period is over (fximpact.py does 57's);
 - fadeMode 2 with a speed over 0 brightens the effect from the brightness it is made with (updateEffectBrightness): one made dark fades in;
 - a sprite sheet's frame of no width shows nothing (sug_sprite.c draws its w x h);
 - a ring has COUNT sides, its first corner on +y (effect_prims.c: buildRingEffectMesh);
 - a screen fade goes from (r0, g0, b0) to (r1, g1, b1) (sug_fade_rect.c): its flash takes the brighter of the two for its colour. One that
   goes to the brighter stays there until the script is over (Mega Fire's white, which the hit's own takes over), unless its variant is 1,
   which comes back (the yellow over Eternal Zeal's hit); two alike at a tick add up, and last twice as long here;
 - a model that fades is drawn darker each tick (sug_model_effect.c shades its palette): here in STEPS steps, each a copy of the effect that is
   made darker and shows for its part of the fade."""
import math, struct
import dcbfx, fxflock, fximpact, fxsheet, mscd, wg_fx
from fximpact import swapped

ARC = (2, 14, 15, 16, 32, 33, 34, 51, 58, 64, 71, 77, 84)
MOVED = ('sphere', 'trail', 'ring', 'object', 'model', 'sprite', 'streaks')      # the kinds that are effect objects: a mode means something to them


# a turned wall: its length, and where its near end starts and ends its slide, in DCB's units (some 3000 to each side at fximpact.SIZE are
# 24000 of the game's: what is farther than its 32767 from the model comes back on the other side)
WALL, SLIDE = 3750, (750, 2750)
VARS = {0xA4: 'c0', 0xB0: 'c1', 0xC8: 'c3'}      # the colours mscd.py names as it does the scripts' registers 0, 1 and 3 (omnimon.py's)


def run(base):
    """fxrun.run with those colours apart from the registers while a script runs (a sine left in register 1 is no red), and under mscd.py's
    names again in what an effect is made with"""
    back = {'c0': 'r0', 'c1': 'r1', 'c3': 'r3'}

    def named(path, sub, limit=20000):
        with swapped(mscd, RN={**mscd.RN, **VARS}): events = base(path, sub, limit)
        return [(t, ev, i, kind, r and {back.get(n, n): v for n, v in r.items() if n not in back.values()}) for t, ev, i, kind, r in events]
    return named


def late(events, steps=1, turned=()):
    """EVENTS (fxrun.run's, by way of wg_fx.run or fximpact.events) with the laws above written on each effect's registers, the modes that wait
    turned on when their wait is over and mode 56's turned off. STEPS: the brightnesses a fading model goes through; TURNED: the models that
    are walls along z and go across here (struck)"""
    out = []; made = {}; again = {i for t, ev, i, kind, r in events if ev == 'start'}
    for t, ev, i, kind, r in events:
        if ev == 'create' and kind == 'model' and r.get('id') in turned:      # the ticks it shows, and how fast it goes of the fastest
            r['turned'] = (r.get('period', 0) + 256 // max(abs(r.get('speed', 0)), 1), r.get('moveSpeed', 0) / max(e[4].get('moveSpeed', 0) for e in events if e[1] == 'create' and e[4].get('id') in turned))
        if ev == 'create' and kind in MOVED:
            mode = r.get('mode', 0); r['late'] = 0; made[i] = r; r.setdefault('r91', 0)      # a trail's second edge (wg_fx.ribbons has 50 for none)
            if mode >= 91: r['late'] = max(r.get('wavePh', 0), 0); mode -= 100
            if mode in ARC: r['arc'] = r.get('moveSpeed', 0)
            if mode == 83: r['halt'] = r.get('period', 0)
            if mode in (71, 83): mode = 70
            r['mode'] = mode; r['free'] = mode == 70; r['gone'] = mode == 56 and r.get('period', 0)
            for a in 'xyz':      # a size that starts or ends at nothing: at next to nothing, so that no bone is hidden by its parent's size alone
                if not r.get('scale.' + a) and r.get('scale2.' + a, 0) > 0: r['scale.' + a] = 1
                if not r.get('scale2.' + a) and r.get('scale.' + a, 0) > 0: r['scale2.' + a] = 1
            if r.get('fadeMode') == 2 and r.get('speed', 0) > 0 and r.get('brightness', 255) < 255:
                r['rise'] = (r.get('brightness', 255), r['speed']); r['brightness'] = 255
        elif ev == 'create' and kind == 'scrollTex': r.setdefault('texY', 0)      # a register never written is 0 (wg_fx.scrolls has 128 for none)
        if ev == 'create' and kind == 'trail': r.update({c: r.get(c, 0) for c in ('r0', 'g0', 'b0')})      # and wg_fx.ribbons 255: no white in a magenta
        elif ev == 'on' and i in made:
            t += made[i]['late']
            if made[i]['gone']: out.append((t + made[i]['gone'] + 1, 'off', i, kind, None))
        out.append((t, ev, i, kind, r))
    for i, r in made.items():      # a fading model: a darker copy for each later part of its fade, with all that happens to it
        fade = 256 // max(abs(r.get('speed', 0)), 1)
        if steps < 2 or i in again or not r.get('period') or not 69 <= r['mode'] <= 75 or not any(e[2] == i and e[3] == 'model' for e in out): continue
        mine = [e for e in out if e[2] == i and e[1] not in ('sound', 'voice', 'unvoice', 'anim')]; r['show'] = (0, r['period'] + fade // steps)
        for n in range(1, steps):
            dark = dict(r, brightness=r.get('brightness', 255) * (steps - n) // steps, show=(r['period'] + fade * n // steps, r['period'] + fade * (n + 1) // steps))
            out += [(t, ev, i + 1000 * n, kind, dark if q is r else q) for t, ev, _, kind, q in mine]
    return sorted(out, key=lambda e: e[0])


def spec(base):
    def made(r):
        s = base(r)
        if r.get('free') and r.get('moveAccel') and not s['mode']: s['mode'] = 70
        return dict(s, arc=r.get('arc'), halt=r.get('halt'), turned=r.get('turned'), free=r.get('free') and s['mode'] == 70 and s['pos2'][2] > -3000)      # not wg_fx's thrown ones
    return made


def state(base):
    def at(s, t):
        if s.get('halt'): t = min(t, s['halt'])
        pos, rot, scale = base(s, t)
        if s.get('free'):
            d = [b - a for a, b in zip(s['pos'], s['pos2'])]; n = math.sqrt(sum(c * c for c in d)) or 1.0
            pos = [a + c / n * (s['speed'] * t + s.get('acc', 0) * t * t) for a, c in zip(s['pos'], d)]
        if s.get('arc'): pos[1] += -s['arc'] * t + int(s['arc'] * t * t / 56)
        if s.get('turned'):      # as model_of turns it: across, sliding its way as long as it shows
            ticks, share = s['turned']; pos = [SLIDE[0] + (SLIDE[1] - SLIDE[0]) * share * min(t / ticks, 1.0), pos[1], pos[0]]; scale = [4096, scale[1], scale[0]]
        return pos, rot, scale
    return at


def glow(base):
    def lit(r, t):
        if r.get('show') and not r['show'][0] <= t < r['show'][1]: return 0.0
        rise = r.get('rise'); return base(r, t) * (min((rise[0] + rise[1] * (t + 1)) / 256, 1.0) if rise else 1.0)
    return lit


def ring_of(base):
    """wg_fx.ring_of with DCB's sides, and a ring with an inner radius as the band it is: DCB draws from the inner radius out (the inner colour
    there, the middle one MIDPERCENT of the way, the outer at the rim), so its hole stays a hole"""
    def ring(r, page, k):
        n = max(3, min(r.get('count') or wg_fx.RING_N, 2 * wg_fx.RING_N)); ri, ro = r.get('innerR', 0), r.get('outerR', 0)
        if ri <= 0:
            with swapped(wg_fx, RING_N=min(n, wg_fx.RING_N)): bones, faces, clip = base(r, page, k)
            bones[0]['verts'] = [[y, x, z] for x, y, z in bones[0]['verts']]
            return bones, faces, clip
        with swapped(wg_fx, RING_N=3): _, flat, _ = base(r, page, k)      # its strip of the page and its palette, from the faces it makes
        face, pal = flat[0]; u0, v0 = face['uv'][0]; mid = r.get('r69', 50) / 100; zi, zo = r.get('innerZ', 0), r.get('outerZ', 0)
        at = lambda w, i: [int(round(c * k)) for c in ((ri + (ro - ri) * w) * math.sin(math.tau * i / n), (ri + (ro - ri) * w) * math.cos(math.tau * i / n), zi + (zo - zi) * w)]
        verts = [at(w, i) for i in range(n) for w in (0, mid, 1)]; faces = []
        for i in range(n):
            a, b = 3 * i, 3 * ((i + 1) % n)
            for lo, us in ((0, (0, 8)), (1, (8, 15))):
                v = [a + lo, b + lo, a + lo + 1, b + lo + 1]; uv = [[u0 + us[0], v0], [u0 + us[0], v0], [u0 + us[1], v0], [u0 + us[1], v0]]
                for o in ((0, 1, 2, 3), (1, 0, 3, 2)):      # seen from both sides
                    faces.append((dict(face, v=[v[x] for x in o], uv=[uv[x] for x in o]), pal))
        return [dict(parent=-1, verts=verts, pos=[0, 0, 0])], faces, None
    return ring


def put(base):
    """fxpage.put, an empty frame taking no room in the page and the same texels going in once (a sheet's frame shown again, two sheets
    of one image with a palette each)"""
    def once(page, rows):
        seen = page.__dict__.setdefault('seen', {}); key = tuple(rows)
        if key not in seen: seen[key] = base(page, rows) if rows else (1, 1)      # (1, 1): its corners, one texel back, stay in the page
        return seen[key]
    return once


def model_of(base, shared=None, turned=()):
    """wg_fx.model_of, a model longer than a mesh can say cut at its limit; the models of TURNED, walls along z that DCB's camera rides beside
    (Eternal Zeal's sheets of lines over the one that is hit, 6633 long: the game's camera stays in front of the one that is hit and would see
    their edges), put across: x for z, WALL long, seen from both sides; and the models of SHARED {model: the one whose place in video memory it is given} with one texture in the page: DCB loads each over the
    last (sug_model_effect.c: vramEnt), so they all show the last one's"""
    def made(epak, sub, page, *args, **more):
        spots = page.__dict__.setdefault('spots', {}); key = (shared or {}).get(sub, sub); place = page.place
        if key in spots: page.place = lambda w, h: spots[key]
        else: page.place = lambda w, h: spots.setdefault(key, place(w, h))
        try: bones, faces, clip = base(epak, sub, page, *args, **more)
        finally: del page.place
        if sub in turned:
            long = WALL * args[0] / max(abs(v[2]) for bo in bones for v in bo['verts'])
            for bo in bones: bo['verts'] = [[int(z * long), y, x] for x, y, z in bo['verts']]
            flip = lambda f: [f[x] for x in ((1, 0, 3, 2) if len(f) == 4 else (1, 0, 2))]
            faces = faces + [(dict(f, v=flip(f['v']), uv=flip(f['uv'])), pal) for f, pal in faces]
        for bo in bones: bo['verts'] = [[max(-32000, min(32000, c)) for c in v] for v in bo['verts']]
        return bones, faces, clip
    return made


def slots(events):
    """-> {model: the last model made in the same place of video memory} for model_of, of the models that share one"""
    last = {}; ids = []
    for t, ev, i, kind, r in events:
        if ev == 'create' and kind == 'model' and r.get('vramEnt'): last[r['vramEnt']] = r.get('id'); ids.append((r.get('id'), r['vramEnt']))
    return {i: last[v] for i, v in ids if last[v] != i}


def sized(build):
    """BUILD(), wg_fx's sprites whole if the page holds them and with half their rows if not. fxsheet.fit's two tries, made here: fximpact.build
    keeps a model's faces from the first for the second, whose page has its texture nowhere"""
    for small in (0, 1):
        try:
            with swapped(fxsheet, fit=lambda make, sizes=None: make(small)): return build()
        except AssertionError as e:
            if 'page is full' not in str(e) or small: raise


def ribbons(base, join):
    """wg_fx.ribbons with up to JOIN stretches born one after another in one bone, shown when the last of them is (a DCB frame or two late):
    a long trail takes that many fewer bones"""
    def made(trails, ticks, k, shift, body, add, page):
        held = []; base(trails, ticks, k, shift, body, lambda *row: held.append(row), page)
        born = [next((t for t, key in enumerate(keys) if any(key[2])), 0) for _, keys, _, _ in held]; i = 0
        while i < len(held):
            n = next((j for j in range(i + 1, min(i + join, len(held))) if born[j] - born[i] >= 2 * join), min(i + join, len(held))); verts = []; faces = []
            for _, _, mesh, fs in held[i:n]:
                faces += [(dict(f, v=[len(verts) + x for x in f['v']]), pal) for f, pal in fs]; verts += mesh['verts']
            add(0, held[n - 1][1], dict(verts=verts), faces); i = n
    return made


def flock(base):
    """fxflock.build, a sprite that fades drawn darker and not smaller (DCB shades it: sug_sprite.c), each mesh being made for its own ticks"""
    def build(flocks, ticks, add, hung, glow, frame_of):
        level = [1.0]

        def placed(shape, pos, rot, scale, at=fxflock.placed):
            verts, faces = at(shape, pos, rot, scale); g = level[0]
            return verts, [(dict(f, tint=tuple(int(c * g) for c in f.get('tint', (128, 128, 128)))), pal) for f, pal in faces]

        def lit(r, age):
            level[0] = glow(r, age)
            return 1.0 if level[0] > 0 else 0
        with swapped(fxflock, placed=placed): base(flocks, ticks, add, hung, lit, frame_of)
    return build


class Held(int):
    """a flash's ticks for dcbscript.build, which ends a flash that many ticks after its start and has it fade over three times as many: this
    one's count is its rise, it ends HOLD ticks after its start and fades over OUT"""
    def __new__(cls, rise, hold, out): n = int.__new__(cls, max(rise, 1)); n.hold, n.out = max(hold, 1), max(out, 1); return n
    def __radd__(s, tick): return tick + s.hold
    def __rmul__(s, times): return s.out


def coloured(flashes, events, ticks=None, past=0):
    """wg_fx.build's FLASHES [(tick, ticks)] each with its colour and its law, from the screen fades of EVENTS in the same order. TICKS: when
    the script is over, for the fades that stay, and PAST: the ticks after it that the hit's own first flash starts at, which takes over. The
    game has one flash at a time, so one ends when the next starts"""
    rgb = lambda r, n: tuple(max(0, min(255, r.get(c + n, 0))) for c in 'rgb'); rows = {}
    for (t, n), r in zip(flashes, [p['regs'] for p in wg_fx.instances(events)[0] if p['kind'] == 'fadeRect']):
        a, b = rgb(r, '0'), rgb(r, '1'); full = 255 // max(r.get('rate', 16), 1)
        row = rows.setdefault((t, a, b), [n, 0, full, sum(b) > sum(a) and (2 if r.get('variant') == 1 else 1)]); row[1] += 1
    out = []; held = None
    for (t, a, b), (n, times, full, up) in sorted(rows.items()):
        if held and held[2] == b and up == 1: continue      # more of the one that stays
        if held: out.append((held[0], Held(held[1], t - held[0], 2), held[2])); held = None
        if up == 1: held = (t, full, b)
        elif up: out.append((t, Held(full, full, full), b))
        else: out.append((t, Held(n, times * n, 3 * n) if times > 1 else n, a))
    if held: out.append((held[0], Held(held[1], (ticks + past if ticks else held[0] + 4 * held[1]) - held[0], 1 if past else 2), held[2]))
    return out


def attacker(bursts=None, facing=False, step=fxflock.STEP, join=1, steps=1, past=0, trim=0):
    """-> wg_fx.build with the laws above. BURSTS: the most lines of the script's streaks, for those that follow DCB's law (wg_fx.BURSTS);
    FACING: its camera-facing rings are crossed discs (wg_fx.FACING); STEP: the ticks a mesh of many sprites stays (fxflock.STEP) and JOIN: the
    stretches of a trail in a bone (ribbons), for a script that would have too many bones; STEPS: the brightnesses a fading model goes through (late); PAST: coloured's; TRIM: the ticks at the script's end that
    show nothing any more (the attacker gone from DCB's view, its effects over): the cut to the one that is hit comes that much sooner"""
    def make(script_pak, sub, epak, out, k, shift, enemy, body, small=None):
        run = wg_fx.run; more = {sub: bursts} if bursts else {}
        with swapped(wg_fx, run=lambda p, s: late(run(p, s), steps), spec=spec(wg_fx.spec), glow=glow(wg_fx.glow), ring_of=ring_of(wg_fx.ring_of), put=put(wg_fx.put), model_of=model_of(wg_fx.model_of, slots(run(script_pak, sub))),
                     BURSTS={**wg_fx.BURSTS, **more}, FACING=wg_fx.FACING + (sub,) * facing, ribbons=ribbons(wg_fx.ribbons, join)), swapped(dcbfx, state=state(dcbfx.state)), swapped(fxflock, STEP=step, build=flock(fxflock.build)):
            r = wg_fx.build(script_pak, sub, epak, out, k, shift, enemy, body, small)
            r['flashes'] = coloured(r['flashes'], wg_fx.run(script_pak, sub), r['ticks'], past); r['ticks'] -= trim
        return r
    return make


def struck(bursts=None, facing=False, drop=(), many=None, steps=1, turned=()):
    """-> fximpact.build with the laws above. BURSTS, FACING, STEPS: as attacker's; DROP: effects left out; MANY: fxflock's, when not fximpact's
    own; TURNED: the models that go across (model_of)"""
    def make(script_pak, sub, epak, out, k=None):
        events = fximpact.events; more = {sub: bursts} if bursts else {}
        seen = lambda script_pak, sub, still=None: late(events(script_pak, sub, still), steps, turned)
        with swapped(fximpact, events=seen, spec=spec(fximpact.spec), state=state(fximpact.state), BURSTS={**fximpact.BURSTS, **more},
                     FACING=fximpact.FACING + (sub,) * facing, DROP={**fximpact.DROP, sub: drop}, MANY=many or fximpact.MANY), \
                swapped(fxflock, build=flock(fxflock.build)), \
                swapped(wg_fx, glow=glow(wg_fx.glow), ring_of=ring_of(wg_fx.ring_of), put=put(wg_fx.put), model_of=model_of(wg_fx.model_of, slots(seen(script_pak, sub)), turned)):
            r = sized(lambda: fximpact.build(script_pak, sub, epak, out, k))
            r['flashes'] = coloured(r['flashes'], seen(script_pak, sub))
        return r
    return make
