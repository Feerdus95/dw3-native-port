"""More of Digital Card Battle's effect laws, for what fxrun.run tells of a script, each read from dcb_decomp.

main/model/effect_object.c: a mode of 91 or more waits its wavePhase in ticks, hidden, and then runs as the mode 100 under it
(restartEffectMotion, tickEffectStartDelay); mode 56 stays where it is made and is hidden once its period is over (tickEffectMotion sets
`suspended`, as for 57-62). sugseg/effect/sug_model_effect.c: a model whose mTexAnim was never set (0) plays its own .tam (fximpact.py's law,
here for an attacker's script too). sugseg/effect/sug_fade_rect.c: a screen fade goes from its first colour to its second at RATE a tick and,
by its variant, stays there (0), comes back (1), is never drawn (2) or goes to and fro until it is turned off (3).
sugseg/battle/sug_sprite.c: a sprite sheet's frame has a shade of its own (128 as drawn), which is how a sheet fades its last frame out.
main/model/effect_object.c again: a moving effect has no end to its line (updateEffectLinearMotion: speed x t + accel x t x t along pos -> pos2,
for as long as it is there) and is turned about z, then y, then x (gfx/transform.c), and main/model/effect_prims.c: a ring's three colours are the registers as they are, nothing where the script
set none (wg_fx.textured_ring takes an unset one for full).
A Digimon's module puts run() in fxrun.run's place while it builds (fximpact.swapped), so wg_fx, fximpact and dcbattacks all read the same,
and sprite_sheet() and sprite_frame() in wg_fx's."""
import math, struct
import dcb2dw3 as D, dcbfx, fximpact, fxrun, fxsheet, rigfit, todcbm, wg_fx
from fxpage import put, tim

RUN = fxrun.run      # the script's own telling


MOVED = ('model', 'ring', 'sprite', 'streaks', 'sphere', 'trail', 'object')      # the effects tickEffectMotion moves: the registers of its laws are theirs


def laws(events):
    """EVENTS (fxrun.run's) with each effect's start delay, mode 56's end and the models' own texture frames. One that grows from nothing starts
    from next to nothing and one that shrinks to nothing ends when a side of it gets there, so that no bone is ever hidden by its parent's
    size alone (fximpact.events' own care, and wg_fx.build's with what it hides)"""
    made = {}; out = []
    for t, ev, i, kind, r in events:
        if ev == 'create' and kind in MOVED:
            made[i] = r
            if kind == 'model': r.setdefault('mTexAnim', 0)
            if r.get('mode', 0) >= 91: r['delay'] = r.get('wavePh', 0); r['mode'] -= 100
            for a in 'xyz':
                if not r.get('scale.' + a) and r.get('scale2.' + a, 0) > 0: r['scale.' + a] = 1
            if kind == 'ring' and r.get('primKind') == 13: r.update({c: r.get(c, 0) for c in ('r1', 'g1', 'b1')})
        elif ev == 'on' and i in made:
            r = made[i]; t += r.get('delay', 0)
            gone = [-(-r.get('scale.' + a, 0) // -r['scStep.' + a]) for a in 'xyz' if r.get('scStep.' + a, 0) < 0 and r.get('scale.' + a, 0) > 0 >= r.get('scale2.' + a, 0)]
            if r.get('mode') == 56 and r.get('period'): gone.append(r['period'] + 1)
            if gone: out.append((t + min(gone), 'off', i, kind, None))
        out.append((t, ev, i, kind, r))
    return sorted(out, key=lambda e: e[0])


def run(path, sub, limit=20000): return laws(RUN(path, sub, limit))


def flown(s, t, law=dcbfx.state):
    """dcbfx.state, a moving effect going on past POS2, and its turn the way DW3 makes one: DCB turns an effect about z, then y, then x
    (libgte's RotMatrix in updateTransformMatrix) and DW3 a bone about x first, so a ring laid flat that spins in its own plane would tumble"""
    pos, rot, scale = law(s, t)
    if sum(1 for c in rot if c % 4096) > 1: rot = list(todcbm.euler_zyx(rigfit.tr(D.mat_zyx([-c for c in rot]))))
    if s['mode'] == 70:
        d = [s['pos2'][a] - s['pos'][a] for a in range(3)]; n = math.sqrt(sum(c * c for c in d)); far = s['speed'] * t + s.get('acc', 0) * t * t
        if n: pos = [s['pos'][a] + d[a] / n * far for a in range(3)]
    return pos, rot, scale


def struck(s, t, law=fximpact.state): return law(s, t, flown)      # fximpact's own law over it


def flashes(phases, lead):
    """-> [(tick, ticks it takes to come, (r, g, b))] for dcbscript.build: the screen fades among PHASES (wg_fx.instances), each in the brighter
    of its two colours and as long as wg_fx.build's own flashes (a quarter of DCB's way in: the script takes three times that to go out). One that
    starts lit (its first colour the bright one) comes at once in DCB; one that goes to and fro is a flash each time it is lit. LEAD: wg_fx.CLIP_AT.
    A flash still under way when the next comes is cut short (the game draws one at a time), and none is left to go out after the fade is over"""
    rows = []
    for p in phases:
        if p['kind'] != 'fadeRect': continue
        r = p['regs']; mode = r.get('variant', 0); rate = max(r.get('rate', 16), 1); start = p['start'] + lead; end = p['end'] + lead
        a, b = (tuple(max(0, min(255, r.get(c + n, 0))) for c in 'rgb') for n in '01'); lit = sum(a) > sum(b)
        if mode == 2 or not any(a + b): continue
        n = max(4, 255 // rate // 4); way = -(-max(abs(x - y) for x, y in zip(a, b)) // rate)      # the ticks from one colour to the other
        if mode != 3: rows.append((start, n, a if lit else b)); continue
        n = max(1, min(n, way // 2))
        for peak in range(start + (0 if lit else way), max(end - 3 * n, start + 1), 2 * max(way, 1)): rows.append((max(peak - n, start), n, a if lit else b))
    rows.sort(); out = []
    for at, (t, n, rgb) in enumerate(rows):
        room = (rows[at + 1][0] - t) // 4 if at + 1 < len(rows) else n
        if min(n, room) > 0: out.append((t, min(n, room), rgb))
    return out


def sprite_sheet(pak_path, page, sub=None, small=0):
    """wg_fx.sprite_sheet with a frame's texels put in the page once however many frames show them, each frame's shade kept over its blend
    mode (attr | shade << 8, for sprite_frame), and the frames a sheet that ends ends in black with left out of it"""
    b = open(pak_path, 'rb').read(); c = fxsheet.chunk(b, sub); a = b[c[2]:c[2] + c[3]]
    count = struct.unpack_from('<i', a, 0x14)[0]; sheet_y = struct.unpack_from('<H', a, 0x22)[0]
    pals, rows, _ = tim(pak_path, c[1]); frames = []; there = {}
    for n in range(count):
        dur, u0, u1, v0, v1, w, h, attr, shade, row = struct.unpack_from('<i4B2hh2B', a, 0x24 + 20 * n)
        bw = (w + 1) // 2; x = min(u0, u1) // 2; top = min(v0, v1) - sheet_y; cut = (x, bw, top, h)
        if cut not in there: there[cut] = put(page, [line[x:x + bw] for line in rows[top:top + h][::1 + small]])
        u, v = there[cut]; p = page.palette(pals[min(row, len(pals) - 1)])
        frames.append((dur, w, h, max(attr, 0) & 3 | shade << 8, fxsheet.corners(u, v, w, h >> small, u1 < u0, v1 < v0), p))
    while fxsheet.loop(pak_path, sub) < 0 and len(frames) > 1 and not frames[-1][3] >> 8: frames.pop()
    return frames


def sprite_frame(f, k, base=wg_fx.sprite_frame):
    """wg_fx.sprite_frame, as dark as the frame's shade says"""
    bo, faces, clip = base(f, k)
    for face, _ in faces: face['tint'] = tuple(c * (f[3] >> 8) // 128 for c in face['tint'])
    return bo, faces, clip
