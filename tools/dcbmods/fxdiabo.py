"""The effect models of Diaboromon's Digital Card Battle attacks (diaboromon.py): wg_fx.py's and fximpact.py's makers with the laws its five
scripts need and the others' didn't, each read from dcb_decomp and put on those modules for the build only (fximpact.swapped).

 - main/model/effect_object.c, tickEffectMotion: every mode is one of seven motions (here the linear one, 1, the hop, 2, and the wave on y, 4)
   with what its period's end does; none stops at its target, a hop adds -v t + v t^2 / 56 to y, modes 82-89 stay where the period's end finds
   them and fade as 69-75 do, and a mode over 90 waits wavePhase ticks unseen and then is that mode less 100 (tickEffectStartDelay).
 - updateEffectBrightness: a sprite, a ring or a model starts at the brightness it is made with, fadeMode 2 adds its speed every tick from the
   first one on (a negative one fades it before its period is over), and it is not drawn at 0 (sug_sprite_effect.c, effect_prims.c).
 - sugseg/effect/sug_effect_script.c, SUG_detachEffectToWorld: an effect hung from another one is left where that one has it, on its own.
 - sugseg/effect/sug_fade_rect.c: a screen rectangle goes from its first colour to its second by its rate a tick; mode 1 goes back again.
 - a sprite sheet's texels count from its texture page's edge, not from its TIM's (sug_sprite.c): Inferno Missile's burst sits 96 texels in.
Not carried over: DCB's lights and its camera's moves, the screen's echo (scrCopyMode) and the fighter going dark (shadeClut) of Lost Paradise,
a sprite's mirror (flipY) and its dimmer brightness, and a model's fade in."""
import contextlib, math
import dcb2dw3 as D, dcbfx, fximpact, fxflock, fxparts, fxpage, fxsheet, pak, wg_fx
from fximpact import swapped

LINEAR = (1, 11, 12, 13, 29, 30, 31, 50, 57, 63, 70, 76, 83)      # tickEffectMotion's first moving list; the hop's modes are these + 1, the y wave's + 3
DETACH = {1123: range(80, 114)}      # Inferno Missile's bursts: hung from a ray and detached the tick both are turned on
# Lost Paradise's bursts on the fighter's bones: each is left where its bone is when it is turned on (a bone of its own for each bone they sit on
# would be too many), and one of each two is made
PIN = {1125: range(15, 35, 2)}
SKIP = {1125: range(16, 35, 2)}
MANY = {1123: 24, 1124: 8, 1125: 8, 435: 8, 412: 8}      # fxflock's, a script
STEP = {1124: 4, 435: 3}      # and the ticks one of its meshes stays, where 2 would make too many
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


def prepared(sub, events, body=None, epak=None):
    """a script's events (fxrun.run's) with each effect's registers shaped, the detached ones put where they are left and a start delay served.
    BODY (wg_fx.build's) and EPAK: for the script's PIN"""
    made = {}; out = []
    for t, ev, i, kind, r in events:
        if i in SKIP.get(sub, ()) and ev in ('create', 'on', 'off', 'start'): continue
        if ev in ('create', 'start') and r is not None and 'timed' not in r:
            r['fxkind'] = kind; shaped(r)
            if ev == 'create' and i in DETACH.get(sub, ()) and r.get('source') == -1 and r.get('target') in made:
                up = made[r['target']]; turn = D.mat_zyx([up.get('rot.' + a, 0) for a in 'xyz']); size = [up.get('scale.' + a, 4096) / 4096 for a in 'xyz']
                moved(r, [[c * s for c, s in zip(row, size)] for row in turn], [up.get('pos.' + a, 0) for a in 'xyz'])      # turned and sized as the ray starts
            if ev == 'create': made[i] = r
        if ev == 'on' and body and i in PIN.get(sub, ()) and made.get(i, {}).get('target', -1) >= 0:
            m = body(made[i]['target'], t + wg_fx.CLIP_AT); moved(made[i], m, [row[3] for row in m])
            runs = [f[0] for f in wg_fx.sprite_sheet(epak, fxpage.Page(), made[i].get('id'))]
            if fxsheet.loop(epak, made[i].get('id')) < 0: made[i]['shown'] = sum(runs)      # its sheet plays once: over then
        if ev == 'on' and made.get(i, {}).get('delay'): t += made[i]['delay']
        out.append((t, ev, i, kind, r))
    return sorted(out, key=lambda e: e[0])


def spec(r): return dict(SPEC(r), arc=r.get('arc'), stop=r.get('stop'), free=r.get('fxkind') is not None)


def state(s, t):
    """fximpact.state without the stop at the target, with the hop, and still once a mode 82-89's period is over"""
    if s.get('stop'): t = min(t, s['stop'] + 1)
    pos, rot, scale = STATE(s, t)
    if s.get('free') and s['mode'] == 70:
        d = [s['pos2'][a] - s['pos'][a] for a in range(3)]; n = math.sqrt(sum(c * c for c in d)) or 1.0; far = s['speed'] * t + s.get('acc', 0) * t * t
        wave = pos[1] - min(max(s['pos'][1] + d[1] / n * min(far, n), -1e9), 1e9) if s.get('wave') else 0
        pos = [s['pos'][a] + d[a] / n * far for a in range(3)]; pos[1] += wave
    if s.get('arc'): pos[1] += -s['arc'] * t + s['arc'] * t * t / 56
    return pos, rot, scale


def level(r, t):
    """DCB's brightness (0-256) of an effect T ticks in"""
    first = r.get('brightness', 255); speed = r.get('speed', 0); period = r.get('period', 0) if r.get('timed') else 0
    clamp = lambda v: max(0, min(256, v)); rise = speed if r.get('fadeMode') == 2 else 0
    if not period or t <= period: return clamp(first + rise * t)
    return clamp(clamp(first + rise * period) - abs(speed) * (t - period))


def glow(r, t):
    """wg_fx.glow from DCB's brightness: 1 while it is as bright as it starts or brighter (a sprite's size here)"""
    if r.get('fxkind') in (None, 'streaks', 'trail'): return wg_fx_glow(r, t)
    return max(0.0, min(1.0, level(r, t) / (r.get('brightness', 255) or 256)))


def lasts(r):
    """ticks an effect shows: until its brightness is 0 for good"""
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


@contextlib.contextmanager
def laws(sub, body=None, epak=None):
    """wg_fx and fximpact with this file's laws, for the script SUB"""
    every = dict.fromkeys(MANY, LINES[sub])
    with swapped(wg_fx, run=lambda path, s: prepared(s, RUN(path, s), body, epak), spec=spec, glow=glow, lasts=lasts, tim=tim, textured_ring=textured_ring,
                 BURSTS=every, FACING=tuple(MANY)), \
         swapped(fximpact, events=lambda path, s, still=None: prepared(s, EVENTS(path, s, still)), spec=spec, state=state, BURSTS=every,
                 FACING=tuple(MANY), MANY=MANY[sub]), \
         swapped(dcbfx, state=state), swapped(fxflock, MANY=MANY[sub], STEP=STEP.get(sub, fxflock.STEP)), swapped(fxparts, streaks=streaks):
        yield


def attacker(script_pak, sub, epak, out, k, shift, enemy, body, small=None):
    """wg_fx.build for the attacker's scripts (1123, 1124, 1125)"""
    with laws(sub, body, epak):
        r = wg_fx.build(script_pak, sub, epak, out, k, shift, enemy, body, small)
        r['flashes'] = flashes(wg_fx.run(script_pak, sub), wg_fx.CLIP_AT)
    return r


def struck(script_pak, sub, epak, out, k=fximpact.SIZE):
    """fximpact.build for the scripts of the one that is hit (435, 412)"""
    with laws(sub):
        r = fximpact.build(script_pak, sub, epak, out, k)
        r['flashes'] = flashes(fximpact.events(script_pak, sub), wg_fx.CLIP_AT)
    return r


MAKERS = {1123: attacker, 1124: attacker, 1125: attacker, 435: struck, 412: struck}
