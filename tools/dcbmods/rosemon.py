"""Rosemon's Digital Card Battle attacks (Thorn Whipping, Rose Spear, Fascination) on Digimon World 2003's own Rosemon.

The disc's model file (1739) is kept as it is and only added to, as Phoenixmon's (phoenixmon.py): the attacks' frames on each bone's key tracks,
three motions (62, 63, 64) and three signature scripts (18, 19, 20) with DCB's camera. The two rigs have the same parts but for DW3's toes and
its whip and thorn (bones of the model there, an effect in DCB), and DW3's has two roots, the hips and the chest, each with its own place. So
the pose goes over by each part's turn in the world (transfer, put on dcbattacks for the build), the parts without a twin keep the idle's
pose on their parent, and the feet are stood where DCB's are (DW3's legs are longer for its height). The whip hangs as the idle has it in
the world whatever the hand does, and it and the thorn leave while DCB's own whip and spear, effects in the same hands, are shown (OWN).
The camera is DCB's the same way round as the model, which the game stands turned half round (frames, as omnimon.py's)."""
import sys
import dcb2dw3 as D, dcbattacks, dcbcamera, fximpact, fxrun, fxwave, rigfit, todcbm, wg_fx

SOURCE, DCB = 1739, '172'    # DW3's model file (the fighters' file, 460, gives it to Digimon 144 alone: no enemy uses it) and DCB's F entry
BONES, SCRIPTS = 66, 67      # the file's entries: the bone list (FighterInfo's model_entry) and the action scripts
# DW3 bone -> the DCB bone that is the same part (both rigs face -z, the same side: no mirror): the hips, the legs (thigh, shin, foot; DW3's at
# -x first), the chest, the arms (three each), the head, the vine off it (three), the cape (two) and the six leaves of the collar (by shape and
# by their order front to back). DW3's 4 and 8 (the toes), 13 (the left hand's thorn) and 17-19 (the right hand's whip) have none
TWIN = {0: 16, 1: 20, 2: 21, 3: 22, 5: 17, 6: 18, 7: 19, 9: 0, 10: 13, 11: 14, 12: 15, 14: 10, 15: 11, 16: 12, 20: 1, 21: 23, 22: 24, 23: 25,
        24: 2, 25: 3, 26: 9, 27: 6, 28: 5, 29: 4, 30: 8, 31: 7}
LEGS = (1, 2, 3, 4, 5, 6, 7, 8)        # what stands on the floor
WHIP = 17                    # the whip's first bone: it hangs from the hand
DRAWN_IN = 10                # the frames DW3's whip and thorn take to draw into the hand before DCB's own are shown
# DCB effect script -> (its effect that is a part of DW3's model, the bones of that part): DCB's whip and spear are models hung from the hand
OWN = {1102: (0, (17, 18, 19)), 1103: (0, (13, 17, 18, 19))}      # (Rose Spear's is DCB's only weapon: DW3's whip leaves with the thorn)
FLOOR = 0                    # DCB's floor is its y 0, and DW3's
# motion -> (DCB clip, first timeline frame), and script -> (motion, DCB clip, hits): DCB plays clip 1 + the attack (circle, triangle, cross)
MOTIONS = {62: (1, 20000), 63: (2, 21000), 64: (3, 22000)}
SIGNATURES = {18: (62, 1, 1), 19: (63, 2, 1), 20: (64, 3, 1)}      # Thorn Whipping, Rose Spear, Fascination
BLAST = {18: None, 19: None, 20: None}      # no burst of the game's own: IMPACTS has DCB's
# DCB's effect sounds -> DW3's battle sound (id, time) nearest in length, attack and pitch (each one's samples measured: DCB's bank SE0 against
# the port's data/sounds): the whip drawn and the spear's glint (89), the lashes (129, 102), the spear's hum (72), its thrust (86) and burst (131,
# 133), Fascination's swell (91) and rings (98), and over the Digimon that is hit the lashes (86, 133), the spear (139, 133) and the hearts (98, 102).
# The clips' own keys (dcbattacks.keyed) play 86 again, six times in Thorny Whipping and once in Rose Spear, and 84 once in Rose Spear
SOUNDS = {72: (24, 0), 84: (27, 0), 86: (57, 0), 89: (30, 0), 91: (33, 0), 98: (39, 0), 102: (29, 0), 129: (32, 0), 131: (61, 0), 133: (51, 0), 139: (45, 0)}
LOOPS = {}                   # none of them is a loop in DCB's bank
# script -> (DCB effect script and E pak, the effect model's id in the port, its file)
EFFECTS = {18: (1102, 493, 7163), 19: (1103, 494, 7164), 20: (1104, 495, 7165)}
# and the same for DCB's second script of each attack (skills[1]), the one of the Digimon that is hit: played over the target (fximpact.py)
IMPACTS = {18: (2054, 496, 7166), 19: (2077, 497, 7167), 20: (470, 498, 7168)}
STRUCK = fximpact.LARGE      # they are made for the game's big enemies, and what DCB draws over everything in front of them
EYE = dcbattacks.EYE


def binder(idle):
    """-> rigfit.bind for this rig. The two games' meshes are not one shape seen two ways: rigfit.match's best fit of a part on its twin is off by
    0.05 to 0.57 of its size (rigfit.GOOD is 0.05: none passes, and rigfit.bind has no size to give), so no turn is read from them. But the two
    rigs rest alike (with no rotation, the limbs hang along +y, the feet point to -z, chest and head rise along -y), and where the shapes do tell
    (hips, chest, arms, head, vine, cape) the best fit is within a few degrees of no turn: every A is the identity. The size is the whole
    body's, sole to crown as each game stands it, DW3's over DCB's: what DCB's camera and effects are held against (DW3's legs alone are
    1.4 times longer than that)"""
    def bind(model, dcb, twin):
        tall = lambda m, pose: D.extent(m, pose)[0] - D.extent(m, pose)[1]
        k = tall(model, idle) / tall(dcb, REST[0])
        return [EYE] * len(model['bones']), [(w, twin.get(w), None, None, 0.0, False) for w in range(len(model['bones']))], k
    return bind


REST = []; AT = {}; GONE = {}      # the build's: DCB's rest pose, id of a pose of DCB's -> (its clip, its frame), clip -> {DW3 bone: the frame it leaves at}


def load_dcb(path, *more, base=D.load_dcb, **named):
    """D.load_dcb, the fighter's poses noted by their clip and frame (transfer is given the pose alone)"""
    model, image, clips, loops = base(path, *more, **named)
    if 0 in clips and not REST:
        REST.append(clips[0][loops[0] or 0]); AT.update({id(f): (c, n) for c, frames in clips.items() for n, f in enumerate(frames)})
    return model, image, clips, loops


def frames(model, clips, pak, clip, k, mirror_x=True, shift=(0, 0, 0), base=dcbcamera.frames, **more):
    """dcbcamera.frames for a model that is DCB's the same way round (TWIN: no mirror): the game stands the fighter turned half round, its +x
    at the stage's -x, and a script's camera has the stage's x as it is, so DCB's camera goes over with its x turned (omnimon.py's)"""
    return base(model, clips, pak, clip, k, mirror_x=False, shift=(-shift[0],) + tuple(shift[1:]), **more)


def leaves(pak):
    """-> GONE: the frame of each attack's clip from which DCB's own effect stands for a part of DW3's model (OWN): the script tick it is turned
    on at (wg_fx.CLIP_AT after DCB's), as dcbattacks.build lays the clip's frames on the script's ticks"""
    out = {}; drawn = fxrun.RAND.getstate()      # the scripts' dice left as they were
    for script, (motion, clip, _) in SIGNATURES.items():
        ident, bones = OWN.get(EFFECTS[script][0], (None, ())); first = dcbattacks.BLEND + 2 * dcbattacks.lead(pak, clip)
        on = next((t for t, ev, i, _, _ in wg_fx.run(pak, EFFECTS[script][0]) if ev == 'on' and i == ident), None)
        if on is not None: out[clip] = {w: -(-(on + wg_fx.CLIP_AT - first) // 2) for w in bones}
    fxrun.RAND.setstate(drawn)
    return out


def lowest(model, pose, bones):
    """the largest y (y points down) of the BONES' vertices under POSE"""
    M = D.fk(model, pose)
    return max(M[b][1][0] * v[0] + M[b][1][1] * v[1] + M[b][1][2] * v[2] + M[b][1][3] for b in bones for v in model['bones'][b]['verts'])


def transfer(model, idle, dcb, A, twin, frame, k, shift):
    """dcbattacks.transfer for two rigs that don't hang their parts alike. A bone with a twin is turned in the world as its twin is (the twin's
    world turn times A(bone)^T), whatever its parent does; one without keeps the idle's pose on its parent, but the whip, which keeps the
    idle's turn in the world (it hangs), and what DCB's own effect stands for, which shrinks to no size by the frame that is shown at (GONE). DW3's second root
    (the chest) stays on the first (the hips) as the idle has it, plus what DCB moves its twin by. Then both roots go down or up so that the
    lowest point of the legs is as high over the floor as DCB's is, K times, and never under it (DCB's own feet sink up to 39 units into its
    floor in Thorn Whipping)"""
    turns = [[r[:3] for r in m] for m in D.fk(dcb, [(p, r, (4096, 4096, 4096)) for p, r, _ in frame])]
    row = []; world = []; roots = [w for w, b in enumerate(model['bones']) if b['parent'] < 0]
    clip, n = AT.get(id(frame), (None, 0)); hung = [m[:3] for m in D.fk(model, [(p, r, (4096, 4096, 4096)) for p, r, _ in idle])[WHIP]]
    for w, bone in enumerate(model['bones']):
        par = bone['parent']; up = world[par] if par >= 0 else EYE
        if w not in twin:
            world.append(hung if w == WHIP else rigfit.mul(up, D.mat_zyx(idle[w][1]))); rot = todcbm.euler_zyx(rigfit.mul(rigfit.tr(up), world[w]))
            left = min(max((GONE.get(clip, {}).get(w, 1 << 30) - n) / DRAWN_IN, 0), 1); size = [c * left for c in idle[w][2]]
            row.append((tuple(int(round(c)) for c in idle[w][0]), rot if w == WHIP else tuple(int(round(c)) for c in idle[w][1]), tuple(int(round(c)) for c in size))); continue
        d = twin[w]; world.append(rigfit.mul(turns[d], rigfit.tr(A[w]))); rot = todcbm.euler_zyx(rigfit.mul(rigfit.tr(up), world[w]))
        moved = [frame[d][0][a] - dcb['bones'][d]['pos'][a] for a in range(3)]; over = dcb['bones'][d]['parent']
        if par < 0 and over < 0: pos = [k * frame[d][0][a] + shift[a] for a in range(3)]
        elif par < 0: pos = [row[roots[0]][0][a] + idle[w][0][a] - idle[roots[0]][0][a] + k * sum(turns[over][a][j] * moved[j] for j in range(3)) for a in range(3)]
        else: pos = [idle[w][0][a] + k * sum(A[par][a][j] * moved[j] for j in range(3)) for a in range(3)]
        row.append((tuple(int(round(c)) for c in pos), rot, tuple(int(round(sum(A[w][a][j] ** 2 * frame[d][2][j] for j in range(3)))) for a in range(3))))
    drop = int(round(min(k * lowest(dcb, frame, sorted({twin[w] for w in LEGS if w in twin})), 0) + shift[1] - lowest(model, row, LEGS)))
    for w in roots: row[w] = ((row[w][0][0], row[w][0][1] + drop, row[w][0][2]),) + row[w][1:]
    return row


# the effects' makers (fxwave.py): the scripts whose streaks follow DCB's law and how many lines at most, and for Rose Spear's sparks on the
# struck one's bone 0 the height its other effects are at. Their rings that face DCB's camera lie square to the line between the two Digimon
MAKERS = {1102: fxwave.attack(), 1103: fxwave.attack(most=60), 1104: fxwave.attack(bursts={1104: 36}),
          2054: fxwave.struck(bursts={2054: 3}, most=3, step=4), 2077: fxwave.struck(bursts={2077: 36}, height={2077: -205}), 470: fxwave.struck()}


def build(src, pak, out, fx=MAKERS):
    """SRC: DW3's 1739.bin; PAK: DCB's F/172, with E/1102-1104 in ../E; OUT: the model file to write. FX: the effect models' makers,
    {DCB effect script: a function as wg_fx.build, or as fximpact.build for those of IMPACTS (E/2054, 2077 and 470 go there too)}; with None
    the attacks play with no effect model (dcbattacks.build)"""
    rig = sys.modules[__name__]; idle = dcbattacks.load(src, rig)[2]; REST.clear(); AT.clear(); GONE.clear(); GONE.update(leaves(pak))
    with fximpact.swapped(rigfit, bind=binder(idle)), fximpact.swapped(dcbattacks, transfer=transfer), fximpact.swapped(D, load_dcb=load_dcb), \
         fximpact.swapped(dcbcamera, frames=frames):
        return dcbattacks.build(rig, src, pak, out, fx)
