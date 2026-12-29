"""Fewer bones for an effect model with many sprites or long trails (the most a file tried in the game has is 104): wg_fx.py's ribbons and
fxflock.py's sprites made another way, put on them for one build (fxwave.py's makers).

A sprite whose sheet is one frame gets a bone of its own, which carries its motion tick by tick (fxflock.py's meshes of a stretch of ticks are
a bone a stretch whatever the sprites: more bones than sprites when these fly for long) and hides once it is farther than a halfword holds, and
of the sprites hung from one thing only MOST are made, evenly taken. The others stay fxflock.py's, a mesh every STEP ticks. A trail's quads span STEP ticks each."""
import dcb2dw3 as D, fxflock, wg_fx
from fximpact import swapped
from fxpage import quad, shape, tinted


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


def ribbons(step=2):
    """-> wg_fx.ribbons with a quad every STEP ticks (its own are 2)"""
    def build(trails, ticks, k, shift, body, add, page):
        u, pal = wg_fx.blade(page); born = {}
        for r, par, states in trails:
            if not par or par[0] != 'body': continue
            edge = [r.get('r90', 0), r.get('r91', 50)]; hist = []
            for t in range(ticks + 1):
                m = body(par[1], t); pos, rot, _ = states[t][0]; local = D.mat_zyx(rot)
                hist.append([[int(round(max(-32000, min(32000, k * c + shift[i])))) for i, c in enumerate(wg_fx.apply(m, [local[i][0] * e + pos[i] / k for i in range(3)]))] for e in edge])
            tint = tinted((r.get('r0', 255), r.get('g0', 255), r.get('b0', 255))); keep = max(r.get('count', 8), 2 * step)
            for t in range(step, ticks + 1, step):
                if states[t][1] is None or states[t - step][1] is None or wg_fx.glow(r, states[t][2]) <= 0 or hist[t] == hist[t - step]: continue
                born.setdefault((t, keep), []).append(quad([hist[t - step][0], hist[t - step][1], hist[t][0], hist[t][1]], u, pal, tint))
        for (t, keep), quads in sorted(born.items()):
            bo, faces, _ = shape(quads)
            add(0, [((0, 0, 0), (0, 0, 0), (4096, 4096, 4096) if t <= now < t + keep else (0, 0, 0)) for now in range(ticks + 1)], bo[0], faces)
    return build
