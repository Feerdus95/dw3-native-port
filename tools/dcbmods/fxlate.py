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
 - a screen fade goes from (r0, g0, b0) to (r1, g1, b1) (sug_fade_rect.c): its flash takes the brighter of the two for its colour."""
import math
import dcbfx, fxflock, fximpact, wg_fx
from fximpact import swapped

ARC = (2, 14, 15, 16, 32, 33, 34, 51, 58, 64, 71, 77, 84)
MOVED = ('sphere', 'trail', 'ring', 'object', 'model', 'sprite', 'streaks')      # the kinds that are effect objects: a mode means something to them


def late(events):
    """EVENTS (fxrun.run's, by way of wg_fx.run or fximpact.events) with the laws above written on each effect's registers, the modes that wait
    turned on when their wait is over and mode 56's turned off"""
    out = []; made = {}
    for t, ev, i, kind, r in events:
        if ev == 'create' and kind in MOVED:
            mode = r.get('mode', 0); r['late'] = 0; made[i] = r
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
        elif ev == 'on' and i in made:
            t += made[i]['late']
            if made[i]['gone']: out.append((t + made[i]['gone'] + 1, 'off', i, kind, None))
        out.append((t, ev, i, kind, r))
    return sorted(out, key=lambda e: e[0])


def spec(base):
    def made(r):
        s = base(r)
        if r.get('free') and r.get('moveAccel') and not s['mode']: s['mode'] = 70
        return dict(s, arc=r.get('arc'), halt=r.get('halt'), free=r.get('free') and s['mode'] == 70 and s['pos2'][2] > -3000)      # not wg_fx's thrown ones
    return made


def state(base):
    def at(s, t):
        if s.get('halt'): t = min(t, s['halt'])
        pos, rot, scale = base(s, t)
        if s.get('free'):
            d = [b - a for a, b in zip(s['pos'], s['pos2'])]; n = math.sqrt(sum(c * c for c in d)) or 1.0
            pos = [a + c / n * (s['speed'] * t + s.get('acc', 0) * t * t) for a, c in zip(s['pos'], d)]
        if s.get('arc'): pos[1] += -s['arc'] * t + int(s['arc'] * t * t / 56)
        return pos, rot, scale
    return at


def glow(base):
    def lit(r, t):
        rise = r.get('rise'); return base(r, t) * (min((rise[0] + rise[1] * (t + 1)) / 256, 1.0) if rise else 1.0)
    return lit


def ring_of(base):
    def ring(r, page, k):
        with swapped(wg_fx, RING_N=max(3, min(r.get('count') or wg_fx.RING_N, wg_fx.RING_N))): bones, faces, clip = base(r, page, k)
        bones[0]['verts'] = [[y, x, z] for x, y, z in bones[0]['verts']]
        return bones, faces, clip
    return ring


def put(base):
    """fxpage.put, an empty frame taking no room in the page and the same texels going in once (a sheet's frame shown again, two sheets
    of one image with a palette each)"""
    def once(page, rows):
        seen = page.__dict__.setdefault('seen', {}); key = tuple(rows)
        if key not in seen: seen[key] = base(page, rows) if rows else (1, 1)      # (1, 1): its corners, one texel back, stay in the page
        return seen[key]
    return once


def model_of(base):
    """wg_fx.model_of, a model longer than a mesh can say (Eternal Zeal's sheets of lines over the one that is hit, 6633 long) cut at its limit"""
    def made(*args, **more):
        bones, faces, clip = base(*args, **more)
        for bo in bones: bo['verts'] = [[max(-32000, min(32000, c)) for c in v] for v in bo['verts']]
        return bones, faces, clip
    return made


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


def coloured(flashes, events):
    """wg_fx.build's FLASHES [(tick, ticks)] each with its colour, from the screen fades of EVENTS in the same order"""
    fades = [p['regs'] for p in wg_fx.instances(events)[0] if p['kind'] == 'fadeRect']
    rgb = lambda r, n: tuple(max(0, min(255, r.get(c + n, 0))) for c in 'rgb')
    return list(dict.fromkeys((t, n, max(rgb(r, '0'), rgb(r, '1'), key=sum)) for (t, n), r in zip(flashes, fades)))      # two fades alike at a tick: one flash


def attacker(bursts=None, facing=False, step=fxflock.STEP, join=1):
    """-> wg_fx.build with the laws above. BURSTS: the most lines of the script's streaks, for those that follow DCB's law (wg_fx.BURSTS);
    FACING: its camera-facing rings are crossed discs (wg_fx.FACING); STEP: the ticks a mesh of many sprites stays (fxflock.STEP) and JOIN: the
    stretches of a trail in a bone (ribbons), for a script that would have too many bones"""
    def make(script_pak, sub, epak, out, k, shift, enemy, body, small=None):
        run = wg_fx.run; more = {sub: bursts} if bursts else {}
        with swapped(wg_fx, run=lambda p, s: late(run(p, s)), spec=spec(wg_fx.spec), glow=glow(wg_fx.glow), ring_of=ring_of(wg_fx.ring_of), put=put(wg_fx.put), model_of=model_of(wg_fx.model_of),
                     BURSTS={**wg_fx.BURSTS, **more}, FACING=wg_fx.FACING + (sub,) * facing, ribbons=ribbons(wg_fx.ribbons, join)), swapped(dcbfx, state=state(dcbfx.state)), swapped(fxflock, STEP=step):
            r = wg_fx.build(script_pak, sub, epak, out, k, shift, enemy, body, small)
            r['flashes'] = coloured(r['flashes'], wg_fx.run(script_pak, sub))
        return r
    return make


def struck(bursts=None, facing=False, drop=(), many=None):
    """-> fximpact.build with the laws above. BURSTS, FACING: as attacker's; DROP: effects left out; MANY: fxflock's, when not fximpact's own"""
    def make(script_pak, sub, epak, out, k=fximpact.SIZE):
        events = fximpact.events; more = {sub: bursts} if bursts else {}
        seen = lambda script_pak, sub, still=None: late(events(script_pak, sub, still))
        with swapped(fximpact, events=seen, spec=spec(fximpact.spec), state=state(fximpact.state), BURSTS={**fximpact.BURSTS, **more},
                     FACING=fximpact.FACING + (sub,) * facing, DROP={**fximpact.DROP, sub: drop}, MANY=many or fximpact.MANY), \
                swapped(wg_fx, glow=glow(wg_fx.glow), ring_of=ring_of(wg_fx.ring_of), put=put(wg_fx.put), model_of=model_of(wg_fx.model_of)):
            r = fximpact.build(script_pak, sub, epak, out, k)
            r['flashes'] = coloured(r['flashes'], seen(script_pak, sub))
        return r
    return make
