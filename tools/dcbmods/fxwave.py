"""More of Digital Card Battle's effect laws, for the scripts that need them (Rosemon's), each read from dcb_decomp and put on wg_fx.py or
fximpact.py for one build (attack, struck: the makers dcbattacks.build takes).

main/model/effect_object.c: mode 72 is mode 70 with a sine on x (tickEffectMotion, updateEffectWaveXMotion), and neither stops at its target:
the effect goes on along its line until it has faded. An effect made dark with a fade that rises (fadeMode 2 or 3, speed over 0) lights up
tick by tick, and from its period on goes out as fast (updateEffectBrightness).
sugseg/effect/sug_effect_script.c (SUG_initEffectFromParams): a trail may hang from another effect (source -1), which may hang from a bone.
The struck one has no skeleton here (fximpact.py): what its script hangs from a bone of it is put at the height the script's other effects
are at, a table a script (HEIGHT)."""
import math
import dcb2dw3 as D, dcbfx, fxflock, fximpact, fxlean, fxparts, fxring, fxrun, rigfit, todcbm, wg_fx
from fximpact import swapped


def spec(r, base):
    wave = r.get('mode') == 72 and r.get('moveSpeed')
    return dict(base(r), wavex=tuple(r.get(n, 0) for n in ('wavePh', 'waveAmp', 'waveF', 'moveSpeed', 'moveAccel')) if wave else None)


def state(s, t, law):
    """LAW's (dcbfx.state or fximpact.state), and mode 72's own place: along pos -> pos2 without end, the sine on x being 4 x its amplitude
    (rsin's 4096 >> 10) at the angle (phase + speed * t) * frequency. A turn about more than one axis is given as DW3's bones make it"""
    pos, rot, scale = law(s, t)
    if s.get('wavex'):
        ph, amp, f, v, acc = s['wavex']; d = [s['pos2'][a] - s['pos'][a] for a in range(3)]; n = math.sqrt(sum(c * c for c in d)) or 1.0
        pos = [s['pos'][a] + d[a] / n * (v * t + acc * t * t) for a in range(3)]; pos[0] += 4 * amp * math.sin(math.tau * (ph + v * t) * f / 4096)
    if sum(1 for c in rot if c % 4096) > 1:      # DCB turns an effect about z, then y, then x (libgte's RotMatrix); DW3's bones about x first
        x, y, z = (D.mat_zyx([c if a == n else 0 for a in range(3)]) for n, c in enumerate(rot)); rot = list(todcbm.euler_zyx(rigfit.mul(rigfit.mul(x, y), z)))
    return pos, rot, scale


def glow(r, t, base):
    """BASE's (wg_fx.glow), and the fade that rises from the brightness the effect is made with"""
    v = r.get('speed', 0); timed = 69 <= r.get('mode', 0) <= 75 and r.get('period')
    if not (timed and v > 0 and r.get('fadeMode') in (2, 3)): return base(r, t)
    return max(0.0, min(256, r.get('brightness', 255) + v * min(t + 1, r['period'])) - v * max(t - r['period'], 0)) / 256


def rehung(events):
    """EVENTS with each trail that hangs from an effect which hangs from a bone hung from that bone itself: its place and its edge as that
    effect's own place and size (the one it settles at) leave them. Only for an effect that doesn't turn"""
    made = {}; out = []
    for t, ev, i, kind, r in events:
        if ev == 'create':
            made[i] = r; up = made.get(r.get('target')) if kind == 'trail' and r.get('source') == -1 else None
            if up and up.get('target', -1) >= 0 and up.get('source', 0) >= 0 and not any(up.get(n + a) for n in ('rot.', 'rot2.') for a in 'xyz'):
                size = [up.get('scale2.' + a, 4096) / 4096 for a in 'xyz']; x = D.mat_zyx([r.get('rot.' + a, 0) for a in 'xyz'])
                wide = math.sqrt(sum((x[n][0] * size[n]) ** 2 for n in range(3))); r = dict(r, source=up.get('source', 0), target=up['target'])
                for n, a in enumerate('xyz'):
                    for p in ('pos.', 'pos2.'): r[p + a] = up.get('pos.' + a, 0) + size[n] * r.get(p + a, 0)
                for e in ('r90', 'r91'): r[e] = r.get(e, 0 if e == 'r90' else 50) * wide
        out.append((t, ev, i, kind, r))
    return out


def flashes(events, end):
    """-> the script's flashes [(tick, ticks it comes in, (r, g, b))], as its fade rectangles make them (effect_prims.c, stepColorToward): RATE
    a tick from one colour to the other, the flash's being the brighter. One of variant 3 goes there and back again and again until it is
    turned off or the script is over, at END: a flash each time, in half the way (the port's goes out three times slower than it comes)"""
    made = {}; out = []
    for t, ev, i, kind, r in events:
        if ev == 'create' and kind == 'fadeRect': made[i] = r
        elif ev == 'on' and i in made:
            r = made[i]; ends = [tuple(r.get(c + n, 0) for c in 'rgb') for n in '01']; rate = max(r.get('rate', 16), 1)
            way = max(-(-max(abs(a - b) for a, b in zip(*ends)) // rate), 1); again = r.get('variant', 0) & 255 == 3
            off = next((u for u, e, j, _, _ in events if e == 'off' and j == i and u > t), end)
            out += [(at + wg_fx.CLIP_AT, max(way // 2, 2) if again else max(4, 255 // rate // 4), max(ends, key=sum)) for at in range(t, off if again else t + 1, 2 * way)]
    return out


def attack(bursts={}, facing=(), most=None, step=2, ribbon=(4, 3)):
    """-> wg_fx.build with these laws; BURSTS, FACING: more of wg_fx's own tables; MOST, STEP, RIBBON: fxlean.py's, for fewer bones.
    Its rings and the models that light up are fxring.py's, and each flash row ends in the colour of its own fade (flashes)"""
    def build(script_pak, sub, epak, out, k, shift, enemy, body, small=None):
        run = lambda script_pak, sub: rehung(fxparts.aligned(fxrun.run(script_pak, sub)))
        with swapped(wg_fx, run=run, model_of=fxring.model_of(fxring.lit_up(run(script_pak, sub)), wg_fx.model_of), spec=lambda r, base=wg_fx.spec: spec(r, base), glow=lambda r, t, base=wg_fx.glow: glow(r, t, base),
                     BURSTS={**wg_fx.BURSTS, **bursts}, FACING=wg_fx.FACING + tuple(facing), ribbons=fxlean.ribbons(*ribbon), ring_of=fxring.ring_of), \
             swapped(dcbfx, state=lambda s, t, law=dcbfx.state: state(s, t, law)), swapped(fxflock, build=fxlean.flock(most, step)):
            r = wg_fx.build(script_pak, sub, epak, out, k, shift, enemy, body, small)
            r['flashes'] = flashes(run(script_pak, sub), r['ticks'] - wg_fx.CLIP_AT)
        return r
    return build


def struck(bursts={}, facing=(), drop={}, height={}, most=None, step=2):
    """-> fximpact.build with these laws; BURSTS, FACING, DROP: more of fximpact's own tables; HEIGHT: {script: the y its effects hung from
    a bone of the struck one go to}; MOST, STEP: fxlean.py's"""
    def build(script_pak, sub, epak, out, k=fximpact.SIZE):
        def events(script_pak, sub, still=None, base=fximpact.events):
            out = []
            for t, ev, i, kind, r in base(script_pak, sub, still):
                if ev == 'create' and r.get('target', 0) >= 0 and r.get('source', 0) >= 0:
                    r = dict(r, target=-1); r['pos.y'] = r.get('pos.y', 0) + height[sub]; r['pos2.y'] = r.get('pos2.y', 0) + height[sub]
                out.append((t, ev, i, kind, r))
            return out
        with swapped(fximpact, events=events, spec=lambda r, base=fximpact.spec: spec(r, base), state=lambda s, t, law=fximpact.state: state(s, t, law),
                     BURSTS={**fximpact.BURSTS, **bursts}, FACING=fximpact.FACING + tuple(facing), DROP={**fximpact.DROP, **drop},
                     ), swapped(wg_fx, glow=lambda r, t, base=wg_fx.glow: glow(r, t, base), ring_of=fxring.ring_of), swapped(fxflock, build=fxlean.flock(most, step)):
            r = fximpact.build(script_pak, sub, epak, out, k)
            r['flashes'] = flashes(events(script_pak, sub), r['ticks'] - wg_fx.CLIP_AT)
        return r
    return build
