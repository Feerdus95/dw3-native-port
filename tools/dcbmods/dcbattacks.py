"""A Digimon's Digital Card Battle attacks on Digimon World 2003's own model of it, for the rigs that are not DCB's bone for bone.

wargreymon.py's way (the disc's model file kept and added to: the attacks' frames on each bone's key tracks, a motion and a signature script with
DCB's camera an attack), with the pose taken across two rigs whose bones are turned differently (rigfit.py). The Digimon's own module is the RIG
build() is given: BONES and SCRIPTS (the file's entries: the bone list and the action scripts), TWIN (DW3 bone -> DCB bone), FLOOR (the height
DCB's floor goes to), MOTIONS, SIGNATURES, BLAST, SOUNDS and EFFECTS as wargreymon.py's, FLASH when its flashes have a colour and LOOPS when DCB holds
looping sounds. See phoenixmon.py. IMPACTS, when it has them, are as EFFECTS: DCB's effect script of the Digimon that is hit (fximpact.py), played
over the target from the cut on; STRUCK, {name: value}, is put on fximpact.py while those are made (SIZE, PLACE, FRONT)."""
import os, struct
import dcb2dw3 as D, todcbm, dcbcamera, dcbscript, fxparts, fxrun, rigfit
import fximpact
from wargreymon import BLEND, extend_motions, lead, rows
from wg_fx import CLIP_AT, duration

ENEMY_Z = -11500.0      # the enemy, that far ahead in the fighter's own space (wargreymon.py's)
EYE = [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]


def load(src, rig):
    """-> the file's entries, its bones (parent, verts), the idle's first pose, each bone's keys entry (wargreymon.load, the entries being RIG's)"""
    ents = D.split_archive(open(src, 'rb').read()); bl = ents[rig.BONES]; n = struct.unpack_from('<I', bl, 4)[0]
    frame = D.motions_of(ents[0])[0][0][2]
    bones = []; idle = []; keys = []
    for b in range(n):
        par, me, ke = struct.unpack_from('<3I', bl, 8 + 12 * b); mv = D.split_archive(ents[me])[0]; cnt = struct.unpack_from('<h', mv, 0)[0]
        bones.append(dict(parent=par - 1, verts=[struct.unpack_from('<3h', mv, 6 + 6 * i) for i in range(cnt)]))
        tr = [rows(t, 0) for t in D.split_archive(ents[ke])[:3]]; keys.append(ke)
        idle.append(tuple(tuple(D.sample([(k[3], k[:3]) for k in t], frame)) for t in tr))
    return ents, dict(bones=bones), idle, keys


def adrift(dcb, frame, d, Aw, k, shift):
    """-> (pos, rot) of a root of DW3's whose twin D hangs from another bone in DCB (Imperialdramon's chest, a root beside its hips in DW3):
    where and how DCB's pose has that bone in its world"""
    M = D.fk(dcb, frame)[d]; size = [sum(M[i][j] ** 2 for i in range(3)) ** 0.5 or 1.0 for j in range(3)]
    rot = todcbm.euler_zyx(rigfit.mul([[M[i][j] / size[j] for j in range(3)] for i in range(3)], rigfit.tr(Aw)))
    return tuple(int(round(k * M[a][3] + shift[a])) for a in range(3)), rot


def transfer(model, idle, dcb, A, twin, frame, k, shift):
    """a DCB pose on DW3's bones. Each bone takes its twin's rotation between the two binds: A(parent) * R * A(bone)^T, which leaves the part where
    DCB has it in the world. The root goes where DCB's does (K times, plus SHIFT); the others keep DW3's own offsets (the two skeletons' differ: DW3's
    Phoenixmon has a smaller head, other legs) plus what DCB moves its own by. A size goes to the axes the bind turns it onto"""
    row = []
    for w, bone in enumerate(model['bones']):
        if w not in twin: row.append(idle[w]); continue      # a part DCB's rig doesn't have stays as DW3's idle has it
        d = twin[w]; par = bone['parent']; Ap = A[par] if par >= 0 else EYE
        rot = todcbm.euler_zyx(rigfit.mul(rigfit.mul(Ap, D.mat_zyx(frame[d][1])), rigfit.tr(A[w])))
        if par < 0: pos = tuple(int(round(k * frame[d][0][a] + shift[a])) for a in range(3))
        else:
            moved = [frame[d][0][a] - dcb['bones'][d]['pos'][a] for a in range(3)]
            pos = tuple(int(round(idle[w][0][a] + k * sum(Ap[a][j] * moved[j] for j in range(3)))) for a in range(3))
        if par < 0 and dcb['bones'][d]['parent'] >= 0: pos, rot = adrift(dcb, frame, d, A[w], k, shift)
        row.append((pos, rot, tuple(int(round(sum(A[w][a][j] ** 2 * frame[d][2][j] for j in range(3)))) for a in range(3))))
    return row


def body_of(model, dcb, twin, clip, poses, wait, k, shift):
    """-> body(bone, tick) for an effect's maker (wg_fx.build's BODY): the fighter's DCB bone as a 3x4 in DCB's space at a script tick, CLIP being
    the padded clip and POSES its DW3 poses after WAIT of them. The axes are DCB's own; the joint is where DW3's twin bone has it, taken back to
    DCB's space, so what hangs from a bone stays on the model where the two skeletons differ"""
    back = {d: w for w, d in sorted(twin.items(), reverse=True)}; cache = {}

    def body(bone, t):
        i = min(max(t - BLEND, 0) // 2, len(clip) - 1)
        if i not in cache: cache[i] = (D.fk(dcb, clip[i]), D.fk(model, poses[min(max(i - wait, 0), len(poses) - 1)]))
        M, W = cache[i]
        return [list(M[bone][r][:3]) + [(W[back[bone]][r][3] - shift[r]) / k if bone in back else M[bone][r][3]] for r in range(3)]
    return body


def heard(rig, sounds, voices, cut):
    """-> [(tick, (DW3 sound, time))] for dcbscript.build: DCB's SOUNDS [(tick, sound)] and the ones on VOICES (fxparts.voices), one of each a tick. A
    loop (the rig's LOOPS) is held as long as DCB holds it, or until the CUT to the target at most: the hit's own sounds come then. The game plays one
    timed sound a script and drops what comes meanwhile, so what plays during a loop has the time -1: over it (patches, battle_script.c). The
    tick a loop ends at is still its own: the script runs before the sound's task is gone (executeTask)"""
    loops = getattr(rig, 'LOOPS', {})
    held = sorted({(t, loops[n], min(t + d, cut) - t) for t, n, d in voices if n in loops and d and t < cut})
    once = dict.fromkeys((t, rig.SOUNDS[n]) for t, n in sounds + [(t, n) for t, n, _ in voices if n not in loops] if n in rig.SOUNDS)
    over = lambda t: any(a <= t <= a + d for a, _, d in held)
    return [(t, (i, d)) for t, i, d in held] + [(t, (i, -1) if over(t) and not time else (i, time)) for t, (i, time) in once]


def keyed(pak, clip):
    """-> [(tick, sound)]: the sounds of the clip's own keys, which DCB plays as it starts for each (loadNextAnimationKeyframe): the first's when
    the clip is played, the second's 4 x the first key's duration in ticks later (wargreymon.lead) and the others' 2 x their key's after it"""
    b = open(pak, 'rb').read(); i, s, o, sz = next(c for c in todcbm.chunks(b) if c[:2] == (1, clip))
    raw = b[o:o + sz]; n = struct.unpack_from('<i', raw, 0)[0]; out = []; t = BLEND
    for j, key in enumerate(D.anim(raw if 0 < n < 5000 and sz == 4 + n * 772 else D.decompress(b, o))[1]):
        out += [(t, key[1] - 1)] * bool(key[1]); t += (2 if j else 4) * key[0]
    return out


def build(rig, src, pak, out, fx=None):
    """SRC: DW3's model file; PAK: DCB's F entry of the Digimon, with its E paks in ../E; OUT: the model file to write. FX makes the effect models:
    a function as wg_fx.build, or {DCB effect script: one}, each writing its NNNN.bin beside OUT; an attack without one plays with no effect model,
    DCB's sounds and the hit when DCB's attack is over. -> a report: the fits, the size, each script's ticks"""
    ents, model, idle, keys = load(src, rig)
    drawn = fxrun.RAND.getstate(); fxrun.RAND.seed(1)      # the effect scripts' dice: the same every build, whatever was built before
    dcb, _, clips, loops = D.load_dcb(pak, None, {}, face=False); rest = clips[0][loops[0] or 0:]      # face=False: DCB's own turns (wargreymon.py)
    A, fits, k = rigfit.bind(model, dcb, rig.TWIN)
    # DCB's idle over DW3's own spot (where its loop has the root on average: a flier's sways), its floor on DW3's
    shift = (-k * sum(f[dcb['root']][0][0] for f in rest) / len(rest), rig.FLOOR, -k * sum(f[dcb['root']][0][2] for f in rest) / len(rest))
    if hasattr(rig, 'ORIGIN'): shift = (k * rig.ORIGIN[0], rig.FLOOR, k * rig.ORIGIN[2])      # a rig whose root is not over its spot says where DCB's origin goes
    timeline = {}; motions = {}; posed = {}; os.makedirs(os.path.dirname(out), exist_ok=True)
    epak = lambda sub: os.path.join(os.path.dirname(pak), '..', 'E', str(sub))
    raw = dict(clips); wait = {c: lead(pak, c) for c, _ in rig.MOTIONS.values()}; over = {}
    for script, (m, clip, _) in rig.SIGNATURES.items():      # DCB's effects outlast the clip: its last pose is held until they are over
        over[script] = duration(pak, rig.EFFECTS[script][0])
        clips[clip] = [clips[clip][0]] * wait[clip] + clips[clip]
        clips[clip] = clips[clip] + [clips[clip][-1]] * max((over[script] - BLEND + 1) // 2 - len(clips[clip]), 0)
    for m, (clip, first) in rig.MOTIONS.items():
        # the wait for DCB's ease into its first key is one long blend from the idle, not the key held still
        poses = D.near_idle([transfer(model, idle, dcb, A, rig.TWIN, f, k, shift) for f in clips[clip][wait[clip]:]], idle); n = 2 * len(poses)
        blend = BLEND + 2 * wait[clip]; posed[m] = poses
        for i in range(n): timeline[first + i] = (D.lerp_pose(poses, min(i / 2, len(poses) - 1)), m)
        motions[m] = [(0, blend, 0, 0), (blend, n, first, first + n - 1), (blend + n, 0, -32768, blend + n - 10), (32767, 0, 0, 0)]
    frames = sorted(timeline)
    for b, ke in enumerate(keys):
        tracks = D.split_archive(ents[ke])
        for t, tol in enumerate((D.TOL_POS, D.TOL_ROT, D.TOL_SCALE)):
            old = rows(tracks[t], 0); old = old[:next((i for i, r in enumerate(old) if r[3] >= D.END), len(old))]
            new = D.track([(f, tuple(int(round(c)) for c in timeline[f][0][b][t]), timeline[f][1]) for f in frames], tol)
            tracks[t] = D.pack_track([(r[3], r[:3]) for r in old] + new)
        ents[ke] = D.archive(tracks)
    ents[0] = extend_motions(ents[0], motions)
    parts = D.split_archive(ents[rig.SCRIPTS]); told = {}
    for script, (m, clip, hits) in rig.SIGNATURES.items():
        cam = dcbcamera.frames(dcb, raw, pak, clip, k, mirror_x=True, pelvis=dcb['root'], shift=shift)
        cam = [cam[0]] * wait[clip] + cam      # the camera's channel is the clip's: it waits with it
        sub, ident, fid = rig.EFFECTS[script]; make = fx.get(sub) if isinstance(fx, dict) else fx
        shown = []; flashes = []; cut = over[script]      # the cut to the target: when DCB's attack is over, or when a thrown effect arrives
        events = fxrun.run(pak, sub); sounds = [(t + CLIP_AT, i) for t, ev, i, _, _ in events if ev == 'sound']; voices = fxparts.voices(events, CLIP_AT)
        if make:
            r = make(pak, sub, epak(sub), os.path.join(os.path.dirname(out), '%04d.bin' % fid), k, shift, (shift[0], idle[0][0][1] * 0.8, ENEMY_Z),
                     body_of(model, dcb, rig.TWIN, clips[clip], posed[m], wait[clip], k, shift))
            shown = [(0, ident)]; flashes = r['flashes']; sounds = r['sounds']; voices = r['voices']; cut = r['thrown'][1] if r['thrown'] else r['ticks']
        sounds = sounds + [(t, n) for t, n in keyed(pak, clip) if t < cut]      # the clip's own, while the attacker is in sight
        blast = rig.BLAST[script]; hear = getattr(rig, 'HEARD', heard); sounds = hear(rig, sounds, voices, cut)      # the Megas': dcbsounds.heard
        hit = fximpact.HIT; struck = None; ring = []
        if make and script in getattr(rig, 'IMPACTS', {}):      # DCB's other script, the struck one's: its effects over the target, started by the cut
            sub2, ident2, fid2 = rig.IMPACTS[script]; at = cut + fximpact.LATE; made = fx.get(sub2, fximpact.build) if isinstance(fx, dict) else fximpact.build
            with fximpact.swapped(fximpact, **getattr(rig, 'STRUCK', {})):      # the rig's own of fximpact's: its size, its place, FRONT
                struck = made(pak, sub2, epak(sub2), os.path.join(os.path.dirname(out), '%04d.bin' % fid2)); place = fximpact.PLACE
            shown = shown + [(at, ident2, place)]; blast = None      # DCB's burst stands for the game's own; its plain hit and the sound stay
            hit = max(hit, fximpact.LATE + (struck['hit'] or 0))      # the target reacts when DCB's does, no sooner after the cut than the game's own
            flashes = list(flashes) + [(t + at, *more) for t, *more in struck['flashes']]
            late = lambda rows: [(t + at, *more) for t, *more in rows]
            # a loop over the one that is hit is held as long as DCB holds it, past the hit: the hit's own sound plays over it then
            more = hear(rig, late(struck['sounds' if hear is heard else 'plain']), late(struck['voices']), cut + hit + 20 * (hits - 1) + 120); sounds = sounds + more
            ring = [n for n in range(hits) if any(d > 0 and t <= cut + hit + 20 * n <= t + d for t, (_, d) in more)]
        parts += [b''] * (script + 1 - len(parts))
        parts[script] = dcbscript.build(m, cam, 0, hits, blast == 5, shown, flashes=flashes, sounds=sounds, cut=cut, blast=blast,
                                         tint=getattr(rig, 'FLASH', {}).get(script), hit=hit, over=ring)
        told[script] = dict(motion=m, clip=clip, blend=motions[m][0][1], frames=motions[m][1][1], cut=cut, hits=[cut + hit + 20 * n for n in range(hits)],
                            end=cut + hit + 20 * (hits - 1) + 120, effect=bool(make), size=len(parts[script]),
                            struck=struck and dict(at=cut + fximpact.LATE, ticks=struck['ticks'], react=struck['hit'], sounds=struck['sounds'], flashes=struck['flashes']))
    ents[rig.SCRIPTS] = D.archive(parts)
    data = D.archive(ents); open(out, 'wb').write(data)
    fxrun.RAND.setstate(drawn)      # and for what is built after (WarGreymon's effects come out the same before or after this)
    return dict(out=out, size=len(data), k=round(k, 3), shift=shift, fits=fits, scripts=told)
