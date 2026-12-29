"""More of Digital Card Battle's effect laws for wg_fx.py, each read from dcb_decomp: the tick a script starts its clip at (sug_effect_script.c),
its streak particles (main/model/effect_prims.c), its camera-facing rings (main/gfx/transform.c) and the sounds it holds on a voice."""
import dcb2dw3 as D


def aligned(events, at=1):
    """EVENTS (fxrun.run) moved so the script plays its attack's clip at tick AT, where WarGreymon's do: wg_fx's CLIP_AT counts from there"""
    first = next((t for t, ev, _, _, _ in events if ev == 'anim'), at)
    return [(t - first + at,) + tuple(rest) for t, *rest in events]


def voices(events, lead=0):
    """-> [(tick, sound, ticks it is held or None)]: the sounds a script plays on a voice of its own, until it stops the voice or plays another
    sound on it (soundVoice, stopVoice)"""
    out = []
    for n, (t, ev, i, voice, _) in enumerate(events):
        if ev != 'voice': continue
        ends = lambda m, u, e, v, w: u >= t and (e == 'unvoice' and v == voice or e == 'voice' and w == voice and m > n)
        stop = min((u for m, (u, e, v, w, _) in enumerate(events) if ends(m, u, e, v, w)), default=None)
        out.append((t + lead, i, None if stop is None else stop - t))
    return out


def crossed(model, faces):
    """a camera-facing ring (flags 1: constrainRotationAxis leaves it only its turn about the view's axis) as three discs square to each other, as
    wg_fx.sprite_frame's planes: it shows from any side"""
    verts = model[0]['verts']; n = len(verts)
    turned = [list(v) for v in verts] + [[v[2], v[1], v[0]] for v in verts] + [[v[0], v[2], v[1]] for v in verts]
    return [dict(model[0], verts=turned)], [(dict(f, v=[x + n * c for x in f['v']]), p) for c in range(3) for f, p in faces], None


def streaks(page, r, live, ages, sizes, k, rng, most, thick=5.0, stretch=1.0):
    """DCB's streak particles (createStreakParticles, renderStreakParticles): particle I flies along a way of its own inside the spread, at its
    own speed, FRAMES ticks a cycle that starts I ticks in, and is drawn only while the effect's age + I is under its period rounded up to whole
    cycles, so a burst ends by itself; REVERSE ones fly in. Its colour goes from the first to the second over a cycle: here the one of the middle
    of what it shows. LIVE, AGES, SIZES: a tick, whether the effect is on, its age and its scale. -> [(keys, mesh bone, faces)] a line, at most
    MOST, evenly taken; THICK: half a line's width in DCB's units whatever the effect's scale (DCB's is a pixel: some 10 units at a fighter's
    distance), STRETCH: its length over DCB's"""
    import wg_fx as W
    frames = max(r.get('frames', 1), 1); limit = (r.get('period', 0) + frames - 1) // frames * frames
    count = min(r.get('streaks', 0), limit); kept = {i * count // min(count, most) for i in range(min(count, most))}
    way = -1 if r.get('reverse') else 1; long = max(r.get('length', 1), 1) * stretch * k * way; uv, pal = W.white(page)
    rgb = [tuple(r.get(c + n, 0) for c in 'rgb') for n in '01']; step = [int((b - a) / frames) for a, b in zip(*rgb)]
    zero = (0, 0, 0); one = (4096, 4096, 4096); out = []; size = max(next((s for s, on in zip(sizes, live) if on), 4096), 1)
    for i in range(count):
        speed = rng.randrange(max(r.get('speedRng', 1), 1)) + 1
        turn = (rng.randrange(max(r.get('spreadY', 1), 1)) - r.get('spreadY', 1) // 2, rng.randrange(max(r.get('spreadX', 1), 1)) - r.get('spreadX', 1) // 2, 0)
        if r.get('pattern', 0) >= 3: turn = zero
        if i not in kept: continue
        m = D.mat_zyx(turn); keys = []
        for t, age in enumerate(ages):
            f = age + i; z = 0
            if live[t] and age >= 0 and f < limit: z = speed * (f % frames); z = (speed * frames - z if way < 0 else z) + r.get('zOff', 0)
            pos = [m[j][2] * z * k for j in range(3)]; shown = live[t] and 0 <= age and f < limit and max(abs(c) for c in pos) <= 32000
            keys.append((tuple(int(round(c)) for c in pos) if shown else zero, tuple(c % 4096 for c in turn), one if shown else zero))
        mid = (i + limit) // 2 if limit <= frames else frames // 2
        tint = W.tinted([a + s * mid for a, s in zip(rgb[0], step)] if not r.get('kind') else [(a + b) / 2 for a, b in zip(*rgb)])
        w = thick * k * 4096 / size; bo, faces, _ = W.shape([W.quad([[int(c) for c in v] for v in ((-w, 0, 0), (w, 0, 0), (-w, 0, long), (w, 0, long))], uv, pal, tint)])
        out.append((keys, bo[0], faces))
    return out
