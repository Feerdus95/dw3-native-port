"""Fewer bones for an effect model with many sprites or long trails (the most a file tried in the game has is 104): wg_fx.py's ribbons and
fxflock.py's sprites made another way, put on them for one build (fxwave.py's makers).

A sprite whose sheet is one frame gets a bone of its own, which carries its motion tick by tick (fxflock.py's meshes of a stretch of ticks are
a bone a stretch whatever the sprites: more bones than sprites when these fly for long) and hides once it is farther than a halfword holds, and
of the sprites hung from one thing only MOST are made, evenly taken. The others stay fxflock.py's, a mesh every STEP ticks. A trail is made as DCB draws it (ribbons)."""
import struct
import dcb2dw3 as D, fxflock, wg_fx
from fximpact import swapped
from fxpage import put, quad, shape


def flock(most=None, step=fxflock.STEP):
    """-> fxflock.build's stand-in"""
    def build(flocks, ticks, add, hung, glow, frame_of):
        later = {}
        for par, sprites in flocks.items():
            single = [s for s in sprites if len(s[2]) == 1]; n = min(len(single), most or len(single))
            kept = {i * len(single) // n for i in range(n)}
            for i, (r, states, frames, again) in enumerate(single):
                if i not in kept: continue
                keys = []
                for (pos, rot, scale), p, age in states:
                    g = glow(r, age) if p else 0; on = g > 0 and fxflock.frame_at(age, [frames[0][0]], again) == 0 and max(map(abs, pos)) < 32000
                    keys.append((pos, rot, tuple(int(c * g) for c in scale)) if on else ((0, 0, 0),) * 3)
                bo, faces, _ = frame_of(frames[0]); add(hung(par), keys, bo[0], faces)
            if len(single) < len(sprites): later[par] = [s for s in sprites if len(s[2]) > 1]
        with swapped(fxflock, STEP=step): made(later, ticks, add, hung, glow, frame_of)
    made = fxflock.build
    return build


def strip(page, r):
    """a trail's cross section: its first colour at one edge, its second at the other, as bright as the trail is made -> (uv of a quad, palette)"""
    level = r.get('brightness', 255) / 256; ends = [[r.get(c + n, 0) * level for c in 'rgb'] for n in '01']
    u, v = put(page, [bytes((2 * i) | (2 * i + 1) << 4 for i in range(8))] * 2)
    shade = lambda i: sum((max(0, min(255, int(a + (b - a) * i / 15))) >> 3) << (5 * n) for n, (a, b) in enumerate(zip(*ends)))
    return [[u, v], [u + 15, v], [u, v], [u + 15, v]], page.palette(b''.join(struct.pack('<H', 0x8000 | shade(i)) for i in range(16)))


def ribbons(group=4, fades=3):
    """-> wg_fx.ribbons as DCB draws a trail (effect_prims.c, SUG_fillGradientColors with pulseMode 1): a quad a tick between the two edges,
    the first colour along one and the second along the other, darker from the newest stretch to the oldest of the COUNT it keeps. The
    stretches of GROUP ticks are one bone, shown once the last of them is made, and FADES bones, each darker, stand for its going out"""
    def build(trails, ticks, k, shift, body, add, page):
        born = {}; zero = (0, 0, 0); one = (4096, 4096, 4096)
        for r, par, states in trails:
            if not par or par[0] != 'body': continue
            edge = [r.get('r90', 0), r.get('r91', 50)]; hist = []; uv, pal = strip(page, r)
            for t in range(ticks + 1):
                m = body(par[1], t); pos, rot, _ = states[t][0]; local = D.mat_zyx(rot)
                hist.append([[int(round(max(-32000, min(32000, k * c + shift[i])))) for i, c in enumerate(wg_fx.apply(m, [local[i][0] * e + pos[i] / k for i in range(3)]))] for e in edge])
            for t in range(1, ticks + 1):
                if states[t][1] is None or states[t - 1][1] is None or wg_fx.glow(r, states[t][2]) <= 0 or hist[t] == hist[t - 1]: continue
                born.setdefault((t // group, max(r.get('count', 8), fades)), []).append((t, hist[t - 1] + hist[t], uv, pal))
        for (_, keep), made in sorted(born.items()):
            at = max(t for t, _, _, _ in made)
            for f in range(fades):
                bo, faces, _ = shape([quad(corners, uv, pal, (int(128 * (1 - f / fades)),) * 3) for _, corners, uv, pal in made])
                shown = range(at + f * keep // fades, at + (f + 1) * keep // fades)
                add(0, [(zero, zero, one if now in shown else zero) for now in range(ticks + 1)], bo[0], faces)
    return build
