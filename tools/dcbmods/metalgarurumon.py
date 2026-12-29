"""MetalGarurumon's Digital Card Battle attacks (Metal Wolf Claw, Garuru Tomahawk, Giga Cross Freezer) on Digimon World 2003's own MetalGarurumon.

As phoenixmon.py: the disc's model file (550) is kept and added to, three motions (62, 63, 64) and three signature scripts (18, 19, 20) with DCB's
camera; its own signature (script 11, technique 93) stays as it is. DW3's model is in two halves, each a root of its own (the chest, 0, and the
hindquarters, 10), where DCB's chest hangs from its hindquarters: transfer() takes the chest's pose across as if it hung the same way. DW3's
bones 18-23 are its own techniques' pieces (hidden in its idle): DCB's rig has none of them and they stay as they are.
build() has the effect models made beside OUT (7151-7153.bin, and 7154-7156.bin for what DCB plays over the one that is hit) with the laws
their scripts need besides Phoenixmon's (fxmodes.py)."""
import contextlib, math, sys
import dcb2dw3 as D, dcbattacks, dcbcamera, dcbfx, fxflock, fximpact, fxmodes, fxparts, fxrun, rigfit, todcbm, wg_fx

SOURCE, DCB = 550, '174'     # DW3's model file (the fighters' file, 460, gives it to Digimon 196 alone: no enemy uses it) and DCB's F entry
BONES, SCRIPTS = 51, 39      # the file's entries: the bone list (FighterInfo's model_entry) and the action scripts
# DW3 bone -> the DCB bone that is the same part (both rigs face -z, the same side: no mirror): the chest, the forelegs (three each: DW3's at -x
# first), the neck, head and jaw, the hindquarters, the hind legs (three each: DW3's at +x first) and the tail. DW3's chest carries the wings
# (DCB's 12 and 13, which move by themselves there) and its forelegs their shoulder plates (DCB's 4 and 8): DCB's poses of those four are not used
TWIN = {0: 0, 1: 9, 2: 10, 3: 11, 4: 5, 5: 6, 6: 7, 7: 1, 8: 2, 9: 3, 10: 14, 11: 15, 12: 16, 13: 17, 14: 18, 15: 19, 16: 20, 17: 21}
CHEST, HIND = 0, 10          # DW3's two roots
ARM = [0, 0, 0]              # DW3's chest origin from DCB's chest joint, in the chest's own axes (transfer finds it)
FLOOR = 0                    # DCB's floor is its y 0, and the paws stand on it in both idles
# motion -> (DCB clip, first timeline frame), and script -> (motion, DCB clip, hits): DCB plays clip 1 + the attack (circle, triangle, cross)
MOTIONS = {62: (1, 20000), 63: (2, 21000), 64: (3, 22000)}
SIGNATURES = {18: (62, 1, 1), 19: (63, 2, 1), 20: (64, 3, 1)}      # Metal Wolf Claw, Garuru Tomahawk, Giga Cross Freezer
BLAST = {18: None, 19: None, 20: None}      # DCB's own effects over the one that is hit stand for the game's burst (IMPACTS)
# DCB's effect sounds -> DW3's battle sound (id, time) nearest in length, attack and pitch (each one's samples measured: DCB's bank SE0 against
# the port's data/sounds). Phoenixmon's for the five it shares (66, 70, 89, 141, 142); 144 is 65 bar for bar. The claw's charge (84), its crack
# (89, 103) and the beam (66, 92, 105); over the one that is hit the ice forming (101) and breaking (139), the missile coming (91)
SOUNDS = {66: (20, 0), 70: (23, 0), 84: (27, 0), 89: (30, 0), 91: (39, 0), 92: (64, 0), 101: (42, 0), 103: (44, 0), 105: (45, 0), 139: (60, 0),
          141: (65, 0), 142: (64, 0), 144: (65, 0)}
LOOPS = {}                   # none of these scripts holds a looping sound on a voice
# script -> (DCB effect script and E pak, the effect model's id in the port, its file)
EFFECTS = {18: (1108, 481, 7151), 19: (1109, 482, 7152), 20: (1110, 483, 7153)}
# and the same for DCB's second script of each attack (skills[1]), the one of the Digimon that is hit: played over the target (fximpact.py)
IMPACTS = {18: (2041, 484, 7154), 19: (497, 485, 7155), 20: (449, 486, 7156)}
BURSTS = {1108: 8, 1109: 30}      # wg_fx's, for these scripts: the most lines a streak effect draws
FACING = (1108,)
STRUCK = dict(BURSTS={2041: 8, 497: 4, 449: 30}, FACING=(2041, 497, 449), DROP={}, MANY=8, **fximpact.LARGE)      # fximpact's, for the struck one's scripts
LINES = {(64, 120): 10, (48, 40): 2}      # and the lines kept of 497's streak effects, by (streaks, length): two bursts, a spray an explosion
# What keeps each model's bones near the 104 the game has shown: Garuru Tomahawk's 22 puffs of 10 frames drawn together (fxflock), Giga Cross
# Freezer's 40 sparks of one frame with bones of their own, a spark's place free for the next once it is under a fifth of its light, and the
# explosions over the one Garuru Tomahawk hits drawn anew every 4 ticks, which is a frame of theirs
# script -> the effect it throws at the enemy: Metal Wolf Claw's beam of ice and Garuru Tomahawk's missile leave along their line and never
# stop in DCB, whose enemy stands nearer than DW3's (thrown)
THROWN = {1108: 3, 1109: 2}
# model -> (from, to): its bones are drawn while their z in it is between the two. Giga Cross Freezer's rain is ten missiles a model that wait
# at z 0 for their turn, over the top of DCB's picture, and stop at z -6300, under its floor; K times that is more than a bone's place can
# say (32767), where they would hang still in the air
FLIGHTS = {11102: (-30, -6000)}
TUNE = {1109: ((fxflock, dict(MANY=8)),), 1110: ((fxflock, dict(MANY=64)), (wg_fx, dict(lasts=lambda r: faded(r, 0.2)))), 497: ((fxflock, dict(STEP=4)),)}


def faded(r, low):
    """wg_fx.lasts, to when the effect's light is LOW of its own"""
    return r['period'] + int(256 * (1 - low)) // max(abs(r.get('speed', 0)), 1) if 69 <= r.get('mode', 0) <= 75 and r.get('period') else 10000


def streaks(page, r, live, ages, sizes, k, rng, most, base=fxparts.streaks, **more):
    """fxparts.streaks, with LINES' say on how many lines"""
    return base(page, r, live, ages, sizes, k, rng, LINES.get((r.get('streaks'), r.get('length')), most), **more)


def transfer(model, idle, dcb, A, twin, frame, k, shift, base=dcbattacks.transfer):
    """dcbattacks.transfer, with the chest (a root in DW3) posed as DCB's, where it hangs from the hindquarters: the turn DCB gives it over
    them, about DCB's own joint, which is taken to be where it would be in DW3's idle (K times DCB's offset from the hindquarters' joint).
    And the two roots raised by what the pose's lowest point is under DCB's own: reared up, DW3's longer hindquarters put the hind paws up
    to 500 under the floor (and the head as much under DCB's), never lowered"""
    row = base(model, idle, dcb, A, twin, frame, k, shift); d = twin[CHEST]; M = D.mat_zyx; mul = rigfit.mul; tr = rigfit.tr
    assert dcb['bones'][d]['parent'] == twin[HIND]
    on = lambda R, v: [sum(R[i][j] * v[j] for j in range(3)) for i in range(3)]
    hind = M(row[HIND][1]); rest = M(idle[HIND][1])
    turn = mul(mul(A[HIND], M(frame[d][1])), tr(A[CHEST]))                            # the chest over the hindquarters, DW3's axes
    own = mul(tr(rest), M(idle[CHEST][1]))                                             # and in DW3's idle
    off = on(tr(rest), [idle[CHEST][0][a] - idle[HIND][0][a] for a in range(3)])      # DW3's chest origin from the hindquarters', idle
    joint = on(A[HIND], [k * c for c in dcb['bones'][d]['pos']])                      # DCB's chest joint there
    arm = on(tr(own), [off[a] - joint[a] for a in range(3)])                          # the origin from the joint, in the chest's own axes
    ARM[:] = arm; now = on(A[HIND], [k * c for c in frame[d][0]]); arm = on(turn, arm)
    pos = on(hind, [now[a] + arm[a] for a in range(3)])
    row[CHEST] = (tuple(int(round(row[HIND][0][a] + pos[a])) for a in range(3)), todcbm.euler_zyx(mul(hind, turn)), row[CHEST][2])
    sunk = max(lowest(model, row, twin) - k * lowest(dcb, frame, range(len(frame))) - shift[1], 0)      # DW3's hips are farther behind the joint
    for b in (CHEST, HIND): row[b] = ((row[b][0][0], int(round(row[b][0][1] - sunk)), row[b][0][2]),) + tuple(row[b][1:])
    return row


def lowest(model, pose, bones):
    """the lowest point (y points down) of the BONES' meshes under POSE"""
    W = D.fk(model, pose)
    return max(sum(W[b][1][j] * v[j] for j in range(3)) + W[b][1][3] for b in bones for v in model['bones'][b]['verts'])


def body_of(model, dcb, twin, clip, poses, wait, k, shift, base=dcbattacks.body_of):
    """dcbattacks.body_of, with what hangs from DCB's chest at DCB's own joint of it, which is not DW3's chest's origin (transfer's ARM off it)"""
    body = base(model, dcb, twin, clip, poses, wait, k, shift); turned = {}

    def chest(bone, t):
        m = body(bone, t)
        if bone != twin[CHEST]: return m
        i = min(max(min(max(t - dcbattacks.BLEND, 0) // 2, len(clip) - 1) - wait, 0), len(poses) - 1)      # body_of's own pose of the tick
        if i not in turned: turned[i] = D.fk(model, poses[i])[CHEST]
        return [m[r][:3] + [m[r][3] - sum(turned[i][r][j] * ARM[j] for j in range(3)) / k] for r in range(3)]
    return chest


def frames(model, clips, pak, clip, k, mirror_x=True, shift=(0, 0, 0), base=dcbcamera.frames, **more):
    """dcbcamera.frames for a model that is DCB's the same way round (TWIN: no mirror), which the game stands turned half round: DCB's camera
    with its x turned as the model's is (omnimon.py's)"""
    return base(model, clips, pak, clip, k, mirror_x=False, shift=(-shift[0],) + tuple(shift[1:]), **more)


def thrown(script_pak, sub, k, shift, enemy, base):
    """-> wg_fx's run, FLIGHT and thrown_at for the script SUB, whose effect THROWN[SUB] goes to the enemy as DCB's law has it go (speed x t +
    accel x t x t along z, level), in the ticks that takes to where DW3 stands the enemy; it and what hangs from it are over there, where
    the script cuts to the one that is hit and DCB's other script plays"""
    ident = THROWN[sub]; r = next(r for t, ev, i, kind, r in base(script_pak, sub) if ev == 'create' and i == ident)
    far = lambda t: r.get('moveSpeed', 0) * t + r.get('moveAccel', 0) * t * t
    way = (k * r.get('pos.z', 0) + shift[2] - enemy[2]) / k; flight = next(t for t in range(1, 1000) if far(t) >= way)

    def run(script_pak, sub):
        out = []; hung = set()
        for t, ev, i, kind, r in base(script_pak, sub):
            if ev == 'create' and i == ident: r = dict(r, **{'pos2.z': -5000})      # wg_fx.build's sign of a thrown one
            if ev == 'create' and r.get('target', 0) == ident and r.get('source', 0) == -1: hung.add(i)
            if ev == 'on' and (i == ident or i in hung): out.append((t + flight, 'off', i, kind, None))
            out.append((t, ev, i, kind, r))
        return sorted(out, key=lambda e: e[0])
    return dict(run=run, FLIGHT=flight, thrown_at=lambda from0, enemy, u: [from0[0], from0[1], from0[2] + (enemy[2] - from0[2]) * far(u * flight) / far(flight)])


def in_flight(base):
    """wg_fx.model_of, a model of FLIGHTS with each bone of its animation at no size out of its flight, and the flight about its root: the
    root (not drawn: DCB's camera never has it) is put half way along it, which the bones' places are counted from"""
    def model_of(epak, sub, *more):
        bones, faces, clip = base(epak, sub, *more)
        if sub not in FLIGHTS or not clip: return bones, faces, clip
        start, end = FLIGHTS[sub]; mid = (start + end) / 2; root = next(n for n, b in enumerate(bones) if b['parent'] < 0); rows = []
        for row in clip:
            (x, y, z), rot = row[root][:2]; a = rot[0] * math.pi / 2048; assert not rot[1] and not rot[2]      # the flight is the root's z
            there = ((x, y - mid * math.sin(a), z + mid * math.cos(a)),) + tuple(row[root][1:])
            rows.append([there if n == root else ((b[0][0], b[0][1], b[0][2] - mid), b[1], b[2] if end < b[0][2] < start else (0, 0, 0))
                         + tuple(b[3:]) for n, b in enumerate(row)])
        return bones, [f for f in faces if f[0]['bone'] != root], rows
    return model_of


def flashed(make, run):
    """the effect maker MAKE under its script's TUNE, its flashes in DCB's colours (fxmodes.flashes); RUN: the events it reads"""
    def made(script_pak, sub, *more):
        with contextlib.ExitStack() as tune:
            for module, names in TUNE.get(sub, ()): tune.enter_context(fximpact.swapped(module, **names))
            if sub in THROWN: tune.enter_context(fximpact.swapped(wg_fx, **thrown(script_pak, sub, *more[2:5], wg_fx.run)))
            r = make(script_pak, sub, *more)
        drawn = fxrun.RAND.getstate()
        r['flashes'] = fxmodes.flashes(wg_fx.instances(run(script_pak, sub))[0], wg_fx.CLIP_AT); fxrun.RAND.setstate(drawn)
        return r
    return made


def build(src, pak, out, fx=wg_fx.build):
    """SRC: DW3's 0550.bin; PAK: DCB's F/174, with E/1108-1110 in ../E; OUT: the model file to write. FX: as phoenixmon.build's; unless told,
    wg_fx.build and fximpact.build with this module's laws. E/2041, 497 and 449 go there too, for IMPACTS"""
    if fx is wg_fx.build:
        fx = {**{e[0]: flashed(wg_fx.build, lambda p, s: wg_fx.run(p, s)) for e in EFFECTS.values()},
              **{e[0]: flashed(fximpact.build, fximpact.events) for e in IMPACTS.values()}}
    swapped = fximpact.swapped
    ours = dict(BURSTS=BURSTS, FACING=FACING, model_of=in_flight(wg_fx.model_of), sprite_sheet=fxmodes.sprite_sheet, sprite_frame=fxmodes.sprite_frame)
    with swapped(fxrun, run=fxmodes.run), swapped(dcbattacks, transfer=transfer, body_of=body_of), swapped(fxparts, streaks=streaks):
        laws = swapped(dcbfx, state=fxmodes.flown), swapped(fximpact, state=fxmodes.struck, **STRUCK)
        with swapped(wg_fx, **ours), laws[0], laws[1], swapped(dcbcamera, frames=frames):
            return dcbattacks.build(sys.modules[__name__], src, pak, out, fx)
