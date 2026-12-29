"""Digital Card Battle's untextured ring as the game draws it, for the scripts whose rings are hollow or fade (Rosemon's): wg_fx.ring_of's
stand-in, put on wg_fx for one build (fxwave.py's makers).

main/model/effect_prims.c (buildRingEffectMesh): COUNT segments, each a quad from the inner radius to the middle one (the first colour to the
second) and one from there to the outer radius (the second to the third), so a ring whose inner radius is not 0 has a hole: wg_fx's own closes
it with a fan from the centre, a disc. A timed ring goes out little by little once its period is over (updateEffectBrightness: wg_fx.glow):
here it is LEVELS rings, each darker than the last, one bone each, shown in turn by a clip of their own (wg_fx.build plays a model's clip by
the effect's age, a frame every 2 ticks). The clip also hides a ring that has shrunk to nothing: the size is its anchor's, and a bone under
a parent of no size is still drawn, at the parent's last size."""
import math, struct
import dcbfx, wg_fx

LEVELS = 4      # how many steps a ring goes out in
LONG = 600      # ticks the clip of a ring that is not timed covers


def ring_of(r, page, k):
    """-> wg_fx.ring_of's (bones, faces, clip) for the ring made with the registers R"""
    cols = [(r.get('r%d' % i, 0), r.get('g%d' % i, 0), r.get('b%d' % i, 0)) for i in range(3)]
    mix = lambda a, b, u: tuple(x + (y - x) * u for x, y in zip(a, b))
    shade = lambda i: mix(cols[0], cols[1], i / 8) if i < 8 else mix(cols[1], cols[2], (i - 8) / 7)
    pal = b''.join(struct.pack('<H', 0x8000 | sum((max(0, min(255, int(c))) >> 3) << (5 * n) for n, c in enumerate(shade(i)))) for i in range(16))
    xoff, yoff = page.place(8, 1); page.rows[yoff][xoff:xoff + 8] = bytes((2 * i) | (2 * i + 1) << 4 for i in range(8))
    p = page.palette(pal); u = lambda i: [xoff * 2 + i, yoff]
    n = max(3, min(r.get('count', wg_fx.RING_N), 24)); ri, ro, zi, zo = (r.get(x, 0) for x in ('innerR', 'outerR', 'innerZ', 'outerZ'))
    part = r.get('r69', 50) / 100; rings = ((ri, zi), (ri + (ro - ri) * part, zi + (zo - zi) * part), (ro, zo))
    verts = [[int(round(c * k)) for c in (rad * math.sin(math.tau * i / n), rad * math.cos(math.tau * i / n), z)] for rad, z in rings for i in range(n)]
    timed = wg_fx.lasts(r) < 10000; levels = LEVELS if timed else 1; faces = []
    for level in range(levels):
        tint = (int(128 * (1 - level / levels)),) * 3
        for i in range(n):
            j = (i + 1) % n
            for band, (a, b) in enumerate(((0, 8), (8, 15))):
                if part == band: continue      # the middle is on this band's other edge: nothing to draw
                v = [band * n + i, band * n + j, band * n + n + i, band * n + n + j]; uv = [u(a), u(a), u(b), u(b)]
                for o in ((0, 1, 2, 3), (1, 0, 3, 2)):      # seen from both sides
                    faces.append((dict(v=[v[x] for x in o], uv=[uv[x] for x in o], blend=bool(r.get('semiTrans')), abr=r.get('abr', 0), bone=level, tint=tint), p))
    bones = [dict(parent=-1, verts=verts, pos=[0, 0, 0]) for _ in range(levels)]
    zero = (0, 0, 0); one = (4096, 4096, 4096); clip = []; law = wg_fx.spec(r)
    for age in range(0, min(wg_fx.lasts(r), LONG) + 2, 2):
        g = wg_fx.glow(r, age) if min(dcbfx.state(law, age)[2]) > 0 else 0; now = min(int((1 - g) * levels), levels - 1) if g > 0 else -1
        clip.append([(zero, zero, one if level == now else zero) for level in range(levels)])
    return bones, faces, clip + [[(zero, zero, zero)] * levels]


def lit_up(events):
    """-> {model id: the registers of the script's model effects that are made dark and light up} (fadeMode 2 or 3 with a speed over 0)"""
    return {r.get('id'): r for t, ev, i, kind, r in events if ev == 'create' and kind == 'model' and not r.get('brightness', 255)
            and r.get('fadeMode') in (2, 3) and r.get('speed', 0) > 0}


def model_of(dark, base):
    """-> wg_fx.model_of (BASE) with the models of DARK (lit_up) made as a ring that goes out is: LEVELS of each, the darkest first, shown in
    turn by a clip as bright as the effect is at each age (wg_fx.glow). BASE gives one of no brightness no colour at all, and it never shows"""
    def make(epak, sub, page, k, textures=None, brightness=255):
        if sub not in dark: return base(epak, sub, page, k, textures, brightness)
        bones, faces, clip = base(epak, sub, page, k, textures, 255); n = len(bones); r = dark[sub]; zero = (0, 0, 0); one = (4096, 4096, 4096)
        out = [dict(bo, parent=bo['parent'] + level * n if bo['parent'] >= 0 else -1) for level in range(LEVELS) for bo in bones]
        shaded = [(dict(f, bone=f['bone'] + level * n, tint=(int(128 * (level + 1) / LEVELS),) * 3), pal) for level in range(LEVELS) for f, pal in faces]
        frames = []
        for age in range(0, min(wg_fx.lasts(r), LONG) + 2, 2):
            g = wg_fx.glow(r, age); now = min(max(math.ceil(g * LEVELS) - 1, 0), LEVELS - 1) if g > 0 else -1
            own = clip[age // 2 % len(clip)] if clip else [([c / k for c in bo['pos']], zero, one) for bo in bones]
            frames.append([(pos, rot, size if level == now else zero) for level in range(LEVELS) for pos, rot, size in own])
        return out, shaded, frames + [[(zero, zero, zero)] * len(out)]
    return make
