"""A Digital Card Battle attack's second effect script, the one of the Digimon that is hit, as a DW3 effect model file of its own (wg_fx.py's).

DCB loads two scripts an attack (dcb_decomp main/model/stage.c: skills[0] and skills[1]) and runs the second on the other side once the first is
over (sugseg/battle/sug_battle.c, SUG_playAttackTurn with the struck model): its effects hang from that Digimon's place on the floor, turned as it
is, and from no bone (SUG_createEffectScript's transform; every effect of these scripts has target -1). So the file needs no skeleton: its space is
the struck one's, the floor under it at y 0, and the action script starts it there when it cuts to the target (PLACE).
Its clock is DCB's from the tick the script is let run: the waits before its `r0 = -1` are no waits (sug_effect_script.c, event 11/10).
Laws read from dcb_decomp that wg_fx.py's attacks didn't need: a model whose anim is -1 has no clip loaded and one whose mTexAnim was never set
(0) plays its own .tam (sug_model_effect.c, sug_tex_anim.c); modes 56-62 hide the effect when its period is over and 57 moves it as 70 does; 73 is
70 with a sine on y (effect_object.c: tickEffectMotion, updateEffectWaveYMotion); a model fades from the brightness it is made with, not from
full (SUG_tickModelEffect). They are put on wg_fx.build from here, for the build only."""
import contextlib, math, struct
import dcb2dw3 as D, dcbfx, fxflock, fxrun, mscd, todcbm, wg_fx

# DCB's units -> DW3's. Not the attacker's size (11.65 for Phoenixmon): any Digimon is hit, and DW3 looks at it from closer than DCB does. This is
# what frames the effect as DCB does around a middle sized one: DCB's camera is some 1450 from it through a 448 projection (F/173's clips 0 and 4),
# DW3's enemies' own first camera 7490 from their spot through 280 at the median of the fighters' file (460): (7490 / 280) / (1450 / 448) = 8.3
SIZE = 8.0
# where the script starts the model (dcbscript's op 6: x, y, z, turn): the enemy's spot, 0x1400 + its distance from the middle (the median of the
# fighters' file, 1024), on the floor, not turned (FIGHTSTG_faceModel). One that hovers (a height of its own, 50 of the 193) has it under it
PLACE = [0, 0, -(0x1400 + 1024), 0, 0, 0]
HIT = 15                # the least ticks from the cut to the hit (dcbscript's own); later when DCB's script has the struck one react later
LATE = 2                # ticks after the cut it starts at: the attacker's effect model, whose texture page it takes, is over by then
BURSTS = {450: 36, 418: 30}      # wg_fx's, for these scripts
FACING = (418, 431)
MANY = 8                # fxflock's: Crimson Flame's 15 sparks with a bone a frame each make 257 bones, and the most tried in the game is 104 (7134)
DROP = {418: (12,)}     # Crimson Flare's model 4183, 52 bytes and no texture: what DCB's camera rides (camera(1)); DW3's stays the enemy's own
# What a rig may say in its STRUCK (dcbattacks.build puts it on this module while it makes the rig's files): SIZE and PLACE its own, and FRONT,
# for what DCB keeps turned to the camera or draws over everything, which an effect model file has no way to say. The cut to the target is
# to the enemy's own first camera, and in the fighters' file (460) those look from much the same side (20 to 40 degrees off the stage's
# line for nine in ten, about level): FRONT is (the eye from the enemy's spot in DW3's units, the height it looks at, a share). Then
# - a sprite, and a ring or a model of flags 1 (main/gfx/transform.c, constrainRotationAxis), faces that eye, with its own turn about the
#   line of sight, where three planes square to each other (fxparts.crossed, wg_fx.sprite_frame) cut through the fighter;
# - an effect with an `otz` is drawn at that place of the ordering table, 1 the very front, whatever its depth (main/gfx/prim3d.c,
#   fixedOtz), and DW3 sorts an effect model's faces with the fighter's by depth, so one made inside the body is hidden by it: it goes that
#   share of the way toward the eye along its own line of sight, as much smaller, which leaves it where and as big as it was on the screen.
# Both only for the effects the script hangs from nothing
FRONT = None
# the eye at the median of the fighters' file: 4096 to the side, 2432 up, at the middle of the stage, looking 2304 up over the spot
EYE = ((-4096, -2432, -(0x1400 + 1024)), -2304, 0.3)
# For a rig whose attacks hit the game's big ones (the Megas). SIZE above is right for the median enemy, 4274 high, as DCB's effects are
# for its own Megas, some 530; but the enemies go from 2200 to 8600 high (the tenth and the ninetieth of 193) and a file has one size:
# 12 is for one 6400 high, half again the median. The game then sizes the model, and places it, for the one it hits (the rows of
# include/native_dcb.h with NATIVE_DCB_FIT, which is that 6400: patches, effect_model.c), so no enemy gets one too small or too large
LARGE = dict(SIZE=12.0, FRONT=EYE)

@contextlib.contextmanager
def swapped(module, **names):
    """MODULE's NAMES replaced while the block runs"""
    old = {n: getattr(module, n) for n in names}
    for n, v in names.items(): setattr(module, n, v)
    try: yield
    finally:
        for n, v in old.items(): setattr(module, n, v)


def clocked(disasm):
    """mscd.disasm with the script's clock put right for fxrun.run: no wait before `r0 = -1` (register 0, which says the script is ready), and the
    idle (anim 0) once more after its last instruction, which is where wg_fx.instances reads the end"""
    def lines(code, size):
        out = disasm(code, size)
        ready = next(pc for pc, _ in out if pc + 12 <= len(code) and struct.unpack_from('<4Hi', code, pc) == (7, 0, 0, 0, -1))
        return [(pc, 'nop' if pc < ready and s.startswith('EV wait') else s) for pc, s in out] + [(out[-1][0] + 12, 'EV playAnim(0)')]
    return lines


def events(script_pak, sub, still=None):
    """fxrun.run's events with tick 0 where the script is let run (less wg_fx.CLIP_AT, which wg_fx.build adds to every tick), the dice its own, and
    the registers the way wg_fx reads them. STILL: a set that gets the models that play no clip"""
    drawn = fxrun.RAND.getstate(); fxrun.RAND.seed(sub)      # the same sparks every time, and the attacker's dice left as they were
    try:
        with swapped(mscd, disasm=clocked(mscd.disasm)): raw = fxrun.run(script_pak, sub)
    finally: fxrun.RAND.setstate(drawn)
    out = []; made = {}
    for t, ev, i, kind, r in raw:
        if ev == 'create':
            made[i] = r
            if kind == 'model':
                r.setdefault('mTexAnim', 0)
                if r.get('anim', 0) < 0 and still is not None: still.add(r.get('id'))
                if 0 < r.get('brightness', 255) < 255 and r.get('speed'): r['speed'] = r['speed'] * 256 / r['brightness']      # wg_fx.glow fades from 256
            for a in 'xyz':      # one that grows from nothing: from next to nothing, so that no bone is hidden by its parent's size alone
                if not r.get('scale.' + a) and r.get('scale2.' + a, 0) > 0: r['scale.' + a] = 1
            if r.get('mode') == 73 and r.get('moveSpeed'): r['waveY'] = tuple(r.get(n, 0) for n in ('wavePh', 'waveAmp', 'waveF', 'moveSpeed'))
            if r.get('mode') in (57, 73): r['hides'] = r['mode'] == 57; r['mode'] = 70
        out.append((t - wg_fx.CLIP_AT, ev, i, kind, r))
        if ev == 'on' and made.get(i, {}).get('hides') and made[i].get('period'): out.append((t - wg_fx.CLIP_AT + made[i]['period'] + 1, 'off', i, kind, None))
    return sorted(out, key=lambda e: e[0])


def spec(r, base=wg_fx.spec): return dict(base(r), wave=r.get('waveY'))


def state(s, t, law=dcbfx.state):
    """dcbfx.state with mode 73's wave: 4 x its amplitude (rsin's 4096 >> 10), the angle (phase + speed * t) * frequency"""
    pos, rot, scale = law(s, t)
    if s.get('wave'): ph, amp, f, v = s['wave']; pos[1] += 4 * amp * math.sin(math.tau * (ph + v * t) * f / 4096)
    return pos, rot, scale


def fronted(spec, state, k):
    """-> SPEC and STATE with FRONT, over whatever laws a rig has put on them, and what marks the events' effects for them (K: the file's
    size). A size is never made nothing: wg_fx hides a bone by its size"""
    if not FRONT: return spec, state, lambda events: events
    eye, height, f = FRONT; eye = [c / k for c in eye]; unit = lambda v: [c / math.sqrt(sum(d * d for d in v)) for c in v]
    ahead = unit([-eye[0], height / k - eye[1], -eye[2]]); right = unit([ahead[2], 0.0, -ahead[0]])      # down x ahead: no roll
    down = [ahead[1] * right[2] - ahead[2] * right[1], ahead[2] * right[0] - ahead[0] * right[2], ahead[0] * right[1] - ahead[1] * right[0]]
    turn = [[right[i], down[i], ahead[i]] for i in range(3)]

    def marked(events):
        for _, ev, _, kind, r in events:
            if ev in ('create', 'start') and r and (kind == 'sprite' or kind in ('ring', 'model') and r.get('flags', 0) & 1): r['flat'] = True
        return events

    def told(r):
        own = wg_fx.parent_of(r) is None
        return dict(spec(r), flat=own and bool(r.get('flat')), front=own and bool(r.get('otz')))

    def law(s, t):
        pos, rot, scale = state(s, t)
        if s.get('flat'): rot = todcbm.euler_zyx(todcbm.mul(turn, D.mat_zyx((0, 0, int(rot[2]) % 4096))))
        if s.get('front'):
            pos = [(1 - f) * p + f * e for p, e in zip(pos, eye)]; scale = [int(round(c * (1 - f))) or (c > 0) - (c < 0) for c in scale]
        return pos, rot, scale
    return told, law, marked


def build(script_pak, sub, epak, out, k=None):
    """SCRIPT_PAK: DCB's F entry of the attacker, which has the script SUB; EPAK: E's pak SUB; OUT: the effect model file to write. -> wg_fx.build's
    report, its ticks counted from the model's start, with hit: the tick the struck one reacts at (DCB's playAnim(4)) or None, and the sounds
    DCB holds on a voice among the others"""
    k = k or SIZE; still = set(); made = wg_fx.model_of; once = {}; told, law, marked = fronted(spec, state, k)

    def run(script_pak, sub): return marked(events(script_pak, sub, still))

    def model_of(epak, sub, page, k, textures=None, brightness=255):
        """wg_fx.model_of, a model's texture going into the page once however many brightnesses the script draws it with (Crimson Flare's
        pillar twice over would fill it): the others are its faces again with their own tint"""
        if sub not in once or once[sub][4] is not page:      # fxsheet.fit's second try has a new page: the model's texture goes into it again
            once[sub] = made(epak, sub, page, k, textures, brightness) + (brightness, page)
        bones, faces, clip, first, _ = once[sub]
        if brightness != first:
            faces = [(dict(f, tint=(128 * brightness // 255,) * 3), pal) for f, pal in faces]
            if brightness >= 255: [f.pop('tint') for f, _ in faces]
        return bones, faces, None if sub in still else clip

    def body(bone, t): raise ValueError('script %d hangs an effect from bone %d: the struck one has no skeleton here' % (sub, bone))

    with swapped(wg_fx, run=run, spec=told, model_of=model_of, BURSTS=BURSTS, FACING=() if FRONT else FACING, DROP=DROP), swapped(dcbfx, state=law), swapped(fxflock, MANY=MANY):
        run(script_pak, sub)      # STILL, before the first model is made
        r = wg_fx.build(script_pak, sub, epak, out, k, (0, 0, 0), (0, 0, 0), body)
    ev = run(script_pak, sub)
    r['hit'] = next((t + wg_fx.CLIP_AT for t, e, i, _, _ in ev if e == 'anim' and i == 4), None)
    r['plain'] = r['sounds']; r['sounds'] = sorted(r['sounds'] + [(t, i) for t, i, _ in r['voices']])      # plain: in the script's order (dcbsounds.heard)
    return r
