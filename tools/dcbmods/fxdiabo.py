"""The effect models of Diaboromon's Digital Card Battle attacks (diaboromon.py): wg_fx.py's and fximpact.py's makers with what its five
scripts need and the others' didn't, put on those modules for the build only (fximpact.swapped).

How its models, rings and sprites move, wait, fade and are taken off what they hang from is not a law written here: fxvm.py plays each script
in the game's own machine and every effect is as it has it tick by tick, a model's clip too (Inferno Missile's swirl holds its first key
190 ticks). What is still read from dcb_decomp here:
 - main/gfx/transform.c, updateTransformMatrix: an effect's turn is libgte's RotMatrix, x of y of z, where a DW3 bone's is z of y of x.
 - main/model/effect_object.c, tickEffectMotion and tickEffectStartDelay, for the streaks and the trails: the modes' motions (the linear one,
   the hop, the wave on y), none stopping at its target, and a mode over 90 waiting wavePhase ticks unseen.
 - sugseg/effect/sug_fade_rect.c: a screen rectangle goes from its first colour to its second by its rate a tick; mode 1 goes back again.
 - a sprite sheet's texels count from its texture page's edge, not from its TIM's (sug_sprite.c): Inferno Missile's burst sits 96 texels in.
Not carried over: DCB's lights, the screen's echo (scrCopyMode) and the fighter going dark (shadeClut) of Lost Paradise, a sprite's mirror
(flipY) and its dimmer brightness (it is drawn smaller instead), and a model's or a ring's fading: it is whole until it is too faint to see."""
import contextlib, math
import dcbfx, fximpact, fxflock, fxparts, fxpage, fxsheet, fxvm, pak, wg_fx
from fximpact import swapped

LINEAR = (1, 11, 12, 13, 29, 30, 31, 50, 57, 63, 70, 76, 83)      # tickEffectMotion's first moving list; the hop's modes are these + 1, the y wave's + 3
# Lost Paradise's bursts on the fighter's bones: each is left where its bone is when it is turned on (a bone of its own for each bone they sit on
# would be too many), and one of each two is made
PIN = {1125: range(15, 35, 2)}
SKIP = {1125: range(16, 35, 2)}
MANY = {1123: 24, 1124: 8, 1125: 8, 435: 8, 412: 8}      # fxflock's, a script
STEP = {1124: 4, 435: 3}      # and the ticks one of its meshes stays, where 2 would make too many
# the least brightness (of DCB's 256) of each band a fading model is drawn in (fxvm.events): Tentacle Bug's burst at full hides the fighter whole
EDGES = {1123: (180, 105, fxvm.FAINT), 1124: (180, 105, fxvm.FAINT)}
LINES = {1123: 0.6, 1124: 1.0, 1125: 0.07, 435: 0.085, 412: 0.25}      # the share of a streak effect's lines that is drawn (a bone each)
SPEC, STATE, EVENTS, RUN, TIM, RING, STREAKS = fximpact.spec, fximpact.state, fximpact.events, wg_fx.run, wg_fx.tim, wg_fx.textured_ring, fxparts.streaks


def shaped(r):
    """an effect's registers the way wg_fx reads them: its motion as mode 70 or none, with what the mode says besides"""
    mode = r.get('mode', 0)
    if mode >= 91: r['delay'] = max(r.get('wavePh', 0), 0); mode -= 100
    r['timed'] = 69 <= mode <= 75 or 82 <= mode <= 89
    if 82 <= mode <= 89: r['stop'] = r.get('period', 0)
    if r.get('moveSpeed') and mode - 1 in LINEAR: r['arc'] = r['moveSpeed']; mode = 70
    if r.get('moveSpeed') and mode - 3 in LINEAR: r['waveY'] = tuple(r.get(n, 0) for n in ('wavePh', 'waveAmp', 'waveF', 'moveSpeed')); mode = 70
    r['mode'] = 70 if mode in LINEAR else 0
    for a in 'xyz':      # from nothing or down to nothing: next to nothing, so that no bone is hidden by its parent's size alone (fximpact.events)
        for one, other in (('scale.', 'scale2.'), ('scale2.', 'scale.')):
            if not r.get(one + a) and r.get(other + a, 0) > 0: r[one + a] = 1
    return r


def moved(r, turn, to):
    """an effect's two places taken out of a space of its own: TURN's columns times each, plus TO"""
    for p in ('pos', 'pos2'):
        at = [r.get(p + '.' + a, 0) for a in 'xyz']
        for n, a in enumerate('xyz'): r[p + '.' + a] = round(to[n] + sum(turn[n][j] * at[j] for j in range(3)))
    r['target'] = -1; r['source'] = 0


def prepared(sub, events, body=None, epak=None, shot=None, struck=False):
    """a script's events (fxrun.run's) with each effect's registers shaped, its objects as the machine has them (SHOT: fxvm.py) and, for the
    others, a start delay served. BODY (wg_fx.build's) and EPAK: for the script's PIN"""
    made = {}; out = []; kept = set(PIN.get(sub, ())) | set(SKIP.get(sub, ()))
    for t, ev, i, kind, r in events:
        if i in SKIP.get(sub, ()) and ev in ('create', 'on', 'off', 'start') and kind == 'sprite': continue
        if ev in ('create', 'start') and r is not None and 'timed' not in r:
            r['fxkind'] = kind; shaped(r)
            if ev == 'create': made[i] = r
        if ev == 'on' and body and i in PIN.get(sub, ()) and made.get(i, {}).get('target', -1) >= 0:
            m = body(made[i]['target'], t + wg_fx.CLIP_AT); moved(made[i], m, [row[3] for row in m])
            runs = [f[0] for f in wg_fx.sprite_sheet(epak, fxpage.Page(), made[i].get('id'))]
            if fxsheet.loop(epak, made[i].get('id')) < 0: made[i]['shown'] = sum(runs)      # its sheet plays once: over then
        if ev == 'on' and made.get(i, {}).get('delay') and (not shot or i in kept or kind not in fxvm.KINDS): t += made[i]['delay']
        out.append((t, ev, i, kind, r))
    out.sort(key=lambda e: e[0])
    return fxvm.events(shot, out, kept, EDGES.get(sub, (fxvm.FAINT,)), not struck, ('model',)) if shot else out


def spec(r): return dict(SPEC(r), arc=r.get('arc'), stop=r.get('stop'), free=r.get('fxkind') is not None, rec=r.get('rec'))


def state(s, t):
    """the effect as the machine has it (fxvm.Rec); else fximpact.state without the stop at the target, with the hop, and still once a mode
    82-89's period is over"""
    if s.get('rec'): return s['rec'].at(t)[:3]
    if s.get('stop'): t = min(t, s['stop'] + 1)
    pos, rot, scale = STATE(s, t)
    if s.get('free') and s['mode'] == 70:
        d = [s['pos2'][a] - s['pos'][a] for a in range(3)]; n = math.sqrt(sum(c * c for c in d)) or 1.0; far = s['speed'] * t + s.get('acc', 0) * t * t
        wave = pos[1] - min(max(s['pos'][1] + d[1] / n * min(far, n), -1e9), 1e9) if s.get('wave') else 0
        pos = [s['pos'][a] + d[a] / n * far for a in range(3)]; pos[1] += wave
    if s.get('arc'): pos[1] += -s['arc'] * t + s['arc'] * t * t / 56
    return pos, list(fxvm.turn(rot)), scale


def level(r, t):
    """DCB's brightness (0-256) of an effect T ticks in"""
    first = r.get('brightness', 255); speed = r.get('speed', 0); period = r.get('period', 0) if r.get('timed') else 0
    clamp = lambda v: max(0, min(256, v)); rise = speed if r.get('fadeMode') == 2 else 0
    if not period or t <= period: return clamp(first + rise * t)
    return clamp(clamp(first + rise * period) - abs(speed) * (t - period))


def glow(r, t):
    """wg_fx.glow from DCB's brightness: 1 while it is as bright as it starts or brighter (a sprite's size here)"""
    if r.get('rec'): return max(0.0, min(1.0, r['rec'].at(t)[3] / (r.get('brightness', 255) or 256))) if t < r['rec'].n else 0.0
    if r.get('fxkind') in (None, 'streaks', 'trail'): return wg_fx_glow(r, t)
    return max(0.0, min(1.0, level(r, t) / (r.get('brightness', 255) or 256)))


def lasts(r):
    """ticks an effect shows: until its brightness is 0 for good"""
    if r.get('rec'): return r['rec'].n
    if r.get('fxkind') in (None, 'streaks', 'trail'): return wg_fx_lasts(r)
    return min(r.get('shown', 10000), next((t for t in range(1, 600) if level(r, t) <= 0 and level(r, t + 1) <= 0), 10000))


wg_fx_glow, wg_fx_lasts = wg_fx.glow, wg_fx.lasts


def tim(pak_path, sub):
    """fxpage.tim with each row padded up to its texture page's edge, where a sprite sheet's texels count from"""
    pals, rows, wide = TIM(pak_path, sub); b = open(pak_path, 'rb').read(); c = next(c for c in pak.chunks(b) if c[0] == 5 and c[1] == sub)
    t = b[c[2]:c[2] + c[3]]; x = int.from_bytes(t[12 + int.from_bytes(t[8:12], 'little'):][:2], 'little') % 64 * 2
    return pals, [bytes(x) + row for row in rows] if x else rows, wide + x


def textured_ring(r, pak_path, page, k):
    """wg_fx.textured_ring, a strip of the page for each TIM the script's rings use (Lost Paradise has two)"""
    strips = page.__dict__.setdefault('strips', {}); page.__dict__.pop('strip', None)
    if r['uploaded'] in strips: page.strip = strips[r['uploaded']]
    made = RING(r, pak_path, page, k); strips[r['uploaded']] = page.strip
    return made


def flashes(events, clip_at):
    """-> [(tick, frames, (r, g, b))] for dcbscript.build: the script's screen rectangles as the port's flashes, in over FRAMES and out over
    three times that. One that starts bright is DCB's flash: its fall is FRAMES x 4. One that rises takes FRAMES to rise, in the colour it gets to
    (the script may end before it is there); a half-blended one adds half its colour, and one that darkens (abr 2) is left out"""
    out = {}
    for p in wg_fx.instances(events)[0]:
        r = p['regs']
        if p['kind'] != 'fadeRect' or r.get('abr') == 2: continue
        a, b = (tuple(r.get(c + n, 0) for c in 'rgb') for n in '01'); step = max(r.get('rate', 16), 1); on = max(p['end'] - p['start'], 1)
        ticks = min(-(-255 // step), on); rises = max(b) > max(a)
        part = min(1.0, step * ticks / 255) if rises else 0.5 if r.get('abr', 0) == 0 else 1.0
        n = max(2, ticks // (1 if not rises else 2 if r.get('variant') == 1 else 1) if rises else ticks // 4)
        row = (n, tuple(int(c * part) for c in (b if rises else a))); at = p['start'] + clip_at
        if at not in out or out[at][0] < n: out[at] = row
    return [(t, n, colour) for t, (n, colour) in sorted(out.items())]


def streaks(page, r, live, ages, sizes, k, rng, most, thick=5.0, stretch=1.0):
    """fxparts.streaks with a share of the effect's own lines for the most it draws"""
    return STREAKS(page, r, live, ages, sizes, k, rng, max(2, round(r.get('streaks', 0) * most)), thick, stretch)


def ring_of(r, page, k, base=wg_fx.ring_of):
    """wg_fx.ring_of, a ring with an inner radius being DCB's band from it to the outer one (buildRingEffectMesh), not a disc filled to its
    centre: Inferno Missile's muzzle circle and the floor ring of the hit are thin circles there"""
    (bone,), faces, clip = base(r, page, k); ri, zi = r.get('innerR', 0), r.get('innerZ', 0); n = wg_fx.RING_N; out = []
    if not ri: return [bone], faces, clip
    verts = bone['verts'] + [[int(round(c * k)) for c in (ri * math.cos(math.tau * i / n), ri * math.sin(math.tau * i / n), zi)] for i in range(n)]
    for f, pal in faces:      # the centre's fan becomes the band from the inner circle (the vertices after the outer one's) to the middle one
        if 0 not in f['v']: out.append((f, pal)); continue
        at = f['v'].index(0); a, b = f['v'][(at + 1) % 3], f['v'][(at + 2) % 3]; u0, ua, ub = (f['uv'][(at + x) % 3] for x in range(3))
        out += [(dict(f, v=[a + 2 * n, a, b], uv=[u0, ua, ub]), pal), (dict(f, v=[a + 2 * n, b, b + 2 * n], uv=[u0, ub, u0]), pal)]
    return [dict(bone, verts=verts)], out, clip


LEVEL = (1125,)      # scripts whose camera looks down on their sprites: the two upright planes seen from above are a thin cross


def sprite_frame(f, k):
    """wg_fx.sprite_frame with a third, level plane"""
    dur, w, h, attr, uv, p = f; x, y = 2 * w * k, 2 * h * k
    a = [[int(c) for c in v] for v in ((-x, -y, 0), (x, -y, 0), (-x, y, 0), (x, y, 0))]
    return fxpage.shape([fxpage.quad([[v[n] for n in o] for v in a], uv, p, (90, 90, 90), max(attr, 0) & 3) for o in ((0, 1, 2), (2, 1, 0), (0, 2, 1))])


@contextlib.contextmanager
def laws(sub, pak_path, body=None, epak=None, struck=False):
    """wg_fx and fximpact with this file's laws, for the script SUB of the F entry PAK_PATH"""
    every = dict.fromkeys(MANY, LINES[sub]); shot = fxvm.take(pak_path, sub, struck)
    with swapped(wg_fx, run=lambda path, s: prepared(s, RUN(path, s), body, epak, shot), spec=spec, glow=glow, lasts=lasts, tim=tim, textured_ring=textured_ring,
                 model_of=fxvm.model_of(shot, wg_fx.model_of), BURSTS=every, FACING=tuple(MANY),
                 sprite_frame=sprite_frame if sub in LEVEL else wg_fx.sprite_frame, ring_of=ring_of), \
         swapped(fximpact, events=lambda path, s, still=None: prepared(s, EVENTS(path, s, still), shot=shot, struck=True), spec=spec, state=state, BURSTS=every,
                 FACING=tuple(MANY), MANY=MANY[sub]), \
         swapped(dcbfx, state=state), swapped(fxflock, MANY=MANY[sub], STEP=STEP.get(sub, fxflock.STEP)), swapped(fxparts, streaks=streaks):
        yield


def attacker(script_pak, sub, epak, out, k, shift, enemy, body, small=None):
    """wg_fx.build for the attacker's scripts (1123, 1124, 1125)"""
    with laws(sub, script_pak, body, epak):
        r = wg_fx.build(script_pak, sub, epak, out, k, shift, enemy, body, small)
        r['flashes'] = flashes(wg_fx.run(script_pak, sub), wg_fx.CLIP_AT)
    return r


def struck(script_pak, sub, epak, out, k=fximpact.SIZE):
    """fximpact.build for the scripts of the one that is hit (435, 412)"""
    with laws(sub, script_pak, struck=True):
        r = fximpact.build(script_pak, sub, epak, out, k)
        r['flashes'] = flashes(fximpact.events(script_pak, sub), wg_fx.CLIP_AT)
    return r


MAKERS = {1123: attacker, 1124: attacker, 1125: attacker, 435: struck, 412: struck}
