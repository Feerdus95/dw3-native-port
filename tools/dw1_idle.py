"""A DW2 Digimon's field idle driven by a motion of Digimon World (USA): the pose of each bone is aimed the way the DW1 bone points, frame by frame.
  python tools/dw1_idle.py [name ...]        (no names = all of MODELS)
Both skeletons share the convention (y down, the front at -z), so the world direction from a bone to its children is the common language; the
bone's twist and every offset stay the DW2 model's own. Bones in KEEP follow the DW2 idle instead (wings). Output: data/custom/<fid>.bin through
dw2_npc.build; the data is the player's own and never shipped. Input: DW1_FILES / DW1_TOOLS (see dw1_npc.py) and DW2_EXPORT (see dw2_npc.py; its model.json needs the normals: re-export with dw2-extractor/dw2model.py).
Leomon's (Flamedramon) keep their own standing pose and take only the motion's change (delta)."""
import json, os, struct, sys
import numpy as np
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
FILES = os.environ.get("DW1_FILES", os.path.join(HERE, "..", "..", "viewer", "data", "dw1", "files"))
sys.path.insert(0, os.environ.get("DW1_TOOLS", os.path.join(HERE, "..", "..", "viewer", "tools")))
sys.path.insert(0, HERE)
import dw1_models as m
import dw2_npc as npc

# DW2 folder: dict(src = (DW1 Digimon number, animation table index), fid, height, mp = {DW2 bone: DW1 node} (the bones that get aimed), keep = bones that follow
# the DW2 idle instead (wings; the loop is then the DW2 idle's length and the DW1 one is stretched over it), step = ticks between two poses,
# ref = (DW2 bone a, b, DW1 node a, b): their distance gives the scale between the two models, leaf = {DW2 bone with no child: (DW1 node from, to) or ("v", (x, y, z))}:
# the direction its mesh points in), delta = keep the model's own standing pose (dw2_npc.ARMS) and add only the change of the DW1 motion
MODELS = {
    "048_Leomon": dict(src=(48, 0), fid=8190, height=2100, mp={b: b + 2 for b in range(21)}, keep=(), step=4, ref=(0, 1, 2, 3), leaf={}),
    "187_Garudamon": dict(src=(48, 0), fid=8197, height=2400, keep=(1, 2, 12, 13), step=2, ref=(0, 3, 2, 3), leaf={},
                          mp={0: 2, 3: 3, 9: 8, 10: 9, 11: 10, 14: 5, 15: 6, 16: 7, 17: 11, 18: 15, 19: 16, 20: 17, 21: 18, 23: 19, 24: 20, 25: 21, 26: 22}),
    "146_Flamedramon": dict(src=(48, 0), fid=8199, height=1700, keep=(), step=4, ref=(12, 13, 2, 3), leaf={16: (6, 7), 18: (9, 10)}, delta=True,
                            mp={12: 2, 13: 3, 15: 5, 16: 6, 17: 8, 18: 9, 0: 11, 1: 19, 2: 20, 3: 21, 4: 22, 5: 15, 6: 16, 7: 17, 8: 18, 9: 12, 10: 13, 11: 14}),
}

def dw1_motion(i, k):
    """the DW1 motion as a model dict npc.idle_poses reads (no meshes): bones with parents, one animfile of one animation"""
    rd = lambda p: open(os.path.join(FILES, p), "rb").read()
    exe = rd("SLUS_010.32")
    code = exe[m.T_NAME + 8 * i:m.T_NAME + 8 * i + 8].split(b"\0")[0].decode()
    n = struct.unpack_from("<i", exe, m.T_PARA + 52 * i + 20)[0]
    at = struct.unpack_from("<I", exe, m.T_SKEL + 4 * i)[0] - m.RAM
    skel = [(exe[at + 2 * j], exe[at + 2 * j + 1]) for j in range(n)]
    mmd = rd("CHDAT/MMD%d/%s.MMD" % (i // 30, code.upper()))
    anims = m.u32(mmd, 4)
    off = struct.unpack_from("<%dI" % (m.u32(mmd, anims) // 4), mmd, anims)[k]
    frames, _ = m.Anim(mmd, anims + off, n).play()
    keys = []
    for j in range(n):
        ks = []
        for fr in frames:
            if j == 0: ks.append(([4096, 0, 0, 0, 4096, 0, 0, 0, 4096], [0, 0, 0])); continue
            v = fr[j]; sx, sy, sz = v[:3]
            ca, cb, cc = (np.cos(np.radians(a)) for a in v[3:6]); sa, sb, sc = (np.sin(np.radians(a)) for a in v[3:6])
            R = ((cb * cc, -cb * sc, sb), (ca * sc + sa * sb * cc, ca * cc - sa * sb * sc, -sa * cb), (sa * sc - ca * sb * cc, sa * cc + ca * sb * sc, ca * cb))
            ks.append(([int(round(R[r][c] * (sx, sy, sz)[c] * 4096)) for r in range(3) for c in range(3)], [int(round(x)) for x in v[6:9]]))
        keys.append(ks)
    bones = [dict(parent=p if p < n and p != j else -1, verts=[]) for j, (o, p) in enumerate(skel)]
    return dict(bones=bones, animfiles={"A.BIN": dict(keys=keys, group=0, anims=[dict(index=0, frames=[[f] * n for f in range(len(frames))], end="loop", loop=0)])})

def aim(d2, w):
    """the rotation taking the directions D2 (rows) to W (rows): one pair by the shortest turn, two by least squares (Kabsch)"""
    d2 = [v / np.linalg.norm(v) for v in d2]; w = [v / np.linalg.norm(v) for v in w]
    if len(d2) == 1: return npc.rot_between(d2[0], w[0])
    U, _, Vt = np.linalg.svd(sum(np.outer(w_, d_) for d_, w_ in zip(d2, w)).T.T)
    R = U @ Vt
    if np.linalg.det(R) < 0: U[:, -1] *= -1; R = U @ Vt
    return R

def turn(now, first, d):
    """the direction D turned as the DW1 direction FIRST turned into NOW (delta mode: only the motion's change is taken, the pose stays the model's)"""
    return npc.rot_between(first / np.linalg.norm(first), now / np.linalg.norm(now)) @ (d / np.linalg.norm(d))

def retarget(m2, src, cfg, base):
    """[frame][bone] = (position, rotation, scale) of the DW2 model m2 aimed as the DW1 motion SRC; BASE: DW2's own idle"""
    mp, keep, leaf, delta = cfg["mp"], set(cfg["keep"]), cfg["leaf"], cfg.get("delta")
    nb = len(m2["bones"]); P1 = npc.idle_poses(src, "A:0"); rest = base[0]
    W1 = [npc.fk(src, p)[1] for p in P1]
    far = lambda b, c: not delta or np.linalg.norm(W1[0][mp[c]] - W1[0][mp[b]]) > 1e-6       # delta mode turns a direction: a child at the parent's own point has none
    kids = {b: [c for c in range(nb) if m2["bones"][c]["parent"] == b and c in mp and far(b, c)][:2] for b in range(nb)}
    Wl2, Wt2 = npc.fk(m2, rest)
    a, b_, na, nb_ = cfg["ref"]; s = np.linalg.norm(Wt2[b_] - Wt2[a]) / np.linalg.norm(W1[0][nb_] - W1[0][na])
    cen = {b: (np.mean(m2["bones"][b]["verts"], axis=0) if len(m2["bones"][b]["verts"]) else None) for b in leaf}
    n = len(base) if keep else len(P1); out = []
    for t in range(n):
        u = t * len(P1) / n; f = int(u); w_ = u - f; Wt1 = [(1 - w_) * x + w_ * y for x, y in zip(W1[f % len(P1)], W1[(f + 1) % len(P1)])]
        Wl, Wt, row = [None] * nb, [None] * nb, [None] * nb
        for b in range(nb):
            p = m2["bones"][b]["parent"]; pos, rot, sc = base[t % len(base)][b] if b in keep else rest[b]
            if p < 0: pos = tuple(np.array(rest[b][0], float) + s * (Wt1[mp[b]] - W1[0][mp[b]]))
            M = npc.rotm(rot) * (np.array(sc) / 4096.0)[None, :]
            N = M if p < 0 else Wl[p] @ M
            Wt[b] = np.array(pos, float) if p < 0 else Wt[p] + Wl[p] @ np.array(pos, float)
            ks = [] if b in keep else kids[b]
            if ks:
                d2 = [N @ np.array(rest[c][0], float) for c in ks]; w = [Wt1[mp[c]] - Wt1[mp[b]] for c in ks]
                if delta: w = [turn(Wt1[mp[c]] - Wt1[mp[b]], W1[0][mp[c]] - W1[0][mp[b]], d) for c, d in zip(ks, d2)]
                N = aim(d2, w) @ N
            elif b in leaf and cen[b] is not None and (not delta or leaf[b][0] != "v"):
                spec = leaf[b]; w = np.array(spec[1], float) if spec[0] == "v" else Wt1[spec[1]] - Wt1[spec[0]]; d = N @ cen[b]
                if delta: w = turn(w, W1[0][spec[1]] - W1[0][spec[0]], d)
                N = aim([d], [w]) @ N
            Wl[b] = N
            if b in keep: row[b] = (tuple(pos), rot, sc)
            else:
                Mn = N if p < 0 else np.linalg.inv(Wl[p]) @ N
                r, s_ = npc.euler(np.round(Mn * 4096).astype(int)); row[b] = (tuple(pos), r, s_)
        out.append(row)
    return out

def build(name, cfg):
    m2 = json.load(open(os.path.join(npc.SRC, name, "model.json")))
    src = dw1_motion(*cfg["src"]); base = npc.idle_poses(m2, "A:0", npc.ARMS.get(name) if cfg.get("delta") else None)
    pr = retarget(m2, src, cfg, base)
    npc.STEP = cfg["step"]; real = npc.idle_poses
    npc.idle_poses = lambda *a, **kw: pr
    try: return npc.build(name, cfg["fid"], cfg["height"], arms=[])
    finally: npc.idle_poses = real

if __name__ == "__main__":
    want = sys.argv[1:]
    for name, cfg in MODELS.items():
        if want and not any(w.lower() in name.lower() for w in want): continue
        print(json.dumps(build(name, cfg), default=float))
