"""WarGreymon's Digital Card Battle attacks (Terra Force, Great Tornado, Dramon Cutter) on Digimon World 2003's own WarGreymon.

The disc's model file (506) is kept as it is and only added to: each bone's key tracks get the attacks' frames, the motions archive three
entries (62, 63, 64) and the scripts archive the signature scripts (11 Terra Force, 18 Dramon Cutter, 19 Great Tornado) with DCB's camera.
build() also writes the three effect models (7130-7132.bin) beside OUT. install.py runs it from the player's own discs."""
import json, math, os, struct, sys
import dcb2dw3 as D, todcbm, dcbcamera, dcbscript, wg_fx

BONES, SCRIPTS = 44, 47      # the file's entries: the bone list (FighterInfo's model_entry) and the action scripts
# DW3 bone -> the DCB bone that does the same (both rigs face -z, the same side: no mirror). DW3's 21 and 22 are a piece of its own techniques
MAP = {0: 0, 12: 1, 14: 2, 15: 3, 17: 5, 18: 6, 19: 7, 20: 8, 3: 9, 4: 10, 5: 11, 6: 11, 7: 12, 8: 13, 9: 14, 10: 14,
       2: 15, 11: 16, 1: 17, 16: 18, 13: 19, 21: 0, 22: 0}
STILL = (21, 22)             # they keep the idle's pose
FOLLOW = (6, 10)             # the second half of each foot
CHAIN = (4, 8, 18, 20, 15)   # bones whose offset from their parent measures the size: shins, forearms, head
BLEND = 10
# motion -> (DCB clip, first timeline frame), and script -> (motion, clip, frame the target shows, frames it is hit at)
MOTIONS = {62: (1, 20000), 63: (2, 21000), 64: (3, 22000)}
SIGNATURES = {11: (62, 1, 80, 1), 18: (64, 3, 50, 3), 19: (63, 2, 60, 1)}      # script: (motion, DCB clip, -, hits)
# DCB's effect sounds -> DW3's battle sounds (id, time), those its own Terra Force and signatures use
BLAST = {11: 5, 19: 14, 18: None}      # script -> its element's burst on the hit: fire, wind (the game's own), none
SOUNDS = {89: (35, 90), 98: (11, 0), 141: (38, 0), 142: (35, 60)}
# script -> (DCB effect script and E pak, the effect model's id in the port, its file)
EFFECTS = {11: (1105, 460, 7130), 19: (1106, 461, 7131), 18: (1107, 462, 7132)}


def rows(b, o): return [struct.unpack_from('<4h', b, p) for p in range(o, len(b) - 7, 8)]


def extend_motions(mot, new):
    """the motions archive with entries NEW = {motion: steps} added: its table grows, every offset moves with it"""
    n = struct.unpack_from('<I', mot, 0)[0] // 4; offs = [struct.unpack_from('<I', mot, 4 * i)[0] for i in range(n)]
    top = max(max(new) + 1, n); body = bytes(mot[4 * n:]); add = 4 * (top - n)
    offs = [o + add for o in offs] + [0] * (top - n); body += b'\0' * (-len(body) % 4)
    for m, st in sorted(new.items()):
        offs[m] = 4 * top + len(body); body += b''.join(struct.pack('<4h', *s) for s in st)
    return b''.join(struct.pack('<I', o) for o in offs) + body


def load(src):
    """-> the file's entries, its bones (parent, verts), the idle's first pose"""
    ents = D.split_archive(open(src, 'rb').read()); bl = ents[BONES]; n = struct.unpack_from('<I', bl, 4)[0]
    frame = D.motions_of(ents[0])[0][0][2]
    bones = []; idle = []; keys = []
    for b in range(n):
        par, me, ke = struct.unpack_from('<3I', bl, 8 + 12 * b); mv = D.split_archive(ents[me])[0]; cnt = struct.unpack_from('<h', mv, 0)[0]
        bones.append(dict(parent=par - 1, verts=[struct.unpack_from('<3h', mv, 6 + 6 * i) for i in range(cnt)]))
        tr = [rows(t, 0) for t in D.split_archive(ents[ke])[:3]]; keys.append(ke)
        idle.append(tuple(tuple(D.sample([(k[3], k[:3]) for k in t], frame)) for t in tr))
    return ents, dict(bones=bones), idle, keys


def scale_of(model, idle, dcb, rest):
    """DW3's size over DCB's: both come from one rig, so the bones' own offsets give it (the idles' heights don't: DCB's crouches)"""
    lengths = lambda pos: sum(math.hypot(*pos(w)) for w in CHAIN)
    return lengths(lambda w: idle[w][0]) / lengths(lambda w: rest[MAP[w]][0])


def transfer(idle, dcb, frame, k, shift):
    """a DCB pose on DW3's bones: the two rigs share their bind pose, so each bone takes its twin's own rotation as it is. DW3's pelvis and chest
    both turn about DCB's chest joint (DW3's pelvis joint is there); the others keep DW3's offsets plus what DCB's moves them by, K times"""
    M = D.fk(dcb, frame); unit = lambda i: [[M[i][r][c] / math.hypot(M[i][0][c], M[i][1][c], M[i][2][c]) if any(M[i][x][c] for x in range(3)) else 0.0 for c in range(3)] for r in range(3)]
    joint = tuple(int(round(k * M[MAP[12]][a][3] + shift[a])) for a in range(3))
    row = list(idle)
    for w, d in MAP.items():
        if w in STILL: continue
        if w in (0, 12): row[w] = (joint, todcbm.euler_zyx(unit(d)), frame[d][2])
        elif w in FOLLOW: row[w] = (idle[w][0], (0, 0, 0), idle[w][2])      # DW3 splits the foot in two: the second goes with the first
        else:
            moved = tuple(int(round(idle[w][0][a] + k * (frame[d][0][a] - dcb['bones'][d]['pos'][a]))) for a in range(3))
            row[w] = (moved, frame[d][1], frame[d][2])
    return row


# script -> our own camera over a stretch where DCB's hides the move, orbiting the pelvis: (tick, yaw, pitch up, distance); eased from DCB's before
# the second row (the first only says where that starts)
ORBIT = {19: ((96, 35, -20, 12000), (112, 35, -20, 12000), (256, 35, -20, 12000))}
# script -> then, for a fall: the eye stops following and waits below (from tick, there at tick, yaw, distance off the fall's line, eye height), so
# the attacker is seen coming down towards it; the last is the height it mostly looks at
FALL = {19: (180, 204, 35, 16000, 11000, 20500)}


def orbit(cam, way, model, poses, k, shift, fall=None):
    """CAM (dcbcamera.frames, the frame at tick 10 + 2f) with WAY's orbit in its place"""
    out = list(cam); ease = lambda u: u * u * (3 - 2 * u)
    for f in range(len(out)):
        t = 10 + 2 * f
        if not way[0][0] <= t <= way[-1][0]: continue
        i = max(i for i in range(len(way) - 1) if way[i][0] <= t)
        a, b = way[i], way[i + 1]; u = ease((t - a[0]) / (b[0] - a[0]))
        yaw, pitch, dist = (a[j] + (b[j] - a[j]) * u for j in (1, 2, 3))
        y, p = math.radians(yaw), math.radians(pitch)
        M = D.fk(model, poses[min(f, len(poses) - 1)])[model['root']]
        tgt = (M[0][3] * k + shift[0], -(M[1][3] * k + shift[1]), dcbcamera.STAGE_Z + M[2][3] * k + shift[2])
        eye = [tgt[0] - dist * math.cos(p) * math.sin(y), max(tgt[1] + dist * math.sin(p), 300.0), tgt[2] - dist * math.cos(p) * math.cos(y)]
        if fall and t > fall[0]:
            start, there, fyaw, back, height, aim = fall
            M0 = D.fk(model, poses[min((there - 10) // 2, len(poses) - 1)])[model['root']]; y0 = math.radians(fyaw)
            low = (M0[0][3] * k + shift[0] - back * math.sin(y0), height, dcbcamera.STAGE_Z + M0[2][3] * k + shift[2] - back * math.cos(y0))
            v = ease(min((t - start) / (there - start), 1.0))
            eye = [x + (z - x) * v for x, z in zip(eye, low)]
            tgt = (tgt[0], tgt[1] + (aim - tgt[1]) * 0.75 * v, tgt[2])      # it tilts only in part: the fall crosses the frame
        w = ease((t - way[0][0]) / (way[1][0] - way[0][0])) if t < way[1][0] else 1.0
        out[f] = tuple(tuple(x + (z - x) * w for x, z in zip(old, new)) for old, new in zip(cam[f], (eye, tgt)))
    return out


def lead(pak, clip):
    """the poses DCB holds its clip's first key for and todcbm.sim leaves out: DCB eases into that key, then plays it as a key of its own
    (startModelAnimation), 4 x its duration in ticks, two ticks a pose"""
    b = open(pak, 'rb').read()
    for i, s, o, sz in todcbm.chunks(b):
        if i != 1 or s != clip: continue
        raw = b[o:o + sz]; n = struct.unpack_from('<i', raw, 0)[0]
        return 2 * D.anim(raw if 0 < n < 5000 and sz == 4 + n * 772 else D.decompress(b, o))[1][0][0]
    raise KeyError(clip)


def build(src, pak, out):
    """SRC: DW3's 0506.bin; PAK: DCB's F/173, with E/1105-1107 in ../E; OUT: the model file to write"""
    ents, model, idle, keys = load(src)
    # face=False: DCB's own turns, which its camera is made for (the idle's three-quarter view stays)
    dcb, _, clips, loops = D.load_dcb(pak, None, {}, face=False); rest = clips[0][loops[0] or 0]
    k = scale_of(model, idle, dcb, rest)
    # where DCB's origin falls: its idle's feet on DW3's floor, over DW3's own spot
    at = transfer(idle, dcb, rest, k, (0, 0, 0))
    shift = (-at[0][0][0], D.FEET - D.extent(model, at)[0], -at[0][0][2])
    timeline = {}; motions = {}; os.makedirs(os.path.dirname(out), exist_ok=True)
    epak = lambda sub: os.path.join(os.path.dirname(pak), '..', 'E', str(sub))
    raw = dict(clips)
    LEAD = {c: lead(pak, c) for _, (c, _) in MOTIONS.items()}
    for script, (m, clip, _, _) in SIGNATURES.items():      # DCB's effects outlast the clip: its last pose is held until they are over
        clips[clip] = [clips[clip][0]] * LEAD[clip] + clips[clip]
        if script in EFFECTS: clips[clip] = clips[clip] + [clips[clip][-1]] * max((wg_fx.duration(pak, EFFECTS[script][0]) - BLEND + 1) // 2 - len(clips[clip]), 0)
    for m, (clip, first) in MOTIONS.items():
        # the wait for DCB's ease into its first key is one long blend from the idle, not the key held still
        poses = D.near_idle([transfer(idle, dcb, f, k, shift) for f in clips[clip][LEAD[clip]:]], idle); n = 2 * len(poses)
        blend = BLEND + 2 * LEAD[clip]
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
    parts = D.split_archive(ents[SCRIPTS])
    for script, (m, clip, show, hits) in SIGNATURES.items():
        cam = dcbcamera.frames(dcb, raw, pak, clip, k, mirror_x=True, pelvis=dcb['root'], shift=shift)
        cam = [cam[0]] * LEAD[clip] + cam      # the camera's channel is the clip's: it waits with it
        if script in ORBIT: cam = orbit(cam, ORBIT[script], dcb, clips[clip], k, shift, FALL.get(script))
        fx = []; flashes = []; sounds = []; cut = None
        if script in EFFECTS:
            sub, ident, fid = EFFECTS[script]; chest = idle[0][0][1] * 0.8
            body = lambda bone, t, c=clips[clip]: D.fk(dcb, c[min(max(t - BLEND, 0) // 2, len(c) - 1)])[bone]
            r = wg_fx.build(pak, sub, epak(sub), os.path.join(os.path.dirname(out), '%04d.bin' % fid), k, shift,
                            (shift[0], chest, -11500.0), body)      # the enemy, 11500 ahead in the fighter's own space
            fx = [(0, ident)]; flashes = r['flashes']; sounds = [(t, SOUNDS[n]) for t, n in r['sounds'] if n in SOUNDS]
            cut = r['thrown'][1] if r['thrown'] else r['ticks']      # the cut to the target: when the throw arrives, else when DCB's attack is over
        parts += [b''] * (script + 1 - len(parts)); parts[script] = dcbscript.build(m, cam, show, hits, True, fx, flashes=flashes, sounds=sounds, cut=cut, blast=BLAST[script])
    ents[SCRIPTS] = D.archive(parts)
    data = D.archive(ents); open(out, 'wb').write(data)
    return dict(out=out, size=len(data), k=round(k, 3), ticks={m: s[1][1] for m, s in motions.items()})
