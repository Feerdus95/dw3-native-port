"""Omnimon's Digital Card Battle attacks (Transcendent Sword, Garuru Cannon, Double Shot) on Digimon World 2003's own Omnimon.

phoenixmon.py's way (dcbattacks.py): the disc's model file (604) kept and added to, three motions (62, 63, 64) and three signature scripts (18, 19,
20) after its own. What this rig has that Phoenixmon's doesn't is put on the pipeline from here, for the build only (fximpact.swapped):
  the two skeletons are not one remade bone for bone. DW3's has two roots, the hips and the chest (with the arms, the head and the cape), both
  at one joint; DCB's chest hangs from its hips. DW3's cape has a collar piece of its own (21, which stays as the idle has it), DCB's left
  shoulder a plate of its own (7, part of DW3's 16: it doesn't turn here). DW3's Omnimon is as tall with longer legs and a smaller trunk, so
  its size is the whole body's, not the median part's, and that and what stands it on the floor are measured on the model file given (bind:
  the disc's and a mod of it differ in their joints), and DCB's effects go to DW3's parts, not to where DCB's own would be (spot, rigspot.py);
  the camera is DCB's the same way round as the model, which the game stands turned half round (frames);
  DCB hides the sword and the cannon (bones 6 and 12) with the bone's attribute, which its keys carry (model_anim.c): hidden ones get no size;
  DCB plays a clip's own sounds as it reaches their keys (loadNextAnimationKeyframe);
  the effect scripts' registers 0, 1 and 3 are not the colours mscd.py names alike (sin and cos answer in register 1), an effect of mode 91 or more
  waits wavePh ticks and then runs as its mode less 100, modes 56 to 62 hide it when its period is over (effect_object.c: tickEffectStartDelay,
  tickEffectMotion) and mode 71 is 70 with a hop (updateEffectArcMotion).
Card 1's scripts (Omnimon I). Card 35 (Omnimon II) has the same model, clips and attacker's scripts, and other ones for the Digimon that is hit."""
import math, os, struct, sys
import dcb2dw3 as D, dcbattacks, dcbcamera, dcbfx, dcbscript, fximpact, fxflock, fxparts, fxrun, fxsheet, fxspin, fxvm, mscd, rigfit, rigspot, todcbm, wg_fx
from dcblib import anim, decompress
from fximpact import swapped
from pak import chunks

SOURCE, DCB = 604, '180'     # DW3's model file (the fighters' file, 460, gives it to Digimon 150 alone: no enemy uses it) and DCB's F entry
BONES, SCRIPTS = 50, 51      # the file's entries: the bone list (FighterInfo's model_entry) and the action scripts
# DW3 bone -> the DCB bone that is the same part, by where each is, its size and its vertices (both rigs face -z, the same side: no mirror):
# hips, the legs of four (+x, then -x), chest, head, the arm with the sword (+x: shoulder, upper arm, WarGreymon's head, its jaw, the sword),
# the arm with the cannon (-x: the same five), and the cape's two pieces; DW3's collar (21) has no twin: it stays as the idle has it
TWIN = {0: 13, 1: 14, 2: 15, 3: 16, 4: 17, 5: 18, 6: 19, 7: 20, 8: 21, 9: 0, 10: 1, 11: 2, 12: 3, 13: 4, 14: 5, 15: 6,
        16: 8, 17: 9, 18: 10, 19: 11, 20: 12, 22: 22, 23: 23}
CHEST = 9                    # DW3's second root
AIMED = (2, 3, 4, 5, 6, 8, 9, 10, 11, 12)      # DCB's two arms, down to the sword and the cannon: what its attacks are made with (spot)
NEAR, EARLY = 0.25, 8        # an effect of its own goes with the one of them it starts that near (of DCB's height), by the pose of those ticks before
FLOOR = 0                    # DCB's floor (its y 0) on DW3's
# motion -> (DCB clip, first timeline frame), and script -> (motion, DCB clip, hits): DCB plays clip 1 + the attack (circle, triangle, cross)
MOTIONS = {62: (1, 20000), 63: (2, 21000), 64: (3, 22000)}
SIGNATURES = {18: (62, 1, 1), 19: (63, 2, 1), 20: (64, 3, 1)}      # Transcendent Sword, Garuru Cannon, Double Shot
BLAST = {18: None, 19: None, 20: None}      # DCB's own effect over the one that is hit stands for the game's burst (IMPACTS)
# DCB's sounds -> DW3's battle sound (id, time) nearest in length, attack and pitch (each one's samples measured: DCB's bank SE0 against the
# port's data/sounds). The clips' own: the sword drawn (102, 103), the cannon out (136), Double Shot's stance (70). The scripts': the swells
# (83, 97), the slash (131), the charge (72), the cannon's shot (67) and Double Shot's (89, 140), the crackle (101), and over the Digimon that
# is hit the explosion (144), the ice breaking (146) and the last crack (133)
SOUNDS = {102: (29, 0), 103: (44, 0), 136: (45, 0), 70: (23, 0), 83: (26, 0), 97: (38, 0), 131: (61, 0), 72: (24, 0), 67: (21, 0), 89: (30, 0),
          140: (34, 0), 101: (42, 0), 144: (65, 0), 146: (29, 0), 133: (55, 0)}
LOOPS = {95: 36}             # the loop DCB holds on two voices while Double Shot's flames rise over the one that is hit -> DW3's looping sound
FLASH = {18: (255, 255, 150), 19: (150, 255, 255)}      # script -> its flashes' colour, as DCB's fades: yellow, light blue (Double Shot's is white)
TINTS = {2012: (150, 255, 255)}      # and the colour of its own of a script of the Digimon that is hit: Double Shot's, light blue
# script -> (DCB effect script and E pak, the effect model's id in the port, its file)
EFFECTS = {18: (1126, 475, 7145), 19: (1127, 476, 7146), 20: (1128, 477, 7147)}
# and the same for DCB's second script of each attack (skills[1] of card 1), the one of the Digimon that is hit (fximpact.py)
IMPACTS = {18: (2060, 478, 7148), 19: (2061, 479, 7149), 20: (2012, 480, 7150)}
STRUCK = fximpact.LARGE      # they are made for the game's big enemies, and what DCB draws over everything in front of them
BURSTS = {1126: 16, 1127: 8, 1128: 1}, {2012: 2}      # wg_fx's and fximpact's, for these scripts: the lines of each of their streak effects
PLAYED = (2012,)             # the scripts of the one that is hit whose models' clips are played by the machine: the ice that grows up to it and shuts it in
GROWN = (1128,)              # and the attacker's: the ice that grows from the sword to the one that is hit
# Double Shot's two hits (the game's TECH_EFFECT_MULTI_HIT with two: include/native_dcb.h) land as far apart as its two shots leave Omnimon:
# the fire is first seen 42 ticks before the ice (the game's pictures, ticks 198 and 240). That is the player's wish, NOT Card Battle's
# times, which has the ice start for the one that is hit 28 ticks into its script, shut it in 72 later and break 40 after that, where its
# only reaction is. Here the ice starts with the script (SOONER: a script of the one that is hit -> the ticks sooner and the model that
# everything from its start on goes with, sounds and flash too; the flames and the loop's end stay), and TWICE is motion -> the ticks into
# that script of the two hits: the ice's when it shuts (the flash), the fire's 42 before, the flames all lit; the ice breaks after, unhit
SOONER = {2012: (28, 70)}
TWICE = {64: (32, 74)}
FACING = (1128,), (2061,)    # and the scripts whose camera-facing rings are crossed discs
MOST, STEPS, PAIR = 104, (2, 3, 4, 6, 8, 12), 4      # an effect file's bones at most (the most tried in the game), the ticks a mesh of sprites may stay, a trail's bone
ANCHORED = (11280, 11282, 11283)      # the sprite sheets every sprite of these scripts draws from its origin (useOrigin 1)
# mscd.py names the colours at 0xA4, 0xB0 and 0xC8 as it does the scripts' registers 0, 1 and 3 (fxrun.run puts a sine in 'r1'): the names they have
# while a script runs, and the ones an effect is made with
VARS = {0xA4: 'c0', 0xB0: 'c1', 0xC8: 'c3'}; COLOURS = {'c0': 'r0', 'c1': 'r1', 'c3': 'r3'}
HIDDEN = {}                  # id of a DCB pose -> the bones DCB hides in it (the build's)
BODY = {}                    # the build's: DW3's idle, DCB's rest pose and height, the fit (bind) and the attack whose effects are being made


def keys_of(pak):
    """-> {clip: (its loop key, its keys)} of DCB's F entry"""
    b = open(pak, 'rb').read(); out = {}
    for i, s, o, sz in chunks(b):
        if i != 1 or sz < 16: continue
        raw = b[o:o + sz]; n = struct.unpack_from('<i', raw, 0)[0]
        out[s] = anim(raw if 0 < n < 5000 and sz == 4 + n * 772 else decompress(b, o))
    return out


def load_dcb(path, *more, base=D.load_dcb, **named):
    """D.load_dcb, with the bones each pose of the fighter's clips hides noted in HIDDEN (todcbm.sim gives the attribute, load_dcb drops it)"""
    model, image, clips, loops = base(path, *more, **named)
    if os.path.basename(path) == DCB:
        for s, (loop, keys) in keys_of(path).items():
            for pose, row in zip(clips[s], todcbm.sim(keys, loop)[0]): HIDDEN[id(pose)] = {b for b in range(len(model['bones'])) if row[b][3]}
        BODY['rest'] = clips[0][loops[0] or 0]
    return model, image, clips, loops


def load(src, rig, base=dcbattacks.load):
    """dcbattacks.load, the idle's pose kept for bind"""
    got = base(src, rig); BODY['idle'] = got[2]
    return got


def reach(model, pose, gone=()):
    """the posed model's lowest and highest y (y points down), the bones GONE left out"""
    W = D.fk(model, pose)
    ys = [sum(W[b][1][j] * v[j] for j in range(3)) + W[b][1][3] for b, bone in enumerate(model['bones']) if b not in gone for v in bone['verts']]
    return max(ys), min(ys)


def bind(model, dcb, twin, base=rigfit.bind):
    """rigfit.bind, and the two bodies measured in one pose, DCB's rest, on the model file given (the disc's, or a mod of it with other joints).
    The size is the whole body's, feet to head: the parts rigfit fits by themselves are the arms' and the weapons', the smallest against DCB's.
    The drop is DCB's hip joint in DW3's hips, below their joint (DW3's is at the waist): what stands that pose on DCB's floor"""
    A, fits, k = base(model, dcb, twin); rest = BODY['rest']; low, high = reach(dcb, rest, HIDDEN.get(id(rest), ()))
    BODY.update(drop=0.0, tall=low - high, parts=rigspot.parts(model, dcb, twin, A))
    for _ in range(3):      # a bone's own move goes over K times (dcbattacks.transfer): the size settles at once
        row = transfer(model, BODY['idle'], dcb, A, twin, rest, k, (0, 0, 0)); feet, head = reach(model, row); k = (feet - head) / (low - high)
    BODY['drop'] = feet / D.mat_zyx(row[0][1])[1][1]
    return A, fits, k


def transfer(model, idle, dcb, A, twin, frame, k, shift, base=dcbattacks.transfer):
    """dcbattacks.transfer, and: the hips turn about DCB's joint, bind's drop under DW3's; the chest, a root here, goes with them (DW3 has both at one
    joint, not where DCB's chest is: dcbattacks.adrift's place) turned as DCB's is in the world; what DCB hides has no size"""
    row = base(model, idle, dcb, A, twin, frame, k, shift); d = twin[CHEST]; down = D.mat_zyx(row[0][1])
    row[0] = (tuple(int(round(p - down[a][1] * BODY['drop'])) for a, p in enumerate(row[0][0])),) + row[0][1:]
    turn = rigfit.mul(rigfit.mul(D.mat_zyx(frame[dcb['bones'][d]['parent']][1]), D.mat_zyx(frame[d][1])), rigfit.tr(A[CHEST]))
    row[CHEST] = (tuple(p + c - h for p, c, h in zip(row[0][0], idle[CHEST][0], idle[0][0])), todcbm.euler_zyx(turn), row[CHEST][2])
    gone = HIDDEN.get(id(frame), ())
    return [(p, r, (0, 0, 0)) if twin.get(w) in gone else (p, r, s) for w, (p, r, s) in enumerate(row)]


def frames(model, clips, pak, clip, k, mirror_x=True, shift=(0, 0, 0), base=dcbcamera.frames, **more):
    """dcbcamera.frames for a model that is DCB's the same way round (TWIN: no mirror). The game stands the fighter turned half round, its +x
    at the stage's -x (models.c: rot.y 0x800), and a script's camera has the stage's x as it is (battle_script.c): DCB's camera goes over
    with its x turned, as the model's is, and the spot's shift with it"""
    return base(model, clips, pak, clip, k, mirror_x=False, shift=(-shift[0],) + tuple(shift[1:]), **more)


def body_of(model, dcb, twin, clip, poses, wait, k, shift, base=dcbattacks.body_of):
    """dcbattacks.body_of, the attack kept for its effects' places (spot)"""
    BODY['attack'] = dict(model=model, dcb=dcb, clip=clip, poses=poses, wait=wait, k=k, shift=shift, at={})
    return base(model, dcb, twin, clip, poses, wait, k, shift)


def pose_at(now, t):
    """-> the matrices of DCB's pose and of DW3's at the script's tick T (as dcbattacks.body_of has them), and the bones DCB hides then"""
    i = min(max(t - dcbattacks.BLEND, 0) // 2, len(now['clip']) - 1)
    if i not in now['at']:
        frame = now['clip'][i]; pose = now['poses'][min(max(i - now['wait'], 0), len(now['poses']) - 1)]
        now['at'][i] = D.fk(now['dcb'], frame), D.fk(now['model'], pose), HIDDEN.get(id(frame), ())
    return now['at'][i]


def spot(r, kind, t, now):
    """the place of an effect that starts at the script's tick T, in its registers R, taken to DW3's body (rigspot.py): DCB's scripts have it
    in DCB's own numbers, by a body whose arms are lower and whose weapons are longer. What hangs from a bone, and a trail's two edges, go to
    the same spot of DW3's part. One of its own that starts within NEAR of an arm or a weapon (AIMED) goes as the part's nearest spot does
    to where DW3 has it, less and less up to twice as far, by the pose of the EARLY ticks before in which it is nearest (a shot leaves the
    cannon as it was aimed, not as it kicks back); where it moves to, the same. The nearer the floor it starts the less it goes, so what
    DCB lays on the floor stays there, and one thrown keeps its end, the enemy's place (wg_fx.build)"""
    par = wg_fx.parent_of(r); k = now['k']; parts = BODY['parts']; names = ['pos'] + ['pos2'] * (par is not None or r.get('pos2.z', 0) > -3000)
    near = NEAR * BODY['tall']; aimed = [d for d in AIMED if d in parts]; off = min(abs(r.get('pos.y', 0)) / near, 1.0)      # the floor is DCB's y 0
    get = lambda n: [r.get(n + '.' + a, 0) for a in 'xyz']
    put = lambda n, p: r.update({n + '.' + a: int(round(c)) for a, c in zip('xyz', p)})
    if par and par[0] == 'body' and par[1] in parts:
        for n in names: put(n, rigspot.hung(parts[par[1]], get(n), k))
        if kind == 'trail': r.update({edge: r.get(edge, is_) * parts[par[1]][3] / k for edge, is_ in (('r90', 0), ('r91', 50))})      # wg_fx.ribbons' own
    if par: return
    for n in names:
        p = get(n); found = (float('inf'),)
        for u in range(max(t - EARLY, 0), t + 1):
            Md, Ww, gone = pose_at(now, u); far, d, at = rigspot.nearest(now['dcb'], Md, p, aimed, gone)
            if far < found[0]: found = (far, d, at, Md, Ww)
        with_ = min(max(2 - found[0] / near, 0.0), 1.0) * off
        if not with_: continue
        far, d, at, Md, Ww = found; to = rigspot.moved(parts[d], at, Md[d], Ww[parts[d][0]], k, now['shift'])      # as the part's nearest spot goes
        put(n, [c + with_ * (b - a) for c, a, b in zip(p, at, to)])


def placed(script_pak, sub, base=wg_fx.run):
    """wg_fx.run for the attack whose effect model is being made (fitted): each effect's place taken to DW3's body as it starts (spot)"""
    events = base(script_pak, sub); now = BODY.get('attack'); out = []; made = {}
    if BODY.get('making') != sub or not now: return events
    for t, ev, i, kind, r in events:
        if r and ev in ('create', 'start') and kind not in ('fadeRect', 'scrollTex', 'lightMotion'):
            r = dict(r)
            if ev == 'create': made[i] = (r, kind)
            else: spot(r, kind, t + wg_fx.CLIP_AT, now)
        elif ev == 'on' and i in made: spot(*made.pop(i), t + wg_fx.CLIP_AT, now)      # made before, shown from here: its start
        out.append((t, ev, i, kind, r))
    return out


def key_sounds(keys):
    """-> [(tick of the clip, sound)]: DCB plays a key's sound (its number + 1) as it starts for that key, the first 4 x its duration in ticks
    (wargreymon.lead) and the others 2 x theirs after it"""
    at = [0] + [4 * keys[0][0] + 2 * sum(k[0] for k in keys[1:j]) for j in range(1, len(keys))]
    return [(t, k[1] - 1) for t, k in zip(at, keys) if k[1]]


def run(path, sub, limit=20000, base=fxrun.run):
    """fxrun.run with the scripts' registers 0, 1 and 3 apart from the colours, the effects that wait started when they do (modes 91 and up, then
    their mode less 100), those of modes 56 to 62 turned off when their period is over (57 moves as 70), one that grows from nothing grown
    from next to nothing (no bone hidden by its parent's size alone), one that fades in from black (fadeMode 2: updateEffectBrightness) lit
    from the start, and, in the attacker's scripts, the sounds of the clips they play"""
    with swapped(mscd, RN={**mscd.RN, **VARS}): events = base(path, sub, limit)
    out = []; wait = {}; over = {}
    for t, ev, i, kind, r in events:
        if r: r = {COLOURS.get(n, n): v for n, v in r.items() if n not in COLOURS.values()}      # what it is made with: the colours, by their names
        if ev in ('create', 'start') and kind not in ('fadeRect', 'scrollTex', 'lightMotion'):      # an effect object: the others have no motion
            mode = r.get('mode', 0); wait[i] = r.get('wavePh', 0) if mode >= 91 else 0; mode -= 100 if mode >= 91 else 0
            over[i] = r.get('period', 0) if 56 <= mode <= 62 else 0; r = dict(r, mode=70 if mode == 57 else mode)
            r.update({'scale.' + a: 1 for a in 'xyz' if not r.get('scale.' + a) and r.get('scale2.' + a, 0) > 0})      # fximpact.events' own
            if not r.get('brightness', 255) and r.get('fadeMode') == 2 and r.get('speed', 0) > 0: r['brightness'] = 255      # it fades in: here at once
            if kind == 'trail': r = {**dict.fromkeys(('r0', 'g0', 'b0'), 0), **r}      # a colour the script never set is 0, not wg_fx.ribbons' white
        if ev in ('on', 'start'):
            t += wait.get(i, 0)
            if over.get(i): out.append((t + over[i] + 1, 'off', i, kind, None))
        out.append((t, ev, i, kind, r))
        if ev == 'anim' and i and sub in [e[0] for e in EFFECTS.values()]:
            out += [(t + at, 'sound', n, None, None) for at, n in key_sounds(keys_of(path)[i][1])]
    return sorted(out, key=lambda e: e[0])


def spec(r, base=fximpact.spec): return dict(base(r), hop=r.get('moveSpeed', 0) if r.get('mode') == 71 else 0)


def state(s, t, base=fximpact.state):
    """fximpact.state with mode 71's hop: up by its speed a tick, and down by speed x t x t / 56"""
    pos, rot, scale = base(s, t)
    if s.get('hop'): pos[1] += s['hop'] * (t * t / 56 - t)
    return pos, fxspin.xyz(rot), scale


def law(s, t, base=dcbfx.state):
    """dcbfx.state, the effect's angles as DW3 reads them (fxspin.xyz)"""
    pos, rot, scale = base(s, t)
    return pos, fxspin.xyz(rot), scale


def ring_of(r, page, k, base=wg_fx.ring_of):
    """wg_fx.ring_of, a ring with an inner radius open in the middle (buildRingEffectMesh: inner, middle and outer edge), not a disc from its centre"""
    model, faces, clip = base(r, page, k); ri = r.get('innerR', 0); n = wg_fx.RING_N
    if ri <= 0: return model, faces, clip
    verts = model[0]['verts']; at = len(verts); z = int(r.get('innerZ', 0) * k); one, pal = faces[0]; u0, v0 = one['uv'][one['v'].index(0)]
    verts += [[int(round(ri * k * math.cos(math.tau * i / n))), int(round(ri * k * math.sin(math.tau * i / n))), z] for i in range(n)]
    out = [(f, p) for f, p in faces if 0 not in f['v']]
    for i in range(n):
        j = (i + 1) % n
        for tri, uv in (((at + i, 1 + i, 1 + j), (0, 8, 8)), ((at + i, 1 + j, at + j), (0, 8, 0))):
            for o in ((0, 1, 2), (0, 2, 1)): out.append((dict(one, v=[tri[x] for x in o], uv=[[u0 + uv[x], v0] for x in o]), pal))
    return model, out, clip


def put(page, rows, base=wg_fx.put):
    """fxpage.put, a block of texels going into the page once: a sheet's frames that show the same texels (with another palette, or again as
    it ends) would fill it"""
    seen = page.__dict__.setdefault('blocks', {}); key = tuple(rows)
    if key not in seen: seen[key] = base(page, rows)
    return seen[key]


def sprite_sheet(pak_path, page, sub=None, small=0, base=wg_fx.sprite_sheet):
    """wg_fx.sprite_sheet, for a sheet whose TIM is not at the sheet's own height in VRAM (its frames count from the sheet's: the TIM's rows
    are given from there), and each frame with its origin (SpriteFrame's last two bytes) when the sheet's sprites are drawn from it (useOrigin)"""
    b = open(pak_path, 'rb').read(); c = fxsheet.chunk(b, sub)

    def tim(path, n, read=wg_fx.tim):
        pals, rows, wide = read(path, n); t = next(b[o:o + sz] for i, s, o, sz in chunks(b) if i == 5 and s == n)
        down = struct.unpack_from('<H', t, 8 + struct.unpack_from('<I', t, 8)[0] + 6)[0] - struct.unpack_from('<H', b, c[2] + 0x22)[0]
        return pals, [bytes(wide)] * max(down, 0) + rows, wide

    with swapped(wg_fx, tim=tim): frames = base(pak_path, page, sub, small)
    if sub not in ANCHORED: return frames
    return [f + struct.unpack_from('<2b', b, c[2] + 0x24 + 20 * n + 18) for n, f in enumerate(frames)]


def sprite_frame(f, k, base=wg_fx.sprite_frame):
    """wg_fx.sprite_frame, drawn from its origin (SUG_setSpriteFrameVerts: 4 units a texel); one off its middle sideways is a ray, which
    lies in its effect's own plane: one plane, not the two crossed"""
    bones, faces, clip = base(f[:6], k)
    if len(f) == 6: return bones, faces, clip
    ox, oy = (int(round(4 * c * k)) for c in f[6:]); verts = bones[0]['verts']; flat = len(verts) // 2 if ox else len(verts)
    moved = [[v[0] - (ox if n < flat else 0), v[1] - oy, v[2]] for n, v in enumerate(verts)][:flat]
    return [dict(bones[0], verts=moved)], [(g, pal) for g, pal in faces if max(g['v']) < flat], clip


def ribbons(trails, ticks, k, shift, body, add, page, base=wg_fx.ribbons):
    """wg_fx.ribbons with the stretches born within PAIR ticks in one bone, shown as the last of them is: half the bones. A ribbon whose
    colours go to black along it (pulseMode: SUG_fillGradientColors) is kept half as long, a stretch here being as bright all its life"""
    born = {}; first = lambda keys: next(t for t, key in enumerate(keys) if key[2][0])
    trails = [(dict(r, count=r.get('count', 8) // (2 if r.get('pulseMode') else 1)), par, states) for r, par, states in trails]
    base(trails, ticks, k, shift, body, lambda parent, keys, mesh, faces: born.setdefault(first(keys) // PAIR, []).append((keys, mesh, faces)), page)
    for _, group in sorted(born.items()):
        verts = []; faces = []
        for _, mesh, fs in group: faces += [(dict(f, v=[len(verts) + x for x in f['v']]), pal) for f, pal in fs]; verts += mesh['verts']
        add(0, group[-1][0], dict(verts=verts), faces)


def flock(flocks, ticks, add, hung, glow, frame_of, base=fxflock.build):
    """fxflock.build with no more sprites hung from one thing than one mesh holds at once: every N-th of them, the same ones all along"""
    most = lambda sprites: max(sum(states[t][1] is not None for _, states, _, _ in sprites) for t in range(ticks + 1))
    base({par: sprites[::-(-most(sprites) // fxflock.HOLD) or 1] for par, sprites in flocks.items()}, ticks, add, hung, glow, frame_of)


def fitted(make):
    """wg_fx.build with fxflock's meshes staying the fewest ticks (STEPS) that leave the file within MOST bones, the effects placed by DW3's body.
    A model of GROWN has its bones as the game's own machine leaves them (fxvm.py), as struck's: wg_fx.model_of's clip has Double Shot's ice at the enemy 100 ticks on, DCB 60"""
    def build(script_pak, sub, epak, out, k, shift, enemy, body, small=None):
        if small is not None: return make(script_pak, sub, epak, out, k, shift, enemy, body, small)
        BODY['making'] = sub      # placed's: the attack is body_of's last
        played = fxvm.model_of(fxvm.take(script_pak, sub), wg_fx.model_of) if sub in GROWN else wg_fx.model_of
        for step in STEPS:
            with swapped(fxflock, STEP=step), swapped(wg_fx, model_of=played): r = make(script_pak, sub, epak, out, k, shift, enemy, body)
            if r['bones'] <= MOST: break
        del BODY['making']
        return dict(r, step=step)
    return build


def struck(script_pak, sub, epak, out, base=fximpact.build, **more):
    """fximpact.build, its flashes in the colour of TINTS (a row's own: dcbscript.build). A model of PLAYED has its bones as the game's own
    machine leaves them (fxvm.py): the ice's clip is not one that goes round, a key every two ticks"""
    shot = fxvm.take(script_pak, sub, True) if sub in PLAYED else None
    with swapped(wg_fx, model_of=fxvm.model_of(shot, wg_fx.model_of) if shot else wg_fx.model_of): r = base(script_pak, sub, epak, out, **more)
    return dict(r, flashes=[(t, n, TINTS[sub]) for t, n in r['flashes']]) if sub in TINTS else r


def script_of(motion, *given, base=dcbscript.build, **more):
    """dcbscript.build for a technique of two hits (TWICE): the hit command for the first of them (1, 5: the one that is hit plays what its
    first hit did), the game's hit over it and that hit's sound (98, over the loop: dcbattacks.heard) at its tick, and the last hit at its own. dcbscript.build
    has every hit 20 ticks after the one before: the place is kept with a sound no script has, and the commands put there"""
    if motion not in TWICE: return base(motion, *given, **more)
    mark = (0x7D01, 0x7D02); first, last = (fximpact.LATE + t for t in TWICE[motion]); end = dcbscript.END
    raw = base(motion, *given, **dict(more, hit=last, sounds=list(more.get('sounds', ())) + [(more['cut'] + first, mark)]))
    s = list(struct.unpack('<%dh' % (len(raw) // 2), raw)); i = next(i for i in range(len(s) - 2) if s[i:i + 3] == [10, *mark])
    s[i:i + 3] = [1, 5, 3, 0, 2, 0, 0, 32767, 10, 98, -1]
    s[-len(end):] = [11, more['hit'] - last] + end      # the script as long as with the last hit where DCB has it: the ice breaks in it
    return struct.pack('<%dh' % len(s), *s)


def sooner(script_pak, sub, still=None, base=fximpact.events):
    """fximpact.events, a script of SOONER with its model started that many ticks sooner, and what the script does from there on with it"""
    told = base(script_pak, sub, still)
    if sub not in SOONER: return told
    less, model = SOONER[sub]; t0 = next(t for t, ev, i, kind, _ in told if ev == 'on' and kind == 'model' and i == model)
    goes = lambda t, ev, kind: ev != 'create' and (t > t0 or t == t0 and (ev in ('sound', 'voice') or kind == 'model'))
    return sorted(((t - less if goes(t, ev, kind) else t, ev, i, kind, r) for t, ev, i, kind, r in told), key=lambda e: e[0])


def build(src, pak, out, fx=wg_fx.build):
    """SRC: DW3's 0604.bin; PAK: DCB's F/180, with E/1126-1128 in ../E; OUT: the model file to write. FX: the effect models' maker, as
    phoenixmon.build's. E/2060, 2061 and 2012 go there too, for IMPACTS"""
    HIDDEN.clear(); BODY.clear()
    ours = swapped(wg_fx, BURSTS={**wg_fx.BURSTS, **BURSTS[0]}, FACING=wg_fx.FACING + FACING[0], MOVING=wg_fx.MOVING + (71,), put=put, run=placed, ring_of=ring_of,
                   sprite_sheet=sprite_sheet, sprite_frame=sprite_frame, ribbons=ribbons, build=fitted(wg_fx.build))
    theirs = swapped(fximpact, BURSTS={**fximpact.BURSTS, **BURSTS[1]}, FACING=fximpact.FACING + FACING[1], spec=spec, state=state, build=struck, events=sooner)
    whole = wg_fx.build; sprites = swapped(fxflock, build=flock); lines = swapped(fxparts, streaks=fxspin.streaks); turns = swapped(dcbfx, state=law)
    rig = swapped(dcbattacks, load=load, transfer=transfer, body_of=body_of); view = swapped(dcbcamera, frames=frames)
    with swapped(D, load_dcb=load_dcb), swapped(rigfit, bind=bind), rig, view, swapped(fxrun, run=run), ours, theirs, sprites, lines, turns, swapped(dcbscript, build=script_of):
        return dcbattacks.build(sys.modules[__name__], src, pak, out, wg_fx.build if fx is whole else fx)
