"""Field NPCs from Digimon World 2 models: the idle of a DW2 Digimon as a Digimon World 2003 model file (fighter format: kb/docs/battle_models.md,
dw2-extractor/dw2todw3.py), the same file for every motion the field asks (patches/src/field/field_mode/actor_control.c.patch, npc3d).
  python tools/dw2_npc.py [name ...]        (no names = all of NPCS)
Input: DW2_EXPORT, the extractor's output (default ../../DW2-export/digimon): model.json and image.bin of each Digimon. The DW2 data is the
player's own, extracted from their disc: the output (data/custom/<fid>.bin) is local and never shipped.
The file: entry 0 the motions, 1 the bones, 2 the texture, then each bone's keys and mesh. Ticks run at 60 Hz, a DW2 pose lasts 2 of them.
Needs numpy."""
import json, math, os, struct, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.environ.get("DW2_EXPORT", os.path.join(HERE, "..", "..", "DW2-export", "digimon"))
OUT = os.environ.get("NPC_OUT", os.path.join(HERE, "..", "data", "custom"))
# DW2 folder, file id (platform/npc3d.c), height in model units (the DW3 Agumon is 1205 tall): the field's sprites are about this big
NPCS = [("194_Wizardmon", 8180, 1600), ("233_Gatomon", 8181, 1150), ("182_Gomamon", 8182, 900), ("055_Piximon", 8183, 1300),
        ("003_Agumon", 8184, 1205),
        ("145_Veemon", 8185, 1100),
        ("031_Patamon", 8188, 800),
        ("011_Numemon", 8189, 1000),
        ("048_Leomon", 8190, 2100),
        ("092_Guardromon", 8191, 1800),
        ("042_Etemon", 8193, 2000),
        ("065_MetalEtemon", 8194, 2400),
        ("012_MetalGreymon", 8195, 2400),
        ("211_MagnaAngemon", 8196, 2200),
        ("187_Garudamon", 8197, 2400),
        ("184_Togemon", 8198, 1700),
        ("146_Flamedramon", 8199, 1700),
        ("070_WaruMonzaemon", 8200, 1500),
        ("141_Datamon", 8201, 1500)]
# the motion each Digimon stands in (default A:0, the battle idle): letter and index in its model.json
ANIM = {}
# the arm chains (bones, shoulder to hand) turned to hang: DW2's idle is a fighting stance; CROSS: arms folded
ARMS = {"003_Agumon": [[3, 4, 5], [6, 7, 8]], "017_Gabumon": [[3, 4, 5], [6, 7, 8]], 
        "042_Etemon": [[3, 4, 5], [6, 7, 8]], "065_MetalEtemon": [[3, 4, 5], [6, 7, 8]], "145_Veemon": [[13, 14, 15], [16, 17, 18]],
        "146_Flamedramon": [[15, 16], [17, 18]], "012_MetalGreymon": [[4, 5, 6], [7, 8, 9]], "092_Guardromon": [[4, 5, 6], [7, 8, 9]],
        "184_Togemon": [[1, 2], [3, 4]], "211_MagnaAngemon": [[18, 19, 20], [21, 22, 23]], "045_Biyomon": [[3, 4, 5], [6, 7, 8]]}
CROSS = set()
# the anthropomorphic ones stand as a person: legs straight down, the torso upright (root, hip, head bones)
LEGS = {}
UPRIGHT = {}
END = 30000
FEET = 10            # the model's y points down: its lowest point sits here, on the field's floor
SLOTS = 64           # the motions the file answers to: all the same loop
TOL_POS, TOL_ROT, TOL_SCALE = 3, 4, 6

def archive(entries, header_slots=None):
    """u32 offsets then the entries, 4-aligned"""
    n = header_slots or len(entries)
    out = bytearray(4 * n); offs = []
    for e in entries:
        while len(out) % 4: out.append(0)
        offs.append(len(out)); out += e
    for i, o in enumerate(offs): out[4 * i:4 * i + 4] = struct.pack("<I", o)
    return bytes(out)

def euler(M):
    """a DW2 pose's 3x3 (4.12) -> (rotation in 1/4096 turns, Rz*Ry*Rx; scale in 4096)"""
    M = np.array(M, float).reshape(3, 3) / 4096.0
    s = np.linalg.norm(M, axis=0)
    if (s == 0).any(): return (0, 0, 0), (0, 0, 0)
    R = M / s
    if np.linalg.det(R) < 0: s[0] = -s[0]; R[:, 0] = -R[:, 0]
    ry = math.asin(max(-1, min(1, -R[2][0])))
    if abs(R[2][0]) < 0.99999: rx = math.atan2(R[2][1], R[2][2]); rz = math.atan2(R[1][0], R[0][0])
    else: rx = math.atan2(-R[1][2], R[1][1]); rz = 0
    k = 4096 / (2 * math.pi)
    return tuple(int(round(a * k)) for a in (rx, ry, rz)), tuple(int(round(max(-7.99, min(7.99, x)) * 4096)) for x in s)

def idle_poses(model, sel="A:0", arms=None, cross=False, legs=(), up=None):
    """[frame][bone] = (position, rotation, scale) of a motion of a motion file, "letter:index": A:0 is DW2's battle idle"""
    letter, ix = sel.split(":")
    A = next(a for fn, a in sorted(model["animfiles"].items()) if fn[0] == letter)
    an = next(a for a in A["anims"] if a["index"] == int(ix) and a["frames"])
    out = []; st = None
    for fr in an["frames"]:
        row = []
        for b in range(len(model["bones"])):
            t = A["keys"][b]
            if not t: row.append(((0, 0, 0), (0, 0, 0), (4096, 4096, 4096))); continue
            r, tr = t[min(fr[b], len(t) - 1)]
            rot, sc = euler(r); row.append((tuple(tr), rot, sc))
        if up: row = upright(model, row, *up)
        if arms: row, st = hang(model, row, arms, cross, st, legs)
        out.append(row)
    if up:    # a person standing: the body (torso, arms, legs) holds frame 0's pose and breathes; the rest (wings, head, tail) keeps its motion
        root = up[0]; n = len(out)
        fixed = {b for b, bo in enumerate(model["bones"]) if bo["parent"] < 0} | {b for c in list(arms) + list(legs) for b in c}
        for b, bo in enumerate(model["bones"]):    # the head too, with what hangs from it: it does not sway
            a = b
            while a >= 0 and a != up[2]: a = model["bones"][a]["parent"]
            if a == up[2]: fixed.add(b)
        out = [[(q[0], q[1], tuple(int(c * (1 + 0.015 * math.sin(2 * math.pi * i / n))) for c in q[2])) if b == root else q for b, q in enumerate([out[0][b] if b in fixed else out[i][b] for b in range(len(out[0]))])] for i in range(n)]
    return out

def rot_between(a, b):
    """the rotation that takes the unit vector a to b (Rodrigues)"""
    v = np.cross(a, b); c = float(np.dot(a, b))
    if c < -0.9999: return np.diag([1.0, -1.0, -1.0])
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K / (1 + c)

def fk(model, row):
    """the world matrices and positions of the bones posed as ROW"""
    nb = len(row); M = [rotm(r) * (np.array(s) / 4096.0)[None, :] for p, r, s in row]
    Wl, Wt = [None] * nb, [None] * nb
    for b, bo in enumerate(model["bones"]):
        p = bo["parent"]
        Wl[b] = M[b] if p < 0 else Wl[p] @ M[b]
        Wt[b] = np.array(row[b][0], float) if p < 0 else Wt[p] + Wl[p] @ np.array(row[b][0], float)
    return Wl, Wt

def world_verts(model, Wl, Wt, bones):
    V = [(Wl[b] @ np.array(model["bones"][b]["verts"], float).T).T + Wt[b] for b in bones if len(model["bones"][b]["verts"])]
    return np.concatenate(V) if V else np.zeros((0, 3))

def penetration(model, row, arms, ci):
    """how many vertices of the arm CI lie inside the body (the other bones): per band of height, the body's box in x and z, shrunk a little"""
    Wl, Wt = fk(model, row); chain = {b for c in arms for b in c}
    body = world_verts(model, Wl, Wt, [b for b in range(len(row)) if b not in chain]); arm = world_verts(model, Wl, Wt, arms[ci])
    if not len(body) or not len(arm): return 0
    band = 80.0; bb = np.floor(body[:, 1] / band).astype(int); n = 0
    for v in arm:
        i = int(math.floor(v[1] / band)); sel = body[(bb >= i - 1) & (bb <= i + 1)]
        if len(sel) < 3: continue
        lo, hi = sel.min(axis=0), sel.max(axis=0); m = 0.12 * (hi - lo)
        if lo[0] + m[0] < v[0] < hi[0] - m[0] and lo[2] + m[2] < v[2] < hi[2] - m[2]: n += 1
    return n

OUTS = (0.18, 0.35, 0.55, 0.8, 1.1)   # how far out (x per unit down) an arm may be turned to clear the body

def upright(model, row, root, hip, head):
    """a person standing: the root (the torso) turned so that the way from the hip to the head points straight up"""
    Wl, Wt = fk(model, row); v = Wt[head] - Wt[hip]; v /= np.linalg.norm(v)
    N = rot_between(v, np.array([0.0, -1.0, 0.0])) @ Wl[root]
    rot, sc = euler(np.round(N * 4096).astype(int)); out = list(row); out[root] = (out[root][0], rot, sc)
    return out

def point_down(model, b, N, side):
    """a hand hanging: its mesh (seen from the wrist) points down, as the forearm does"""
    V = np.array(model["bones"][b]["verts"], float)
    if len(V) < 3: return N
    v = N @ V.mean(0)
    if np.linalg.norm(v) < 1: return N
    t = np.array([side * 0.1, 1.0, 0.0])
    return rot_between(v / np.linalg.norm(v), t / np.linalg.norm(t)) @ N

def flat_foot(model, b, N):
    """a foot flat on the floor: the long axis of its mesh (the toes') turned horizontal, its heading kept"""
    V = np.array(model["bones"][b]["verts"], float)
    if len(V) < 3: return N
    C = V - V.mean(0); a = np.linalg.eigh(C.T @ C)[1][:, 2]
    v = N @ a; v /= np.linalg.norm(v); h = np.array([v[0], 0.0, v[2]])
    if np.linalg.norm(h) < 1e-3: return N
    return rot_between(v, h / np.linalg.norm(h)) @ N

def hang(model, row, arms, cross, st=None, legs=(), fore=0.0):
    """DW2 fights with its arms up: each arm chain (bones from shoulder to hand) is turned to hang, outward as far as it takes not to cut through the body (the first frame's choice, OUTS, is kept for the rest); with cross, the forearms lie across the chest. Returns (pose, outs)"""
    Wl, Wt = fk(model, row); chains = list(arms) + list(legs); outs = st["outs"] if st else None

    def apply(outs, cache):
        Nl = list(Wl); out = list(row)
        for ci, chain in enumerate(chains):
            side = 1.0 if Wt[chain[0]][0] > 0 else -1.0
            for k, b in enumerate(chain):
                if k + 1 < len(chain):
                    d = Wt[chain[k + 1]] - Wt[b]; d /= np.linalg.norm(d)
                    if cross and ci < len(arms) and k == 1: want = np.array([-side * 1.0, -0.1, -0.35 * side])    # the forearm: across, one over the other
                    elif cross and ci < len(arms): want = np.array([side * 0.1, 1.0, -0.25])
                    else: want = np.array([side * outs[ci], 1.0, -fore if k and ci < len(arms) else 0.0])      # fore: the forearm (and its sleeve) lies forward, not to the floor
                    Q = rot_between(d, want / np.linalg.norm(want))
                if b in cache: Nl[b] = cache[b]       # the first frame's orientation: the limb does not spin with the stance's motion
                else:
                    N = Q @ Wl[b]
                    if ci >= len(arms) and k == len(chain) - 1: N = flat_foot(model, b, N)
                    elif legs and not cross and k == len(chain) - 1: N = point_down(model, b, N, side)
                    Nl[b] = cache[b] = N
                p = model["bones"][b]["parent"]
                m = Nl[b] if p < 0 else np.linalg.inv(Nl[p]) @ Nl[b]      # a root chain's first bone has no parent (Nl[-1] was the last bone's)
                rot, sc = euler(np.round(m * 4096).astype(int))
                out[b] = (out[b][0], rot, sc)
        return out

    if st is None:
        outs = [OUTS[0]] * len(arms) + [0.0] * len(legs)
        if not cross:
            for ci in range(len(arms)):
                best = None
                for o in (OUTS[:2] if legs else OUTS):     # a person's arms stay close to the body
                    outs[ci] = o; score = penetration(model, apply(outs, {}), arms, ci) + 3 * o
                    if best is None or score < best[0]: best = (score, o)
                outs[ci] = best[1]
        st = {"outs": outs, "cache": {}}
    return apply(st["outs"], st["cache"]), st

def rotm(r):
    a, b, c = (x * 2 * math.pi / 4096 for x in r)
    Rx = np.array([[1, 0, 0], [0, math.cos(a), -math.sin(a)], [0, math.sin(a), math.cos(a)]])
    Ry = np.array([[math.cos(b), 0, math.sin(b)], [0, 1, 0], [-math.sin(b), 0, math.cos(b)]])
    Rz = np.array([[math.cos(c), -math.sin(c), 0], [math.sin(c), math.cos(c), 0], [0, 0, 1]])
    return Rz @ Ry @ Rx

def extent(model, pose):
    """the lowest and highest y (y points down) of the model posed as POSE, by forward kinematics"""
    W = [None] * len(pose); lo, hi = 1e9, -1e9
    for b, bo in enumerate(model["bones"]):
        L = np.eye(4); L[:3, :3] = rotm(pose[b][1]) * (np.array(pose[b][2]) / 4096.0)[None, :]; L[:3, 3] = pose[b][0]
        W[b] = L if bo["parent"] < 0 else W[bo["parent"]] @ L
        V = np.array(bo["verts"], float)
        if len(V):
            y = (W[b] @ np.c_[V, np.ones(len(V))].T).T[:, 1]; lo, hi = min(lo, y.min()), max(hi, y.max())
    return lo, hi

def r16(v): return max(-32768, min(32767, int(round(v))))

def unwrap(vals):
    out = [vals[0]]
    for v in vals[1:]:
        while v - out[-1] > 2048: v -= 4096
        while v - out[-1] < -2048: v += 4096
        out.append(v)
    return out

def simplify(pts, tol):
    """Ramer-Douglas-Peucker over [(frame, (x, y, z))] in time: linear interpolation between the keys kept reproduces the rest within TOL"""
    if len(pts) <= 2: return list(pts)
    (f0, v0), (f1, v1) = pts[0], pts[-1]
    worst, wi = -1, 0
    for i in range(1, len(pts) - 1):
        f, v = pts[i]; t = (f - f0) / (f1 - f0) if f1 != f0 else 0
        err = max(abs(v[k] - (v0[k] + (v1[k] - v0[k]) * t)) for k in range(3))
        if err > worst: worst, wi = err, i
    if worst <= tol: return [pts[0], pts[-1]]
    return simplify(pts[:wi + 1], tol)[:-1] + simplify(pts[wi:], tol)

def track(pts, tol):
    keys = simplify(pts, tol)
    if keys[-1][0] != END: keys.append((END, keys[-1][1]))
    return b"".join(struct.pack("<4h", *[r16(c) for c in v], f) for f, v in keys)

def mesh_archive(bone):
    v = bone["verts"]; nn = bone["normals"]
    vb = struct.pack("<h4x", len(v)) + b"".join(struct.pack("<3h", *p) for p in v)
    nb = struct.pack("<h4x", len(nn)) + b"".join(struct.pack("<3h", *p) for p in nn)
    groups = {}
    for f in bone["faces"]: groups.setdefault((len(f["v"]) == 4, f["blend"], f["clut"]), []).append(f)
    cmd = bytearray()
    for (quad, semi, clut), fs in sorted(groups.items(), key=lambda kv: kv[0]):
        cmd += bytes([0xD1, 0x80 | (1 if quad else 0), 0x91, 0xC1, 0xE0 | (1 if semi else 0), 0xA0, 0xB0])
        cmd += bytes([0x01, 0, 0, 0, (clut & 63) * 16, clut >> 6, 0])
        for f in fs:
            cmd += bytes([0]) + bytes(f["v"]) + bytes(f["c"])
            for u, w in f["uv"]: cmd += bytes([u, w])
    cmd.append(0xFF)
    return archive([vb, nb, bytes(cmd)], 6)

def tim_archive(image, wpx=128, h=256):
    hw = wpx // 4
    tim = struct.pack("<II", 0x10, 0) + struct.pack("<IHHHH", 12 + len(image), 0, 0, hw, h) + image
    return struct.pack("<II", 8, 0) + tim

def motions(ticks):
    """SLOTS entries, all the same: the pose of tick 0 to TICKS-1, then back to tick 1 (the model starts a motion at its key 1)"""
    steps = struct.pack("<4h", 0, ticks, 0, ticks) + struct.pack("<4h", 1, 0, -32768, 1) + struct.pack("<4h", 0x7FFF, 0, 0, 0)
    head = SLOTS * 4
    return struct.pack("<%dI" % SLOTS, *([head] * SLOTS)) + steps

STEP = 2        # ticks between two poses (dw1_npc.py slows its sleepers)

def build(name, fid, height, sel="A:0", arms=None, feet=None):
    d = os.path.join(SRC, name)
    model = json.load(open(os.path.join(d, "model.json")))
    image = open(os.path.join(d, "image.bin"), "rb").read()
    P = idle_poses(model, sel, ARMS.get(name) if arms is None else arms, name in CROSS, LEGS.get(name, ()), UPRIGHT.get(name)); n = len(P); nb = len(model["bones"])
    lo, hi = extent(model, P[0]); k = height / (hi - lo)
    # scale: the meshes and the distances between joints; the feet on the floor: the roots lifted
    for bo in model["bones"]: bo["verts"] = [[r16(c * k) for c in v] for v in bo["verts"]]
    P = [[(tuple(c * k for c in p), r, s) for p, r, s in row] for row in P]
    lo, hi = extent(dict(bones=[dict(parent=bo["parent"], verts=bo["verts"] if not feet or i in feet else []) for i, bo in enumerate(model["bones"])]), P[0]); lift = FEET - hi      # feet: the floor is theirs
    P = [[((p[0], p[1] + lift, p[2]) if model["bones"][b]["parent"] < 0 else p, r, s) for b, (p, r, s) in enumerate(row)] for row in P]
    ticks = STEP * n
    entries = [None, None, None]                       # motions, bones, texture
    key_ix, mesh_ix = {}, {}
    for b in range(nb):
        seq = [(STEP * i, P[i][b]) for i in range(n)] + [(ticks, P[0][b])]       # the last key is the first pose: the loop closes
        rots = list(zip(*[unwrap([s[1][1][ax] for s in seq]) for ax in range(3)]))
        pos = [(f, tuple(p[0])) for f, p in seq]; rot = [(f, tuple(r)) for (f, p), r in zip(seq, rots)]; scl = [(f, tuple(p[2])) for f, p in seq]
        key_ix[b] = len(entries)
        entries.append(archive([track(pos, TOL_POS), track(rot, TOL_ROT), track(scl, TOL_SCALE), struct.pack("<4h", 0, 0, END, 0)]))
    for b in range(nb): mesh_ix[b] = len(entries); entries.append(mesh_archive(model["bones"][b]))
    entries[0] = motions(ticks)
    bl = struct.pack("<II", 2, nb)
    for b in range(nb): bl += struct.pack("<III", model["bones"][b]["parent"] + 1, mesh_ix[b], key_ix[b])
    entries[1] = bl
    entries[2] = tim_archive(image)
    data = archive(entries)
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, "%04d.bin" % fid)
    tmp = path + ".tmp"
    open(tmp, "wb").write(data); os.replace(tmp, path)
    return dict(name=name, fid=fid, bones=nb, frames=n, ticks=ticks, scale=round(k, 3), height=round(hi - lo + 0, 1), size=len(data))

if __name__ == "__main__":
    want = sys.argv[1:]
    for name, fid, height in NPCS:
        if not want or any(w.lower() in name.lower() for w in want): print(json.dumps(build(name, fid, height, os.environ.get("NPC_ANIM") or ANIM.get(name, "A:0"))))
