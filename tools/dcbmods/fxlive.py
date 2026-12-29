"""Digital Card Battle's effect scripts that steer their effects while they play, for wg_fx.py and fximpact.py: fxrun.run with more of the
script's own laws, each read from dcb_decomp (sugseg/effect/sug_effect_script.c, main/model/effect_object.c, sugseg/effect/sug_fade_rect.c).

  sin, cos       register 1 = rsin(angle) * radius / 4096 (events 12/1 and 12/2). mscd.py names that register r1, as the colour: here it is `acc`;
  getLive        the effect's place, turn and size as they are now, the rest as it was made (SUG_getEffectParams, live);
  startFx        the effect starts again from the registers, and fxMode right after says how it moves from there: Seventh Heaven's stars stop
                 where they got to, then the middle one is thrown and takes the others along;
  modes 91 up    the effect waits wavePh ticks, hidden, then goes on as mode - 100 (tickEffectStartDelay);
  modes 56-62    hidden when their period is over (tickEffectMotion's suspended), 57 moving as 70 does; an `object` only carries others and goes on;
  fadeMode 2     a model made dark with a rising brightness is at full in 256 / speed ticks: here from the start;
  the enemy      stands 1612 ahead of the attacker in DCB and 11500 in DW3: SPOT moves the effects a script makes at its spot;
  a fade         goes from its first colour to its second (SUG_tickFadeRect): the flash takes the one that is not black.
laws() puts them on fxrun for a build; attack and struck are the makers dcbattacks.build takes (wg_fx.build's and fximpact.build's)."""
import contextlib, math, re, struct
import dcbfx, fxflock, fximpact, fxrun, mscd, pak, wg_fx

THROWN = {}      # script -> the effects whose start with an acceleration is the throw at the enemy (wg_fx.build's `thrown`); laws() sets it
THIN = {}        # script -> {(first, last effect): n}: of those sprites one in N is made, for the bones an effect model may have; laws() sets it
SPOT = {}        # script -> (z, shift): an effect hung from nothing and made at Z or farther is at the enemy's spot, and goes SHIFT nearer; laws() sets it
OUTER = {'r2': 'r47', 'g2': 'r48', 'b2': 'r49'}      # a ring's outer colour, which mscd.py leaves without a name
FLAT = ('fadeRect', 'scrollTex', 'lightMotion')
WHITE = 200      # a flash whose three channels reach this is the game's own white


def shaped(regs, kind):
    """the registers an effect is made or started with, the way wg_fx reads them -> (registers, ticks it waits hidden, ticks it shows or None)"""
    r = dict(regs); wait = 0; mode = r.get('mode', 0)
    for name, raw in OUTER.items(): r[name] = r.get(raw, 0)
    if kind in FLAT: return r, 0, None      # a fade or a scroll: no effect object, the mode is not its own
    if mode >= 91: wait = max(r.get('wavePh', 0), 0); mode -= 100
    shows = r.get('period') + 1 if 56 <= mode <= 62 and r.get('period') and kind != 'object' else None
    r['mode'] = 70 if mode == 57 else mode
    if kind == 'model' and r.get('fadeMode') == 2 and r.get('speed', 0) > 0: r['brightness'] = 255
    for a in 'xyz':      # one that grows from nothing: from next to nothing, so that no bone is hidden by its parent's size alone (fximpact's)
        if not r.get('scale.' + a) and r.get('scale2.' + a, 0) > 0: r['scale.' + a] = 1
        if not r.get('scale2.' + a) and r.get('scale.' + a, 0) > 0: r['scale2.' + a] = 1      # and one that shrinks to nothing, as far
    return r, wait, shows


def now(r, age):
    """where a live effect is AGE ticks in: {register: value}, whole numbers as the game keeps them"""
    pos, rot, scale = dcbfx.state(wg_fx.spec(shaped(r, None)[0]), max(age, 0))
    return {name + '.' + a: int(v[n]) for name, v in (('pos', pos), ('rot', rot), ('scale', scale)) for n, a in enumerate('xyz')}


def run(path, sub, limit=20000):
    """fxrun.run's events, with the laws above"""
    b = open(path, 'rb').read()
    for i, s, o, sz in pak.chunks(b):
        if i == 2 and s == sub: break
    else: raise KeyError(sub)
    d = b[o:o + sz]; reg = mscd.reg
    with fximpact.swapped(mscd, reg=lambda i: {0: 'run', 1: 'acc'}.get(i) or reg(i)): code = mscd.disasm(d[16:], min(struct.unpack_from('<I', d, 8)[0], sz - 16))
    at = {pc: n for n, (pc, _) in enumerate(code)}
    regs = {}; live = {}; kinds = {}; out = []; tick = 0; n = 0; steps = 0      # live: effect -> [its registers, the tick it went on or None, wait]
    val = lambda x: int(x) if re.fullmatch(r'-?\d+', x) else regs.get(x, 0)

    def start(i, event):
        """effect I made or started again with its registers: the event, and the one that hides it when its period is over"""
        r, wait, shows = shaped(live[i][0], kinds.get(i)); live[i][2] = wait
        out[:] = [e for e in out if not (e[2] == i and e[1] == 'off' and e[4] == 'period' and e[0] > tick)]
        if wg_fx.parent_of(r) is None and r.get('pos.z', 0) <= SPOT.get(sub, (-1 << 30, 0))[0]:
            for z in ('pos.z', 'pos2.z'): r[z] = r.get(z, 0) + SPOT[sub][1]
        if event == 'start' and r.get('moveAccel', 0) > 0 and i in THROWN.get(sub, ()): r['pos2.z'] = min(r.get('pos2.z', 0), -3000)
        if event == 'start' and live[i][1] is None: event = 'create'      # not on yet: it is only made another way
        out.append((tick, event, i, kinds.get(i), r))
        if shows and live[i][1] is not None: out.append((live[i][1] + shows, 'off', i, kinds.get(i), 'period'))

    while n < len(code) and steps < limit:
        steps += 1; s = code[n][1]; n += 1
        if s.startswith('jump'): n = at.get(int(s.split('@')[1], 16), len(code)); continue
        if s.startswith('cond'):
            a, op, v = re.match(r'cond  if NOT\((\S+) (\S+) (\S+)\)', s).groups()
            if fxrun.CMP[op](val(a), val(v)): n += 1
            continue
        if s.startswith('EV '):
            name, args = re.match(r'EV (\w+)\((.*)\)', s).groups(); args = [a for a in args.split(', ') if a]
            if name == 'wait': tick += val(args[0])
            elif name == 'createFx':
                i = val(args[0])
                if any(a <= i <= z and (i - a) % one for (a, z), one in THIN.get(sub, {}).items()): continue
                kinds[i] = args[1]; live[i] = [dict(regs), None, 0]; start(i, 'create')
            elif name == 'fxOn' and val(args[0]) in live:
                i = val(args[0]); r, wait, shows = shaped(live[i][0], kinds[i])
                if live[i][1] is not None: continue      # on already: nothing, as in DCB
                live[i][1] = tick + wait; out.append((tick + wait, 'on', i, kinds[i], None))
                if shows: out.append((live[i][1] + shows, 'off', i, kinds[i], 'period'))
            elif name == 'fxOff':
                i = val(args[0]); out.append((tick, 'off', i, kinds.get(i), None))
                if i in live: live[i][1] = None
            elif name in ('getLive', 'getParams') and val(args[0]) in live:
                r, since, _ = live[val(args[0])]; regs.update({k: r.get(k, 0) for k in fxrun.KEPT})
                if name == 'getLive' and since is not None: regs.update(now(r, tick - since))
            elif name == 'startFx' and val(args[0]) in live:
                i = val(args[0]); live[i][0] = dict(regs)
                if live[i][1] is not None: live[i][1] = tick
                start(i, 'start')
            elif name == 'fxMode' and val(args[0]) in live:      # the mode alone: what the start of this same tick goes on as
                i = val(args[0]); live[i][0]['mode'] = val(args[1]); last = next((e for e in reversed(out) if e[2] == i and e[1] in ('create', 'start')), None)
                if last and last[0] == tick: out.remove(last)
                start(i, last[1] if last and last[0] == tick else 'start')
            elif name in ('sin', 'cos'): regs['acc'] = int(round(4096 * getattr(math, name)(math.tau * val(args[1]) / 4096)) * val(args[0]) / 4096)
            elif name == 'uploadTim': regs['uploaded'] = regs.get('texAnimId')
            elif name == 'sound': out.append((tick, 'sound', val(args[0]), None, None))
            elif name == 'soundVoice': out.append((tick, 'voice', val(args[1]), val(args[0]), None))
            elif name == 'stopVoice': out.append((tick, 'unvoice', val(args[0]), None, None))
            elif name == 'playAnim': out.append((tick, 'anim', val(args[0]), None, None))
            elif name == 'loadSprite': out.append((tick, 'sprite', [val(a) for a in args], None, None))
            continue
        m = re.match(r'(\S+) (=|\+=|-=|\*=|/=|%=|= rand%) (\S+)$', s)
        if m: a, op, v = m.groups(); regs[a] = fxrun.OPS[op](regs.get(a, 0), val(v))
    return [e[:4] + (None if e[4] == 'period' else e[4],) for e in sorted(out, key=lambda e: e[0])]


def flown(s, t, law=dcbfx.state):
    """dcbfx.state without its stop at POS2: a moving effect goes on past it (updateEffectLinearMotion has no end: the scripts stop theirs)"""
    pos, rot, scale = law(s, t)
    if s['mode'] == 70:
        d = [s['pos2'][a] - s['pos'][a] for a in range(3)]; n = math.sqrt(sum(c * c for c in d)); far = s['speed'] * t + s.get('acc', 0) * t * t
        if n: pos = [s['pos'][a] + d[a] / n * far for a in range(3)]
    return pos, rot, scale


def waved(s, t, law=fximpact.state): return law(s, t, flown)      # fximpact's own law over it


def put(page, rows, base=wg_fx.put):
    """fxpage.put, the same pixels going into the page once: a sheet's frames that differ only in their palette (2046's sparks) share them"""
    if not hasattr(page, 'held'): page.held = {}
    key = tuple(bytes(row) for row in rows)
    if key not in page.held: page.held[key] = base(page, rows)
    return page.held[key]


@contextlib.contextmanager
def laws(thrown=None, thin=None, step=None, spot=None):
    """the block runs DCB's scripts with this module's run and laws; THROWN, THIN and SPOT as the module's, STEP: the ticks a mesh of many sprites stays
    (fxflock.STEP)"""
    me = __import__(__name__)
    with fximpact.swapped(fxrun, run=run), fximpact.swapped(wg_fx, put=put), fximpact.swapped(dcbfx, state=flown), fximpact.swapped(fximpact, state=waved), \
            fximpact.swapped(me, THROWN=thrown or {}, THIN=thin or me.THIN, SPOT=spot or me.SPOT), fximpact.swapped(fxflock, STEP=step or fxflock.STEP): yield


def colours(events):
    """-> each fade's (r, g, b) or None for white, in wg_fx.build's order (its `flashes`): the end of the fade that is not black"""
    out = []
    for p in wg_fx.instances(events)[0]:
        if p['kind'] != 'fadeRect': continue
        ends = [tuple(max(0, min(255, p['regs'].get(c + n, 0))) for c in 'rgb') for n in '01']; c = max(ends, key=sum)
        out.append(None if min(c) >= WHITE or not any(c) else c)
    return out


def tinted(r, events):
    r['flashes'] = [(t, n) + ((c,) if c else ()) for (t, n), c in zip(r['flashes'], colours(events))]
    return r


def attack(thrown=None, thin=None, step=None, spot=None):
    """-> wg_fx.build with these laws, its flashes each with its colour: a maker for dcbattacks.build's FX"""
    def make(script_pak, sub, epak, out, k, shift, enemy, body):
        with laws(thrown, thin, (step or {}).get(sub), spot):
            return tinted(wg_fx.build(script_pak, sub, epak, out, k, shift, enemy, body), wg_fx.run(script_pak, sub))
    return make


def struck(thin=None, step=None):
    """-> fximpact.build with these laws, its flashes each with its colour: a maker for the effects over the Digimon that is hit"""
    def make(script_pak, sub, epak, out):
        with laws(None, thin, (step or {}).get(sub)): return tinted(fximpact.build(script_pak, sub, epak, out), fximpact.events(script_pak, sub))
    return make
