"""Digital Card Battle's streak particles that spin (createStreakParticles with a spin: dcb_decomp main/model/effect_prims.c), for wg_fx.py.

fxparts.streaks gives each line its tilt inside the spread and no more, which is the whole law without a spin. With one, DCB also turns each
particle about the effect's own z (evenly round it for patterns 0 and 3, by chance for the others) and lifts it off that axis by the spin
(or by chance up to it, patterns 2 and 5): the lines start round the axis, not on it.

DCB makes an effect's matrix with libgte's RotMatrix, the turn about z first, then y, then x; DW3's keys (and dcb2dw3.mat_zyx) turn about x first.
One angle is the same either way, two or three are not: xyz() gives the angles DW3 needs for DCB's turn."""
import dcb2dw3 as D, fxparts, todcbm


def xyz(rot):
    """DCB's three angles of an effect (Rx * Ry * Rz) -> the angles that make the same turn as DW3 reads them (Rz * Ry * Rx)"""
    if sum(1 for a in rot if a % 4096) < 2: return tuple(rot)
    mm = lambda A, B: [[sum(A[i][k] * B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
    x, y, z = (D.mat_zyx([a if n == i else 0 for n in range(3)]) for i, a in enumerate(rot))
    return todcbm.euler_zyx(mm(mm(x, y), z))


def streaks(page, r, live, ages, sizes, k, rng, most, thick=3.0, stretch=1.0, base=fxparts.streaks):
    """fxparts.streaks, its own for an effect without spin; THICK is thinner than its 5: DW3 shows these from nearer than DCB does"""
    spin = r.get('spin', 0)
    if not spin: return base(page, r, live, ages, sizes, k, rng, most, thick, stretch)
    import wg_fx as W
    frames = max(r.get('frames', 1), 1); limit = (r.get('period', 0) + frames - 1) // frames * frames
    count = min(r.get('streaks', 0), limit); kept = {i * count // min(count, most) for i in range(min(count, most))}
    way = -1 if r.get('reverse') else 1; long = max(r.get('length', 1), 1) * stretch * k * way; uv, pal = W.white(page)
    rgb = [tuple(r.get(c + n, 0) for c in 'rgb') for n in '01']; step = [int((b - a) / frames) for a, b in zip(*rgb)]
    zero = (0, 0, 0); one = (4096, 4096, 4096); out = []; size = max(next((s for s, on in zip(sizes, live) if on), 4096), 1)
    pattern = r.get('pattern', 0); which = pattern % 3
    for i in range(count):
        speed = rng.randrange(max(r.get('speedRng', 1), 1)) + 1; turn = [0, 0, 0]
        if pattern < 3: turn = [rng.randrange(max(r.get(n, 1), 1)) - r.get(n, 1) // 2 for n in ('spreadY', 'spreadX')] + [0]
        turn[2] = i * 4096 // count if which == 0 else rng.randrange(4096); up = spin if which < 2 else rng.randrange(spin); turn = xyz(turn)
        if i not in kept: continue
        m = D.mat_zyx(turn); keys = []
        for t, age in enumerate(ages):
            f = age + i; z = 0
            if live[t] and age >= 0 and f < limit: z = speed * (f % frames); z = (speed * frames - z if way < 0 else z) + r.get('zOff', 0)
            pos = [(m[j][1] * up + m[j][2] * z) * k for j in range(3)]; shown = live[t] and 0 <= age and f < limit and max(abs(c) for c in pos) <= 32000
            keys.append((tuple(int(round(c)) for c in pos) if shown else zero, tuple(c % 4096 for c in turn), one if shown else zero))
        mid = (i + limit) // 2 if limit <= frames else frames // 2
        tint = W.tinted([a + s * mid for a, s in zip(rgb[0], step)] if not r.get('kind') else [(a + b) / 2 for a, b in zip(*rgb)])
        w = thick * k * 4096 / size; bo, faces, _ = W.shape([W.quad([[int(c) for c in v] for v in ((-w, 0, 0), (w, 0, 0), (-w, 0, long), (w, 0, long))], uv, pal, tint)])
        out.append((keys, bo[0], faces))
    return out
