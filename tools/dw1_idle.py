"""A DW2 Digimon's field idle driven by a motion of Digimon World (USA): the pose of each bone is aimed the way the DW1 bone points, frame by frame.
  python tools/dw1_idle.py [name ...]        (no names = all of MODELS)
Both skeletons share the convention (y down, the front at -z), so the world direction from a bone to its children is the common language; the
bone's twist and every offset stay the DW2 model's own. Bones in KEEP follow the DW2 idle instead (wings). Output: data/custom/<fid>.bin through
dw2_npc.build; the data is the player's own and never shipped. Input: DW1_FILES / DW1_TOOLS (see dw1_npc.py) and DW2_EXPORT (see dw2_npc.py; its model.json needs the normals: re-export with dw2-extractor/dw2model.py).
Magnamon has no DW2 model: its file is the plain DCB conversion build/magnamon-dcb.bin. Leomon and Garudamon take the DW1 motion's directions as they are; the bodies unlike
Leomon's (Flamedramon, Magnamon) keep their own standing pose and take only the motion's change (delta)."""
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
# Magnamon's hand-made adjustments (made in the viewer on the generated model): per bone, the rotation matrix (rows), the scale and the shift of the piece
# about its centre, in the model's own units; applied to the vertices and the normals of the generated file, so no DCB data is kept here
MAGNAMON_ADJUST = {
    1: ([0.98966, -0.07095, -0.1247, 0.06034, 0.99439, -0.08686, 0.13016, 0.07844, 0.98839], 1.0, [15, 9, -14]),
    2: ([0.99086, -0.07365, -0.11298, 0.07311, 0.99728, -0.00896, 0.11333, 0.00062, 0.99356], 1.0, [28, 2, -26]),
    3: ([0.98164, 0.18144, 0.05881, -0.19073, 0.93358, 0.30339, 0.00015, -0.30903, 0.95105], 0.72, [-5, 67, -20]),
    4: ([0.57291, 0.00047, -0.81962, 0.00069, 1.0, 0.00105, 0.81962, -0.00116, 0.57291], 1.0, [1, 0, -2]),
    5: ([0.49953, 0.00016, -0.8663, -0.00025, 1.0, 4e-05, 0.8663, 0.0002, 0.49953], 1.0, [22, 0, 10]),
    6: ([0.97029, 0.00014, 0.24193, -0.00014, 1.0, -2e-05, -0.24193, -2e-05, 0.97029], 1.0, [-70, 0, 10]),
    8: ([0.94517, -0.00019, 0.32658, 3e-05, 1.0, 0.00047, -0.32658, -0.00044, 0.94517], 1.0, [0, 0, -1]),
    9: ([0.89305, -0.06097, 0.44581, 0.05455, 0.99814, 0.02724, -0.44664, 0.0, 0.89471], 1.0, [-21, -1, 2]),
    10: ([0.99356, -0.0001, -0.11327, 8e-05, 1.0, -0.00017, 0.11327, 0.00016, 0.99356], 1.0, [33, 0, 2]),
    12: ([0.98485, -0.16803, 0.04286, 0.17341, 0.95356, -0.24628, 0.00052, 0.24998, 0.96825], 1.0, [10, -5, -11]),
    13: ([1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0], 1.0, [-20, -7, -13]),
    14: ([0.60923, 0.793, -0.00028, -0.793, 0.60923, 0.0011, 0.00104, -0.00045, 1.0], 1.0, [51, -41, 0]),
    15: ([0.45086, 0.67155, -0.58799, -0.42112, 0.74086, 0.52324, 0.78701, 0.01171, 0.61683], 1.0, [82, -51, 45]),
    17: ([0.95384, 0.28571, -0.09254, -0.30032, 0.90712, -0.29486, -0.00029, 0.30904, 0.95105], 1.0, [15, 50, -5]),
    18: ([0.99627, -0.01505, 0.08502, 8e-05, 0.98484, 0.17347, -0.08634, -0.17281, 0.98116], 1.0, [47, -11, -6]),
    19: ([1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0], 1.0, [18, 12, -7]),
    20: ([1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0], 1.0, [13, 11, -5]),
    21: ([0.89033, 0.4455, 0.09409, -0.45321, 0.88695, 0.08902, -0.04379, -0.1219, 0.99158], 1.0, [28, -5, -28]),
}
MODELS = {
    "048_Leomon": dict(src=(48, 0), fid=8190, height=2100, mp={b: b + 2 for b in range(21)}, keep=(), step=4, ref=(0, 1, 2, 3), leaf={}),
    "187_Garudamon": dict(src=(48, 0), fid=8197, height=2400, keep=(1, 2, 12, 13), step=2, ref=(0, 3, 2, 3), leaf={},
                          mp={0: 2, 3: 3, 9: 8, 10: 9, 11: 10, 14: 5, 15: 6, 16: 7, 17: 11, 18: 15, 19: 16, 20: 17, 21: 18, 23: 19, 24: 20, 25: 21, 26: 22}),
    "146_Flamedramon": dict(src=(48, 0), fid=8199, height=1700, keep=(), step=4, ref=(12, 13, 2, 3), leaf={16: (6, 7), 18: (9, 10)}, delta=True,
                            mp={12: 2, 13: 3, 15: 5, 16: 6, 17: 8, 18: 9, 0: 11, 1: 19, 2: 20, 3: 21, 4: 22, 5: 15, 6: 16, 7: 17, 8: 18, 9: 12, 10: 13, 11: 14}),
    # Panjyamon is Leomon recoloured (same skeleton and meshes in DW2): Leomon's recipe with its own folder and texture
    "063_Panjyamon": dict(src=(48, 0), fid=8205, height=2100, mp={b: b + 2 for b in range(21)}, keep=(), step=4, ref=(0, 1, 2, 3), leaf={}),
    # Master Tyrannomon: the DW3 battle model (data/files/0768.bin; two roots: 0 = pelvis with tail and legs, 12 = chest with head and arms) keeps its own pose
    # and takes the change of the DW1 Master Tyrannomon's idle (delta); the fingers (18-20, 24-26) and the toes follow their hand and foot
    "Master Tyrannomon": dict(src=(124, 0), fid=8204, height=2500, step=4, file="data/files/0768.bin", arms=[], legs=[], keep=(), delta=True, ref=(4, 6, 21, 23), leaf={}, level=(6, 7, 10, 11), kids=3, ground=(4, 5, 6, 7, 8, 9, 10, 11),
                              mp={0: 17, 1: 18, 2: 19, 3: 20, 4: 21, 5: 22, 6: 23, 8: 24, 9: 25, 10: 26, 12: 2, 13: 3, 14: 4, 15: 5, 16: 6, 17: 7, 21: 11, 22: 12, 23: 13}),
    # Magnamon has no DW2 model: its file is the plain Cyber Sleuth conversion (dcb-extract/dcb2dw3.py on the unedited DCB model;
    # kept at build/magnamon-dcb.bin: the unedited DCB model (dw2003.txt alone, none of the combat mod's tuning, shape, pose or hand files; independent of 7110), bones 0-based;
    # aimed like Leomon's (no leaf aims: a DCB mesh's centre is no direction, the head and feet inherit their parent's turn)
    "Magnamon": dict(src=(48, 0), fid=8203, height=2000, keep=(), step=4, ref=(1, 2, 2, 3), file="build/magnamon-dcb.bin", arms=[], legs=[],
                     adjust=MAGNAMON_ADJUST, leaf={}, level=(3, 6, 10), handaim=(15, 20), unyaw=(3, 6, 10),
                     mp={0: 11, 1: 2, 2: 3, 12: 8, 13: 9, 14: 10, 17: 5, 18: 6, 19: 7, 4: 19, 5: 20, 6: 21, 8: 15, 9: 16, 10: 17, 22: 12, 23: 13}),
}

# DW3 battle models (data/files/<fid>.bin) as field NPCs: the model's own idle (motion 1) in all 64 slots; the scale (field units per model unit) is Master Tyrannomon's
OWN = {"Armormon": (8206, 1105), "Baronmon": (8207, 1822), "Divermon": (8208, 1798), "Guilmon": (8209, 356), "Knightmon": (8210, 1545), "Kumamon": (8212, 585),
       "Kyukimon": (8213, 1832), "Monmon": (8214, 581), "Paildramon": (8215, 601), "Pharaohmon": (8216, 1828), "Renamon": (8217, 511), "Shadramon": (8218, 1610),
       "Taomon": (8219, 1112), "Zanbamon": (8220, 1548), "WarGrowlmon": (8221, 1103), "GrapLeomon": (8222, 821), "HiAndromon": (8223, 1826), "KingEtemon": (8224, 1819)}
_RAW = {"Armormon": 3880, "Baronmon": 4329, "Guilmon": 1587, "Kumamon": 1287, "Kyukimon": 2379, "Monmon": 1326, "Paildramon": 3496, "Renamon": 1846, "Shadramon": 3890,
        "Taomon": 2779, "WarGrowlmon": 3987, "GrapLeomon": 2416, "HiAndromon": 5041, "KingEtemon": 3514, "Zanbamon": 9834}      # their idle's height in model units
for _n, (_fid, _src) in OWN.items():
    MODELS["DW3 " + _n] = dict(fid=_fid, file="data/files/%04d.bin" % _src, own=(1, 2), scale=0.384, step=2, arms=[], legs=[], keep=(), leaf={})
# Divermon: a little bigger; its eyes are two triangles on the very vertices of the head's surface (the same depth): their group goes last in the bone's list, so they win the tie
# sizes by what the player saw in the field (a rookie about an Agumon's 1205, a champion about an Etemon's 2000, a mega 2300 and up): scale = height / the model's own height
for _n, _h in {"Armormon": 2200, "Baronmon": 2000, "Guilmon": 1625, "Kumamon": 1500, "Kyukimon": 2090, "Monmon": 1600, "Paildramon": 2530, "Renamon": 1875, "Shadramon": 2000,
               "Taomon": 2200, "WarGrowlmon": 2530, "GrapLeomon": 2420, "HiAndromon": 2600, "KingEtemon": 2400, "Zanbamon": 3200}.items():
    MODELS["DW3 " + _n]["scale"] = round(_h / _RAW[_n], 3)
# Guilmon recoloured in the viewer (pages 0008_3e20 and 0008_3e21): both CLUTs lie in row 248 (x 0 and 16); index 0 is the transparent one
MODELS["DW3 Guilmon"]["pal"] = {248: [0x421, 0x848, 0xc4d, 0x1072, 0x1076, 0x1479, 0x20dc, 0x5253, 0x62f7, 0x737b, 0x7bfe, 0x314a, 0x41ce, 0x5f8, 0xedb, 0xf1d,      # CLUT 3e20 (body)
                                0x0, 0x848, 0xc4d, 0x1072, 0x1076, 0x1479, 0x20dc, 0x18c6, 0x294b, 0x3df0, 0x7bfe, 0x4630, 0x4e72, 0x5ad5, 0x6317, 0x6b5a]}      # CLUT 3e21 (ears), 16 words further
MODELS["DW3 Divermon"].update(scale=0.44, front=(7, (49, 61, 52), "last"))
# Kotemon: the DW3 model with the DW1 Penguinmon's idle (delta, as Master Tyrannomon); bone 15 is its shinai (bamboo sword), not drawn in the field

# Agumon, Veemon (DW2 models), Monmon, Renamon and Kumamon (DW3): they stand straight (stand: spine up, hips level, legs vertical with the feet flat, arms hung) and breathe
# as the DW1 Meramon's idle (motion 1) above the waist: the legs and the pelvis stay still, the feet on the floor. mp = the bone -> the Meramon node it follows
# (torso 2, neck 3, head 4; arms 6-8 and 10-12); height = the standing figure's (the sprites')
MERA = dict(src=(9, 1), step=4, keep=(), delta=True, kids=3, amp=0.35, bob=0.3)
MODELS["003_Agumon"] = dict(MERA, fid=8184, height=1205, ref=(9, 2, 1, 4), leaf={2: (3, 4)}, feet=(10, 11, 12, 13, 14, 15), mp={0: 2, 1: 3, 2: 4, 3: 6, 4: 7, 5: 8, 6: 10, 7: 11, 8: 12},
                            stand=dict(up=[[0, 1]], hips=[(9, (10, 13))], arms=[[3, 4, 5], [6, 7, 8]], legs=[[10, 11, 12], [13, 14, 15]], fore=2.0))
MODELS["145_Veemon"] = dict(MERA, fid=8185, height=1600, ref=(10, 11, 2, 4), leaf={11: (3, 4)}, feet=(1, 2, 3, 4, 5, 6), mp={10: 2, 11: 4, 13: 6, 14: 7, 15: 8, 16: 10, 17: 11, 18: 12},
                            stand=dict(up=[[10, 11]], arms=[[13, 14, 15], [16, 17, 18]], legs=[[1, 2, 3], [4, 5, 6]]))
for _n, _h, _c in (("Monmon", 1600, dict(scale=1.06, src=(94, 1), ref=(10, 15, 2, 4), leaf={15: (3, 4)}, feet=(1, 2, 3, 7, 8, 9), mp={10: 2, 14: 3, 15: 4, 11: 6, 12: 7, 13: 8, 16: 10, 17: 11, 18: 12, 1: 15, 2: 16, 7: 19, 8: 20}, level=(2, 3, 8, 9), tailown=("data/files/0581.bin", 1, (4, 5, 6)),
                                           stand=dict(up=[[10, 14]], hips=[(0, (1, 7))], arms=[[11, 12, 13], [16, 17, 18]], legs=[[1, 2, 3], [7, 8, 9]], level=(2, 3, 8, 9), fore=1.3, abduct=((11, 25), (16, 25)), handaim=(13, 18)))),
                   ("Renamon", 1875, dict(scale=0.99, level=(3, 4, 7, 8), tailown=("data/files/0511.bin", 1, (9, 10, 11, 12)), ref=(13, 14, 2, 4), leaf={14: (3, 4)}, feet=(1, 2, 3, 4, 5, 6, 7, 8), mp={13: 2, 14: 4, 15: 10, 16: 11, 17: 12, 18: 6, 19: 7, 20: 8},
                                          stand=dict(up=[[13, 14]], hips=[(0, (1, 5))], arms=[[15, 16, 17], [18, 19, 20]], legs=[[1, 2, 3], [5, 6, 7]], level=(3, 4, 7, 8)))),
                   ("Kumamon", 1500, dict(ref=(0, 8, 2, 4), leaf={8: (3, 4)}, feet=(10, 11, 12, 13, 14, 15), mp={0: 2, 1: 6, 2: 7, 3: 8, 4: 10, 5: 11, 6: 12, 7: 3, 8: 4},
                                          stand=dict(up=[[0, 7]], hips=[(9, (10, 13))], arms=[[1, 2, 3], [4, 5, 6]], legs=[[10, 11, 12], [13, 14, 15]], level=(12, 15))))):
    MODELS["DW3 " + _n].pop("own"); MODELS["DW3 " + _n].pop("scale"); MODELS["DW3 " + _n].update(MERA, height=_h, **_c)

# Kotemon: the same, with its shinai (bone 15) hidden
MODELS["DW3 Kotemon"] = dict(MERA, fid=8211, file="data/files/1056.bin", scale=1.044, adjust={12: ([0.98159, 0.19099, 0.00021, -0.19099, 0.98159, 0.00013, -0.00018, -0.00017, 1.0], 1.0, [24.1, -19.3, 0.0]), 13: ([0.78807, 0.61558, -0.00057, -0.00064, -0.0001, -1.0, -0.61558, 0.78807, 0.00031], 1.0, [152.3, -162.1, 102.2]), 14: ([0.04319, 0.71931, 0.69334, -0.98663, 0.13989, -0.08367, -0.15717, -0.68046, 0.71574], 1.0, [461.0, 2.7, -49.1]),
                                            17: ([0.98159, -0.19099, -0.00021, 0.19099, 0.98159, 0.00013, 0.00018, -0.00017, 1.0], 1.0, [-24.1, -19.3, 0.0]), 18: ([0.78807, -0.61558, 0.00057, 0.00064, -0.0001, -1.0, 0.61558, 0.78807, 0.00031], 1.0, [-152.3, -162.1, 102.2]), 19: ([0.04319, -0.71931, -0.69334, 0.98663, 0.13989, -0.08367, 0.15717, -0.68046, 0.71574], 1.0, [-461.0, 2.7, -49.1])},      # the arms' sleeves and fists turned in the viewer (right arm), the left mirrored
                                             ref=(4, 16, 1, 4), leaf={16: (3, 4)}, hide=(15,), feet=(4, 5, 6, 7, 8, 9),      # bone 15 is its shinai (bamboo sword), not drawn in the field
                             mp={10: 2, 16: 3, 12: 6, 13: 7, 14: 8, 17: 10, 18: 11, 19: 12},
                             stand=dict(up=[[10, 16]], hips=[(0, (4, 7))], arms=[[12, 13, 14], [17, 18, 19]], legs=[[4, 5, 6], [7, 8, 9]], fore=12.0, level=(5, 6, 8, 9)))

# Shakkoumon (Digital Card Battle only): the plain DCB conversions build/<name>-dcb.bin (a local, patched dcb2dw3.py: DIR data/files/0575.bin OUT, DIR/dw2003.txt with
# template 0575.bin, pak dcb-extract/drv/F/169 or 192, height 1.12 and no tuning/shape/pose/weld files), their DCB idle (the converted motion 1) in all 64 slots
# (Shurimon's skeleton lists a child before its parent: that local converter reorders the bones parent-first)
for _n, _fid, _k in (("Shakkoumon", 8225, 0.73), ("Shurimon", 8226, 0.57)):      # 2300 and 1800 tall (3151 and 3159 of their own)
    MODELS["DCB " + _n] = dict(fid=_fid, file="build/%s-dcb.bin" % _n.lower(), own=(1, 2), scale=_k, step=2, arms=[], legs=[], keep=(), leaf={})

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

def soft(d, w, amp):
    """the unit direction of D moved AMP of the way to W"""
    d = d / np.linalg.norm(d); return d + amp * (w / np.linalg.norm(w) - d)

def turn(now, first, d):
    """the direction D turned as the DW1 direction FIRST turned into NOW (delta mode: only the motion's change is taken, the pose stays the model's)"""
    return npc.rot_between(first / np.linalg.norm(first), now / np.linalg.norm(now)) @ (d / np.linalg.norm(d))

def stand(m2, row, spec):
    """the pose ROW as a person standing straight: the chains in spec["up"] (spine, neck) aimed straight up, each pelvis root in spec["hips"] = (root, (hip a, hip b)) turned so
    its two hips are level and nothing leans, then the arms and legs hung (npc.hang: legs vertical, feet flat); every other bone keeps its own world orientation"""
    nb = len(m2["bones"]); par = [b["parent"] for b in m2["bones"]]; Wl0, _ = npc.fk(m2, row); N = list(Wl0); nxt = {}
    for ch in spec.get("up", ()):
        for a, b in zip(ch, ch[1:]): nxt[a] = b
    hips = dict(spec.get("hips", ()))
    for b in range(nb):
        if b in nxt:
            d = Wl0[b] @ np.array(row[nxt[b]][0], float); N[b] = npc.rot_between(d / np.linalg.norm(d), np.array([0.0, -1.0, 0.0])) @ Wl0[b]
        elif b in hips:
            da, db = (Wl0[b] @ np.array(row[k][0], float) for k in hips[b]); s = 1.0 if da[0] > db[0] else -1.0
            w, drop = np.linalg.norm(da - db) / 2, np.linalg.norm((da + db) / 2)
            N[b] = aim([da, db], [np.array([s * w, drop, 0.0]), np.array([-s * w, drop, 0.0])]) @ Wl0[b]
    out = list(row)
    for b in range(nb):
        rot, sc = npc.euler(np.round((N[b] if par[b] < 0 else np.linalg.inv(N[par[b]]) @ N[b]) * 4096).astype(int)); out[b] = (out[b][0], rot, sc)
    if spec.get("arms") or spec.get("legs"): out = npc.hang(m2, out, spec.get("arms", []), False, None, spec.get("legs", []), spec.get("fore", 0.0))[0]
    if spec.get("level"):      # bones kept in the orientation their mesh is modelled in (a foot whose shape gives no axis to lay flat, Monmon's): the world's own
        for b in spec["level"]:
            Wl, Wt = npc.fk(m2, out)
            rot, sc = npc.euler(np.round((np.eye(3) if par[b] < 0 else np.linalg.inv(Wl[par[b]])) * 4096).astype(int)); out[b] = (out[b][0], rot, sc)
            Wn, _ = npc.fk(m2, out)
            for c in range(nb):      # with spec["keep_kids"] what hangs from it (a toe from a heel) stays where it was: only this bone turns
                if par[c] == b and spec.get("keep_kids"): out[c] = (tuple(int(round(v)) for v in np.linalg.inv(Wn[b]) @ (Wt[c] - Wt[b])), out[c][1], out[c][2])
    for b, deg in spec.get("abduct", ()):      # an arm swung out sideways from the shoulder (about the front-back axis; positive = away from the body): its forearm and fist go with it, clear of the torso
        Wl, _ = npc.fk(m2, out); Wp = np.eye(3) if par[b] < 0 else Wl[par[b]]; s_ = 1.0 if np.mean(np.array(m2["bones"][b]["verts"], float)[:, 0]) > 0 else -1.0
        a_ = np.radians(-s_ * deg); Rz = np.array([[np.cos(a_), -np.sin(a_), 0], [np.sin(a_), np.cos(a_), 0], [0, 0, 1]])
        rot, sc = npc.euler(np.round((np.linalg.inv(Wp) @ Rz @ Wl[b]) * 4096).astype(int)); out[b] = (out[b][0], rot, sc)
    for b in spec.get("handaim", ()):      # a fist follows its forearm: turned the least that puts it along the forearm (elbow to fist)
        Wl, Wt = npc.fk(m2, out); d = Wl[b] @ np.mean(m2["bones"][b]["verts"], axis=0); Wp = np.eye(3) if par[b] < 0 else Wl[par[b]]
        rot, sc = npc.euler(np.round((np.linalg.inv(Wp) @ aim([d], [Wt[b] - Wt[par[b]]]) @ Wl[b]) * 4096).astype(int)); out[b] = (out[b][0], rot, sc)
    for h in spec.get("heel", ()):      # a heel piece whose underside is tilted (Monmon's shin block): turned about its joint until most of its lowest vertices lie on one plane, then lowered to its toe's floor; the toe stays where it was
        Wl, Wt = npc.fk(m2, out); V = np.array(m2["bones"][h]["verts"], float) @ Wl[h].T; kids = [c for c in range(nb) if par[c] == h]
        best = None
        for ph in np.arange(-30, 30.01, 0.5):
            cx, sx = np.cos(np.radians(ph)), np.sin(np.radians(ph)); Rx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
            for ps in np.arange(-30, 30.01, 0.5):
                cz, sz = np.cos(np.radians(ps)), np.sin(np.radians(ps)); R = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]) @ Rx
                y = (V @ R.T)[:, 1]; key = (int((y > y.max() - 2).sum()), -abs(ph) - abs(ps))
                if best is None or key > best[0]: best = (key, R)
        Wp = np.eye(3) if par[h] < 0 else Wl[par[h]]
        rot, sc = npc.euler(np.round((np.linalg.inv(Wp) @ best[1] @ Wl[h]) * 4096).astype(int)); out[h] = (out[h][0], rot, sc)
        Wn, Wtn = npc.fk(m2, out); lowh = (np.array(m2["bones"][h]["verts"], float) @ Wn[h].T + Wtn[h])[:, 1].max()
        lowt = max((np.array(m2["bones"][c]["verts"], float) @ Wl[c].T + Wt[c])[:, 1].max() for c in kids)
        out[h] = (tuple(int(round(v)) for v in np.array(out[h][0], float) + np.linalg.inv(Wp) @ np.array([0.0, lowt - lowh, 0.0])), rot, sc)
        Wn, Wtn = npc.fk(m2, out)
        for c in kids:
            r_, s_ = npc.euler(np.round((np.linalg.inv(Wn[h]) @ Wl[c]) * 4096).astype(int)); out[c] = (tuple(int(round(v)) for v in np.linalg.inv(Wn[h]) @ (Wt[c] - Wtn[h])), r_, s_)
    for h, t in spec.get("foot", ()):      # a foot of two pieces (heel and toe) laid on the floor as one: the rotation (tilt, roll) with the most vertices on the lowest plane
        Wl, _ = npc.fk(m2, out); Wc = Wl[h]; M = npc.rotm(row[t][1]) * (np.array(row[t][2]) / 4096.0)[None, :]
        U = np.vstack([np.array(m2["bones"][h]["verts"], float), np.array(m2["bones"][t]["verts"], float) @ M.T + np.array(row[t][0], float)]) @ Wc.T
        best = None
        for ph in np.arange(-30, 30.01, 0.5):
            cx, sx = np.cos(np.radians(ph)), np.sin(np.radians(ph)); Rx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
            for ps in np.arange(-30, 30.01, 0.5):
                cz, sz = np.cos(np.radians(ps)), np.sin(np.radians(ps)); R = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]) @ Rx
                y = (U @ R.T)[:, 1]; key = (int((y > y.max() - 2).sum()), -abs(ph) - abs(ps))
                if best is None or key > best[0]: best = (key, R)
        N = best[1] @ Wc; rot, sc = npc.euler(np.round((np.linalg.inv(Wl[par[h]]) @ N) * 4096).astype(int)); out[h] = (out[h][0], rot, sc); out[t] = row[t]
    return out

def own_rows(path, mo):
    """the model's own motion MO (its battle idle, say): one pose per tick over the motion's length"""
    sys.path.insert(0, os.path.join(HERE, "..", "..", "viewer", "tools", "euler"))
    from e41_writer import player_poses
    import survey_keys as sk
    e0 = sk.Arc(open(path, "rb").read()).sub(0).b; o = struct.unpack_from("<I", e0, 4 * (mo - 1))[0]; dur = 0
    while o + 8 <= len(e0):
        s = struct.unpack_from("<4h", e0, o); o += 8
        if s[0] == 0x7FFF or s[2] == -32768: break
        dur += max(s[1], 0)
    return [[(tuple(p[0]), tuple(p[1]), tuple(p[2])) for p in sn] for sn in player_poses(path, mo, dur + 1)[0][:dur]]

def retarget(m2, src, cfg, base):
    """[frame][bone] = (position, rotation, scale) of the DW2 model m2 aimed as the DW1 motion SRC; BASE: DW2's own idle"""
    mp, keep, leaf, delta = cfg["mp"], set(cfg["keep"]), cfg["leaf"], cfg.get("delta")
    nb = len(m2["bones"]); P1 = npc.idle_poses(src, "A:0"); rest = base[0]
    W1 = [npc.fk(src, p)[1] for p in P1]
    far = lambda b, c: b in mp and np.linalg.norm(W1[0][mp[c]] - W1[0][mp[b]]) > 1e-6       # a child at the parent's own point has no direction to aim at
    kids = {b: [c for c in range(nb) if m2["bones"][c]["parent"] == b and c in mp and far(b, c)][:cfg.get("kids", 2)] for b in range(nb)}
    Wl2, Wt2 = npc.fk(m2, rest)
    a, b_, na, nb_ = cfg["ref"]; s = np.linalg.norm(Wt2[b_] - Wt2[a]) / np.linalg.norm(W1[0][nb_] - W1[0][na])
    cen = {b: (np.mean(m2["bones"][b]["verts"], axis=0) if len(m2["bones"][b]["verts"]) else None) for b in leaf}
    n = len(base) if keep else len(P1); out = []
    tf, tmo, tb = cfg.get("tailown", (None, 0, ())); tail = own_rows(os.path.join(HERE, "..", tf), tmo) if tf else None      # tail bones: the model's own battle motion, resampled to this loop
    for t in range(n):
        u = t * len(P1) / n; f = int(u); w_ = u - f; Wt1 = [(1 - w_) * x + w_ * y for x, y in zip(W1[f % len(P1)], W1[(f + 1) % len(P1)])]
        Wl, Wt, row = [None] * nb, [None] * nb, [None] * nb
        for b in range(nb):
            p = m2["bones"][b]["parent"]; pos, rot, sc = base[t % len(base)][b] if b in keep else rest[b]
            if tail and b in tb: rot, sc = tail[t * len(tail) // n][b][1:]
            if p < 0 and b in mp: pos = tuple(np.array(rest[b][0], float) + s * cfg.get("bob", 1.0) * (Wt1[mp[b]] - W1[0][mp[b]]))
            M = npc.rotm(rot) * (np.array(sc) / 4096.0)[None, :]
            N = M if p < 0 else Wl[p] @ M
            Wt[b] = np.array(pos, float) if p < 0 else Wt[p] + Wl[p] @ np.array(pos, float)
            ks = [] if b in keep else kids[b]
            if ks:
                d2 = [N @ np.array(rest[c][0], float) for c in ks]; w = [Wt1[mp[c]] - Wt1[mp[b]] for c in ks]
                if delta: w = [soft(d, turn(Wt1[mp[c]] - Wt1[mp[b]], W1[0][mp[c]] - W1[0][mp[b]], d), cfg.get("amp", 1.0)) for c, d in zip(ks, d2)]
                N = aim(d2, w) @ N
            elif b in leaf and cen[b] is not None and (not delta or leaf[b][0] != "v"):
                spec = leaf[b]; w = np.array(spec[1], float) if spec[0] == "v" else Wt1[spec[1]] - Wt1[spec[0]]; d = N @ cen[b]
                if delta: w = soft(d, turn(w, W1[0][spec[1]] - W1[0][spec[0]], d), cfg.get("amp", 1.0))
                N = aim([d], [w]) @ N
            if b in cfg.get("level", ()):
                N = Wl2[b]
                if b in cfg.get("unyaw", ()): f = N @ np.array([0, 0, -1.0]); a_ = np.arctan2(f[0], -f[2]); N = np.array([[np.cos(a_), 0, np.sin(a_)], [0, 1, 0], [-np.sin(a_), 0, np.cos(a_)]]) @ N      # head and feet keep their own standing orientation: a part's turn from its parent's aim tilts them
            if b in cfg.get("handaim", ()) and len(m2["bones"][b]["verts"]):      # a hand follows its forearm: the rest orientation turned the least that puts it along the forearm
                N = aim([Wl2[b] @ np.mean(m2["bones"][b]["verts"], axis=0)], [Wt[b] - Wt[p]]) @ Wl2[b]
            Wl[b] = N
            if b in keep: row[b] = (tuple(pos), rot, sc)
            else:
                Mn = N if p < 0 else np.linalg.inv(Wl[p]) @ N
                r, s_ = npc.euler(np.round(Mn * 4096).astype(int)); row[b] = (tuple(pos), r, s_)
        out.append(row)
    if cfg.get("ground"):      # the feet keep the floor the rest pose stands on: the roots are lifted by how far the lowest foot vertex sank
        low = lambda r: max(float((np.array(m2["bones"][b]["verts"], float) @ w.T + t)[:, 1].max()) for b in cfg["ground"] for w, t in [(npc.fk(m2, r)[0][b], npc.fk(m2, r)[1][b])])
        l0 = low(rest)
        for row in out:
            d = low(row) - l0
            for b in range(nb):
                if m2["bones"][b]["parent"] < 0: p, r, s_ = row[b]; row[b] = ((p[0], p[1] - d, p[2]), r, s_)
    return out

def build(name, cfg):
    m2 = json.load(open(os.path.join(npc.SRC, name, "model.json")))
    src = dw1_motion(*cfg["src"]); base = [stand(m2, npc.idle_poses(m2, "A:0")[0], cfg["stand"])] if "stand" in cfg else npc.idle_poses(m2, "A:0", npc.ARMS.get(name) if cfg.get("delta") else None)
    pr = retarget(m2, src, cfg, base)
    npc.STEP = cfg["step"]; real = npc.idle_poses
    npc.idle_poses = lambda *a, **kw: pr
    try: return npc.build(name, cfg["fid"], cfg["height"], arms=[], feet=cfg.get("feet"))
    finally: npc.idle_poses = real

def read_fighter(path):
    """a fighter-format model file (DW3, Cyber Sleuth conversions) as the model dict the rest of the tool reads, with its archive pieces"""
    sys.path.insert(0, os.path.join(HERE, "..", "..", "viewer", "tools", "euler")); sys.path.insert(0, os.path.join(HERE, "..", "..", "viewer", "tools"))
    import survey_keys as sk
    from e41_writer import player_poses
    raw = open(path, "rb").read(); a = sk.Arc(raw); e = a.off(sk.find_bone(a)); nb = sk.u32(raw, e + 4)
    par = [sk.u32(raw, e + 8 + 12 * k) - 1 for k in range(nb)]; mesh = [a.sub(sk.u32(raw, e + 12 + 12 * k)) for k in range(nb)]
    verts = []
    for ma in mesh:
        v = ma.sub(0).b; verts.append([list(struct.unpack_from("<3h", v, 6 + 6 * i)) for i in range(struct.unpack_from("<h", v, 0)[0])])
    rows = [(tuple(p[0]), tuple(p[1]), tuple(p[2])) for p in player_poses(path, 1, 1)[0][0]]      # the first tick of its motion 1
    return dict(bones=[dict(parent=par[k], verts=verts[k]) for k in range(nb)]), rows, mesh, a.sub(sk.u32(raw, e)).b

def regroup(c, pat, where):
    """a mesh's command list (7 bytes of start, then groups: 7 bytes of header and 13 or 17 bytes a face, a 0x80/0x81 byte (tri/quad) where the kind changes, 0xFF at the end)
    with the group that holds the face of vertices PAT moved first or last"""
    quad = c[1] == 0x81; pos = 7; segs = []
    while True:
        assert c[pos] == 1 and c[pos + 5] == 0xF8, pos
        s0 = pos; pos += 7; n = 4 if quad else 3
        while c[pos] == 0: pos += 1 + 4 * n
        segs.append((c[s0:pos], quad))
        if c[pos] == 0xFF: break
        if c[pos] in (0x80, 0x81): quad = c[pos] == 0x81; pos += 1
    k = next(i for i, (g, q) in enumerate(segs) if bytes([0]) + pat in g)
    order = [segs[k]] + segs[:k] + segs[k + 1:] if where == "first" else segs[:k] + segs[k + 1:] + [segs[k]]
    out = bytearray(c[:7]); out[1] = 0x81 if order[0][1] else 0x80; kind = order[0][1]
    for g, q in order:
        if q != kind: out.append(0x81 if q else 0x80); kind = q
        out += g
    return bytes(out) + b"\xff"

def repal(tex, pal):
    """the texture archive TEX with CLUT rows replaced (PAL = {row: 16 words}; the CLUTs sit in the last rows of the 64x256 image): the 32 bytes of a row are literals of the RLEN stream, so the size is the same"""
    o = struct.unpack_from("<I", tex, 0)[0]; p = o + 8; dec = 0; at = {}; was = {}; t = bytearray(tex)
    while tex[p]:
        c = tex[p]
        if c & 0x80:
            for k in range(c & 0x7F): was[dec + k] = tex[p + 1]
            dec += c & 0x7F; p += 2
        else:
            for k in range(c): at[dec + k] = p + 1 + k; was[dec + k] = tex[p + 1 + k]
            dec += c; p += 1 + c
    for row, words in pal.items():
        for i, w in enumerate(words):
            for j, v in enumerate(struct.pack("<H", w)):
                d = 8 + 12 + row * 128 + 2 * i + j
                if was[d] != v: t[at[d]] = v      # a byte inside a run can't change without a new size: KeyError
    return bytes(t)

def build_fighter(name, cfg, root):
    """a field NPC file from a fighter-format model: the model's meshes and texture, new keys (the DW1 motion's change on its hung pose) and one motion for all 64 slots"""
    m2, rows, mesh, tex = read_fighter(os.path.join(root, cfg["file"])); nb = len(m2["bones"])
    if cfg.get("pal"):      # a recoloured texture: the field file takes it, and the battle model gets the same through a mod (data/mods/<file>.bin)
        raw = open(os.path.join(root, cfg["file"]), "rb").read(); b0 = raw.find(tex[:64]); new = repal(tex, cfg["pal"])
        mod = os.path.join(root, "data", "mods", os.path.basename(cfg["file"])); os.makedirs(os.path.dirname(mod), exist_ok=True)
        open(mod + ".tmp", "wb").write(raw[:b0] + new + raw[b0 + len(tex):]); os.replace(mod + ".tmp", mod); tex = new
    if "own" in cfg:       # the model's own motion (its idle): one pose every SAMPLE ticks over the motion's length
        mo, sample = cfg["own"]; path = os.path.join(root, cfg["file"]); sys.path.insert(0, os.path.join(HERE, "..", "..", "viewer", "tools", "euler"))
        from e41_writer import player_poses
        import survey_keys as sk
        e0 = sk.Arc(open(path, "rb").read()).sub(0).b; o = struct.unpack_from("<I", e0, 4 * (mo - 1))[0]; dur = 0
        while o + 8 <= len(e0):
            s = struct.unpack_from("<4h", e0, o); o += 8
            if s[0] == 0x7FFF or s[2] == -32768: break
            dur += max(s[1], 0)
        P = [[(tuple(p[0]), tuple(p[1]), tuple(p[2])) for p in sn] for sn in player_poses(path, mo, dur + 1)[0][:dur:sample]]
    else:
        row = stand(m2, rows, cfg["stand"]) if "stand" in cfg else npc.hang(m2, rows, cfg["arms"], False, None, cfg["legs"], cfg.get("fore", 0.0))[0] if cfg["arms"] or cfg["legs"] else rows
        P = retarget(m2, dw1_motion(*cfg["src"]), cfg, [row])
    cmds = {}
    if "front" in cfg:      # faces drawn on the surface of another's (Divermon's eyes): the field draws a model's polygons in the file's order, so their whole group goes first (or last) in the bone's list
        fb, pat, where = cfg["front"]; cmds[fb] = regroup(bytes(mesh[fb].sub(2).b), bytes(pat), where)
    P = [[(p, r, (1, 1, 1)) if b in cfg.get("hide", ()) else (p, r, s) for b, (p, r, s) in enumerate(rw)] for rw in P]      # a hidden bone (Kotemon's shinai) shrinks to a point
    n = len(P)
    if cfg.get("scale"): k = cfg["scale"]
    else: lo, hi = npc.extent(m2, P[0]); k = cfg["height"] / (hi - lo)
    bones = [dict(verts=[[npc.r16(c * k) for c in v] for v in bo["verts"]]) for bo in m2["bones"]]
    norms = {}      # a bone's normals, turned with its adjusted piece
    for b, (R, sc, d) in cfg.get("adjust", {}).items():
        R, v = np.array(R).reshape(3, 3), np.array(bones[b]["verts"], float); c = v.mean(0)
        bones[b]["verts"] = [[npc.r16(x) for x in p] for p in (v - c) @ R.T * sc + c + d]
        nb_, raw = struct.unpack_from("<h", mesh[b].sub(1).b, 0)[0], bytearray(mesh[b].sub(1).b)
        if not np.allclose(R, np.eye(3), atol=1e-3):
            nn = np.frombuffer(bytes(raw[6:6 + 6 * nb_]), "<i2").reshape(-1, 3).astype(float) @ R.T
            raw[6:6 + 6 * nb_] = np.round(nn).astype("<i2").tobytes()
        norms[b] = bytes(raw)
    P = [[(tuple(c * k for c in p), r, s) for p, r, s in rw] for rw in P]
    gb = cfg.get("feet")      # the floor is the feet's (hanging hands may dip below it), not the lowest point of the body
    lo, hi = npc.extent(dict(bones=[dict(parent=bo["parent"], verts=bones[i]["verts"] if not gb or i in gb else []) for i, bo in enumerate(m2["bones"])]), P[0]); lift = npc.FEET - hi
    P = [[((p[0], p[1] + lift, p[2]) if m2["bones"][b]["parent"] < 0 else p, r, s) for b, (p, r, s) in enumerate(rw)] for rw in P]
    ticks = cfg["step"] * n; entries = [None, None, tex]; key_ix, mesh_ix = {}, {}
    for b in range(nb):
        seq = [(cfg["step"] * i, P[i][b]) for i in range(n)] + [(ticks, P[0][b])]
        rots = list(zip(*[npc.unwrap([s[1][1][ax] for s in seq]) for ax in range(3)]))
        key_ix[b] = len(entries)
        entries.append(npc.archive([npc.track([(f, tuple(p[0])) for f, p in seq], npc.TOL_POS), npc.track([(f, tuple(r)) for (f, p), r in zip(seq, rots)], npc.TOL_ROT),
                                    npc.track([(f, tuple(p[2])) for f, p in seq], npc.TOL_SCALE), struct.pack("<4h", 0, 0, npc.END, 0)]))
    for b in range(nb):
        mesh_ix[b] = len(entries); ma = mesh[b]; v = bones[b]["verts"]
        entries.append(npc.archive([struct.pack("<h4x", len(v)) + b"".join(struct.pack("<3h", *p) for p in v), norms.get(b, ma.sub(1).b), cmds.get(b, ma.sub(2).b)], 6))      # no bounds: the port's own files have none either
    entries[0] = npc.motions(ticks)
    entries[1] = struct.pack("<II", 2, nb) + b"".join(struct.pack("<III", m2["bones"][b]["parent"] + 1, mesh_ix[b], key_ix[b]) for b in range(nb))
    data = npc.archive(entries); os.makedirs(npc.OUT, exist_ok=True); path = os.path.join(npc.OUT, "%04d.bin" % cfg["fid"])
    open(path + ".tmp", "wb").write(data); os.replace(path + ".tmp", path)
    return dict(name=name, fid=cfg["fid"], bones=nb, frames=n, ticks=ticks, scale=round(k, 3), size=len(data))

if __name__ == "__main__":
    want = sys.argv[1:]
    for name, cfg in MODELS.items():
        if want and not any(w.lower() in name.lower() for w in want): continue
        print(json.dumps((build_fighter(name, cfg, os.path.join(HERE, "..")) if "file" in cfg else build(name, cfg)), default=float))
