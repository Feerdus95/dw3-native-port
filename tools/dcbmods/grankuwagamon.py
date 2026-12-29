"""GranKuwagamon's Digital Card Battle attacks (X-Scissor Claw, Grand Darkness, Z Black Hole) on Digimon World 2003's own GranKuwagamon.

The disc's model file (508) is kept as it is and only added to, as Phoenixmon's (phoenixmon.py): the attacks' frames on each bone's key tracks,
three motions (62, 63, 64) and three signature scripts (18, 19, 20) with DCB's camera. Its own signature (technique 99) stays as it is.
The two rigs are the same beetle cut another way, which dcbattacks.py takes across with three things of this rig's own (rigged()):
DW3's thorax is a second root beside the abdomen where DCB hangs it from the abdomen; each root's joint is somewhere else in its mesh, so a root
goes where DCB has the mesh and not the joint; and DW3's front and hind legs have a foot of their own (bones 3, 6, 14, 17) where DCB's lower
leg is one piece: a front foot keeps the idle's pose on its shin and the two together are fitted to DCB's piece, a hind one, whose idle bends
the ankle, is fitted with its shin each to its own part of the piece.
build() also has the effect models made beside OUT (7169-7171.bin, and 7172-7174.bin for what DCB plays over the one that is hit) with
fxlaws.py's laws, which these scripts need."""
import math, sys
import dcb2dw3 as D, dcbattacks, dcbcamera, dcbfx, fxface, fximpact, fxlaws, rigfit, todcbm, wg_fx
from wargreymon import lead

SOURCE, DCB = 508, '182'     # DW3's model file (the fighters' file, 460, gives it to Digimon 230 alone: no enemy uses it) and DCB's F entry
BONES, SCRIPTS = 1, 4        # the file's entries: the bone list (FighterInfo's model_entry) and the action scripts
# DW3 bone -> the DCB bone that is the same part (both rigs face -z, the same side: no mirror): abdomen, the hind legs (-x, +x: thigh, shin and
# DW3's foot), thorax, head, its horn, the mandibles (-x, +x), the front legs (+x, -x), the middle legs (+x, -x), the lower wings (+x, -x)
# and the upper ones (-x, +x)
TWIN = {0: 0, 1: 20, 2: 21, 3: 21, 4: 18, 5: 19, 6: 19, 7: 1, 8: 2, 9: 3, 10: 5, 11: 4, 12: 6, 13: 7, 14: 7, 15: 8, 16: 9, 17: 9,
        18: 10, 19: 11, 20: 12, 21: 13, 22: 14, 23: 15, 24: 17, 25: 16}
FEET = {14: 13, 17: 16}      # DW3's front feet -> the shin each one makes DCB's lower leg with, the way the idle has the two
HIND = {3: 2, 6: 5}          # and the hind ones, whose idle bends the ankle: shin and foot are each fitted to its part of DCB's piece
REMADE, LOOSE = (1, 4, 13, 16), 0.1      # the hind thighs and the front shins, remade for DW3: their fit is taken up to this misfit (rigfit.GOOD is 0.05)
FLOOR = 0                    # DCB's floor is its y 0, and DW3's: both stand on it
ORIGIN = (0, 0, 0)             # DCB's own origin is the fighter's spot (dcbattacks.build): the root is the abdomen, well behind it in both games
# motion -> (DCB clip, first timeline frame), and script -> (motion, DCB clip, hits): DCB plays clip 1 + the attack (circle, triangle, cross)
MOTIONS = {62: (1, 20000), 63: (2, 21000), 64: (3, 22000)}
SIGNATURES = {18: (62, 1, 1), 19: (63, 2, 1), 20: (64, 3, 1)}      # X-Scissor Claw, Grand Darkness, Z Black Hole
BLAST = {18: None, 19: None, 20: None}      # no burst of the game's own on the hit: DCB's second scripts stand for it (IMPACTS)
# DCB's effect sounds -> DW3's battle sound (id, time) nearest in length, attack and pitch (each one's samples measured: DCB's bank SE0 against
# the port's data/sounds): the swell (97), the blast (66) and its long tail (72), the two explosions (144, the same samples as DW3's 65, and
# 141, which DCB plays with it), the slash (140), the crack (131), the pulse Z Black Hole repeats (103), its burst (105) and the hit's snap (139).
# Of the sounds the clips' own keys play (dcbattacks.keyed), 112 (twice in Z Black Hole, 6 ticks before each slash) and 0 (once in X-Scissor Claw)
SOUNDS = {0: (21, 0), 112: (51, 0), 97: (38, 0), 66: (20, 0), 72: (24, 0), 144: (65, 0), 141: (65, 0), 140: (30, 0), 131: (61, 0), 103: (44, 0), 105: (56, 0), 139: (60, 0)}
# what DCB holds on a voice -> DW3's looping sound, held as long: X-Scissor Claw's rumble, Grand Darkness's swell, Z Black Hole's hum (111 is no
# loop in DCB's bank, but 588 ticks long and stopped after 118)
LOOPS = {95: 36, 107: 35, 111: 47}
# script -> its flashes' colour, as DCB's fades: the purple X-Scissor Claw's hit fades to, and for Grand Darkness one for its five (yellow, pink
# and white over the attacker, orange twice over the one that is hit: their mean)
FLASH = {18: (100, 10, 200), 19: (255, 168, 148)}
# script -> (DCB effect script and E pak, the effect model's id in the port, its file)
EFFECTS = {18: (1132, 499, 7169), 19: (1133, 500, 7170), 20: (1134, 501, 7171)}
# and the same for DCB's second script of each attack (skills[1]), the one of the Digimon that is hit: played over the target (fximpact.py)
IMPACTS = {18: (2064, 502, 7172), 19: (2032, 503, 7173), 20: (2013, 504, 7174)}
STRUCK = fximpact.LARGE      # they are made for the game's big enemies, and what DCB draws over everything in front of them
# the effect scripts' own tables (fxlaws.makers): the most lines one burst of streaks draws, the scripts whose camera-facing rings are crossed
# discs (none: each is keyed to face the script's camera, fxface.py), the effects left out (2064's model 4330, 52 bytes and no texture, is what DCB's camera rides: DW3's stays the enemy's own) and the
# sprites an effect may have with bones of their own. The game has been tried with 104 bones a file at most
BURSTS = {1132: 16, 1134: 8, 2064: 11, 2032: 14}
FACING = ()
DROP = {2064: (100,)}
MANY = 8
DOT = 2.5                    # half the side of a spinning streak's dot (fxlaws's 7 are squares as big as the fighter's claws in DW3's framing)
GAP = 3                      # the most poses between two cameras of a script: the signature's opening has the camera, and a move that began under it is lost
LEGS = (1, 4, 12, 15, 18, 20)      # the thighs: each leg is turned at the hip until its lowest point is as high as DCB's leg's (planted)
RIBBON = 4                   # ticks a stretch of Grand Darkness's four wing trails stands for (wg_fx's 2 makes 151 bones of the file)


def centre(verts): return [sum(v[a] for v in verts) / len(verts) for a in range(3)]


def part(P, Q, starts, s, rounds=20):
    """-> the turn, the move, the size and the misfit that sit DCB's piece Q on DW3's part P of it (p ~ s A q + t), the best from the STARTS
    [(A, t)]: each of P's points paired with the nearest of the piece's and fitted again (rigfit.match pairs both ways, which a part of a piece
    can't be). The size is fitted too once the pairs are of enough points to tell it"""
    found = []; s0 = s
    for A, t in starts:
        s = s0
        for n in range(rounds + 1):
            M = [[s * sum(A[i][j] * q[j] for j in range(3)) + t[i] for i in range(3)] for q in Q]
            near = [min(range(len(Q)), key=lambda n: sum((M[n][a] - p[a]) ** 2 for a in range(3))) for p in P]
            if n == rounds or len(set(near)) < 4: break
            pairs = [Q[n] for n in near]; A, _ = rigfit.horn(pairs, P); (qc, qs), (pc, ps) = rigfit.spread(pairs), rigfit.spread(P)
            s = min(max(ps / qs, 0.8 * s0), 1.25 * s0); t = [pc[i] - s * sum(A[i][j] * qc[j] for j in range(3)) for i in range(3)]
        e = (sum(sum((M[n][a] - p[a]) ** 2 for a in range(3)) for n, p in zip(near, P)) / len(P)) ** 0.5 / rigfit.spread(P)[1]
        found.append((e, len(found), A, t, s))
    e, _, A, t, s = min(found)
    return A, t, s, e


def rigged(pak, base_dcb, base_load, base_bind, base_transfer, base_body):
    """D.load_dcb, dcbattacks.load, rigfit.bind and dcbattacks' transfer and body_of for this rig -> the five, to stand for them while it is built"""
    kept = {}; roots = []; ankle = {}      # filled on the way: DCB's idle, DW3's, the bones with no parent, each hind foot's turn on its shin

    def load_dcb(path, *more, **named):
        r = base_dcb(path, *more, **named)
        if path == pak: kept['rest'] = r[2][0][r[3][0] or 0]      # the fighter's own (the effects' models are loaded with it too)
        return r

    def load(src, rig):
        ents, model, idle, keys = base_load(src, rig)
        kept['idle'] = idle; roots[:] = [w for w, b in enumerate(model['bones']) if b['parent'] < 0]
        return ents, model, idle, keys

    def bind(model, dcb, twin):
        whole = [dict(b) for b in model['bones']]; idle = kept['idle']
        for foot, shin in FEET.items():      # a front shin is fitted with its foot on it, as the idle has it: the two are DCB's one piece
            pos, rot, scale = idle[foot]; R = D.mat_zyx(rot)
            whole[shin]['verts'] = list(whole[shin]['verts']) + [[sum(R[i][j] * v[j] * scale[j] / 4096 for j in range(3)) + pos[i] for i in range(3)]
                                                                 for v in model['bones'][foot]['verts']]
        A, fits, k = base_bind(dict(model, bones=whole), dcb, twin); fits = {f[0]: f for f in fits if f[0] not in FEET}
        verts = lambda w: (dcb['bones'][twin[w]]['verts'], whole[w]['verts'])
        for w in REMADE:      # their one fit stands, loose as it is: the parent's turn (rigfit.bind's way) is a quarter turn off
            found, size = rigfit.match(*verts(w)); turn, e = found[0]
            if e <= LOOSE and (len(found) < 2 or found[1][1] > e + rigfit.TIE): A[w] = turn; fits[w] = (w, twin[w], round(e, 4), round(size, 3), round(rigfit.angle(turn), 1), True)
        for foot, shin in FEET.items(): A[foot] = A[shin]
        W = D.fk(model, idle); M = D.fk(dcb, kept['rest']); spot = (k * ORIGIN[0], FLOOR, k * ORIGIN[2]); moved = {}
        for w in [*HIND.values(), *HIND]:      # a hind shin and its foot, each a part of DCB's one piece
            d = twin[w]; back = rigfit.tr([row[:3] for row in W[w]]); Q, P = verts(w)
            at = [k * M[d][r][3] + spot[r] - W[w][r][3] for r in range(3)]      # a first guess: where the two idles have them
            starts = [(rigfit.mul(back, [row[:3] for row in M[d]]), [sum(back[i][j] * at[j] for j in range(3)) for i in range(3)])]
            for turn in rigfit.turns():      # and the 24 turns of the axes, the shin's knee on the piece's joint and the foot's ankle where the shin's fit has it
                if w in HIND: s0 = HIND[w]; joint = [sum(A[s0][j][i] * (idle[w][0][j] - moved[s0][j]) for j in range(3)) / kept[s0] for i in range(3)]
                else: joint = [0.0, 0.0, 0.0]
                starts.append((turn, [-k * sum(turn[i][j] * joint[j] for j in range(3)) for i in range(3)]))
            A[w], moved[w], kept[w], e = part(P, Q, starts, k)
            fits[w] = (w, d, round(e, 4), round(kept[w], 3), round(rigfit.angle(A[w]), 1), 'part')
        for foot, shin in HIND.items():
            off = rigfit.mul(A[shin], rigfit.tr(A[foot])); ankle[foot] = todcbm.euler_zyx(off)
            gap = [idle[foot][0][i] + sum(off[i][j] * moved[foot][j] for j in range(3)) - moved[shin][i] for i in range(3)]
            fits[foot] += (round(sum(c * c for c in gap) ** 0.5),)      # how far the foot ends from DCB's, its joint being DW3's
        kept['mid'] = {w: (centre(model['bones'][w]['verts']), centre(dcb['bones'][twin[w]]['verts'])) for w in roots}
        return A, [fits[w] for w in sorted(fits)], k

    def transfer(model, idle, dcb, A, twin, frame, k, shift):
        M = D.fk(dcb, frame); frame = list(frame)
        for w in roots:      # a root's twin as a root: where and how it is turned in DCB's space, whatever it hangs from there
            d = twin[w]; frame[d] = (tuple(M[d][r][3] for r in range(3)), todcbm.euler_zyx([row[:3] for row in M[d]]), frame[d][2])
        row = base_transfer(model, idle, dcb, A, twin, frame, k, shift)
        for w in roots:      # and its mesh where DCB has its twin's: the middle of the one on the middle of the other
            d = twin[w]; mine, theirs = kept['mid'][w]; R = D.mat_zyx(row[w][1])
            at = [k * (M[d][r][3] + sum(M[d][r][j] * theirs[j] for j in range(3))) + shift[r] - sum(R[r][j] * mine[j] for j in range(3)) for r in range(3)]
            row[w] = (tuple(int(round(c)) for c in at),) + tuple(row[w][1:])
        for foot in [*FEET, *HIND]:      # DCB's lower leg does not bend: the foot stays on its shin, a front one as the idle has it, a hind one as DCB's piece
            row[foot] = (tuple(int(round(c)) for c in idle[foot][0]), ankle.get(foot) or tuple(int(round(c)) for c in idle[foot][1]), tuple(int(round(c)) for c in idle[foot][2]))
        return planted(model, dcb, twin, row, M, k, shift[1])

    def body_of(model, dcb, twin, clip, poses, wait, k, shift):
        """a root's joint is DCB's own: its mesh is where DCB's is (transfer), the joint in it is not"""
        return base_body(model, dcb, {w: d for w, d in twin.items() if w not in roots}, clip, poses, wait, k, shift)

    return load_dcb, load, bind, transfer, body_of


def keys(fr, tol=220.0, base=dcbcamera.keys):
    """dcbcamera.keys with no more than GAP poses between two of them: the game's own opening of a signature holds the camera for its first
    ticks, and a camera's move begun meanwhile never ends (Grand Darkness's first was 110 ticks long: the view stayed the opening's until the
    next, and flew through the fighter to it)"""
    out = [0]
    for key in base(fr, tol)[1:]:
        while key - out[-1] > GAP: out.append(out[-1] + GAP)
        out.append(key)
    return out


def planted(model, dcb, twin, row, M, k, floor, most=0.25):
    """ROW (a pose of DW3's) with each leg turned at its hip, in the upright plane it reaches out in, until its lowest point is as high as the
    lowest of DCB's leg under the pose's matrices M, and no lower than the floor: the two legs are not cut alike, and the same turns leave DW3's feet as much as 400 units
    over or under the floor (of its 4100 of height)"""
    kids = lambda w: [w] + [c for b, bone in enumerate(model['bones']) if bone['parent'] == w for c in kids(b)]
    at = lambda m, v: [sum(m[i][j] * v[j] for j in range(3)) + m[i][3] for i in range(3)]
    for _ in range(5):      # the lowest point may be another after the turn
        W = D.fk(model, row)
        for thigh in LEGS:
            chain = kids(thigh); hip = [W[thigh][i][3] for i in range(3)]; up = model['bones'][thigh]['parent']
            low = max((at(W[b], v) for b in chain for v in model['bones'][b]['verts']), key=lambda p: p[1])
            want = k * max(at(M[twin[b]], v)[1] for b in chain if b in twin for v in dcb['bones'][twin[b]]['verts']) + floor; want = min(want, floor)      # DCB's own sink as much as 19 of its units
            out = math.hypot(low[0] - hip[0], low[2] - hip[2]); down = low[1] - hip[1]; far = math.hypot(out, down)
            if out < 1 or abs(want - low[1]) < 1: continue
            turn = math.asin(max(-1.0, min(1.0, (want - hip[1]) / far))) - math.atan2(down, out); turn = max(-most, min(most, turn))
            u = [(low[0] - hip[0]) / out, 0.0, (low[2] - hip[2]) / out]; n = [-u[2], 0.0, u[0]]; c, s = math.cos(turn), math.sin(turn)      # u x down: turns u to down
            X = [[0, -n[2], n[1]], [n[2], 0, -n[0]], [-n[1], n[0], 0]]; R = [[c * (i == j) + s * X[i][j] + (1 - c) * n[i] * n[j] for j in range(3)] for i in range(3)]
            P = [list(W[up][i][:3]) for i in range(3)] if up >= 0 else [[1, 0, 0], [0, 1, 0], [0, 0, 1]]
            local = rigfit.mul(rigfit.mul(rigfit.mul(rigfit.tr(P), R), P), D.mat_zyx(row[thigh][1]))
            row[thigh] = (row[thigh][0], todcbm.euler_zyx(local), row[thigh][2])
    return row


def frames(model, clips, pak, clip, k, mirror_x=True, shift=(0, 0, 0), base=dcbcamera.frames, **more):
    """dcbcamera.frames for a model that is DCB's the same way round (TWIN: no mirror), as omnimon.py's: the game stands the fighter turned half
    round, its +x at the stage's -x, and a script's camera has the stage's x as it is. The clip's camera is kept in DCB's own space, a pose
    each with the ones the clip waits for (dcbattacks.build), for the effects that face it (fxface.py)"""
    own = [[(-p[0], -p[1], p[2] - dcbcamera.STAGE_Z) for p in pair] for pair in base(model, clips, pak, clip, 1.0, mirror_x=False, **more)]
    fxface.VIEW['now'] = fxface.camera(own[:1] * lead(pak, clip) + own)
    return base(model, clips, pak, clip, k, mirror_x=False, shift=(-shift[0],) + tuple(shift[1:]), **more)


def facing(make, struck):
    """a maker of fxlaws.makers with what DCB turns to the camera, or draws over everything, keyed to the camera (fxface.py): the attack's own,
    or over the Digimon that is hit (STRUCK) the enemy's"""
    def made(script_pak, sub, epak, out, *more, **named):
        laws, shared = fxlaws.laws, fxlaws.shared; view = fxface.VIEW['now']
        turned = fximpact.swapped(fxlaws, laws=lambda *a, **b: fxface.faced(laws(*a, **b), fxface.sheet_of(epak)), shared=lambda base, flat=None: shared(base), DOT=DOT)
        if struck: seen = fximpact.swapped(fximpact)      # the enemy's own camera is fximpact's to face (its FRONT, by STRUCK)
        else: seen = fximpact.swapped(dcbfx, state=fxface.state(dcbfx.state, view, more[3]))
        with turned, seen, fximpact.swapped(wg_fx, spec=fxface.spec(wg_fx.spec), textured_ring=fxface.textured_ring):
            return make(script_pak, sub, epak, out, *more, **named)
    return made


def build(src, pak, out, fx=True):
    """SRC: DW3's 0508.bin; PAK: DCB's F/182, with E/1132-1134 in ../E; OUT: the model file to write. FX: the effect models' makers, {1132: one,
    ...} (fxlaws.makers' unless told); with None the attacks play with no effect model (dcbattacks.build). E/2064, 2032 and 2013 go there too,
    for IMPACTS"""
    rig = sys.modules[__name__]; struck = [e[0] for e in IMPACTS.values()]
    fx = {sub: facing(make, sub in struck) for sub, make in fxlaws.makers(rig).items()} if fx is True else fx
    load_dcb, load, bind, transfer, body_of = rigged(pak, D.load_dcb, dcbattacks.load, rigfit.bind, dcbattacks.transfer, dcbattacks.body_of)
    with fximpact.swapped(D, load_dcb=load_dcb), fximpact.swapped(dcbattacks, load=load, transfer=transfer, body_of=body_of), fximpact.swapped(rigfit, bind=bind), fximpact.swapped(dcbcamera, frames=frames, keys=keys):
        return dcbattacks.build(rig, src, pak, out, fx)
