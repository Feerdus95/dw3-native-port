"""A field NPC from a Digimon World (USA) model and motion: the same fighter-format file as dw2_npc.py makes from DW2 models.
  python tools/dw1_npc.py [name ...]        (no names = all of NPCS)
Input: DW1_FILES, the disc's files as the viewer's tools/extract_dw1.py dumps them (default ../../viewer/data/dw1/files), and the viewer's
tools/dw1_models.py (DW1_TOOLS, default ../../viewer/tools), which knows the MMD, TMD, TIM and motion formats. The data is the player's own:
the output (data/custom/<fid>.bin) is local and never shipped.
The motion's texture changes (opcode 3: a rectangle of the texture copied over another, the eyes) cannot run in the port's model files, so the
one named by BAKE is applied to the texture once: a sleeper's eyes shut. DW1's texture is 256 x 128; the file's is 128 x 256 (the columns
from 120 go under the first 128 and the palettes take the last rows; a face that reads neither (a few texels at the far right) gets its
texels copied to a free place."""
import json, math, os, struct, sys
import numpy as np
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
FILES = os.environ.get("DW1_FILES", os.path.join(HERE, "..", "..", "viewer", "data", "dw1", "files"))
sys.path.insert(0, os.environ.get("DW1_TOOLS", os.path.join(HERE, "..", "..", "viewer", "tools")))
sys.path.insert(0, HERE)
import dw1_models as m
import dw2_npc as npc

# (Digimon number, motion = the animation table's index, file id, height in model units, which texture change to keep: 1 = the second one the motion sets,
#  how far below the floor its lowest point sits: it moves down the screen, the sprite sits lower than the model's centre)
NPCS = [(131, 30, 8202, 2750, 1, 650, None),
        (17, 9, 8186, 1700, 1, 250, (22, 24)),      # Gabumon (Asuka inn): the last frames of the lying down, in a loop; the height is the one standing
        (45, 9, 8187, 1500, 2, 250, (45, 49))]      # Biyomon
SPLIT = 120          # the right part of the texture starts here: it holds the columns SPLIT to SPLIT + 127, a face reading both sides of 128 goes to it
PAL_ROW = 248        # the palettes sit from this row of the 128 x 256 image, two a row

def rd(path): return open(os.path.join(FILES, path), "rb").read()

def load(i, k, bake, keys=None):
    exe = rd("SLUS_010.32")
    code = exe[m.T_NAME + 8 * i:m.T_NAME + 8 * i + 8].split(b"\0")[0].decode()
    name = exe[m.T_PARA + 52 * i:m.T_PARA + 52 * i + 20].split(b"\0")[0].decode() or code
    n = struct.unpack_from("<i", exe, m.T_PARA + 52 * i + 20)[0]
    at = struct.unpack_from("<I", exe, m.T_SKEL + 4 * i)[0] - m.RAM
    skel = [(exe[at + 2 * j], exe[at + 2 * j + 1]) for j in range(n)]
    mmd = rd("CHDAT/MMD%d/%s.MMD" % (i // 30, code.upper()))
    tmd, anims = m.u32(mmd, 0), m.u32(mmd, 4)
    off = struct.unpack_from("<%dI" % (m.u32(mmd, anims) // 4), mmd, anims)[k]
    an = m.Anim(mmd, anims + off, n)
    frames, _ = an.play()
    if keys: frames = frames[keys[0]:keys[1] + 1]      # a stretch of the motion, played as a loop
    cx, cy, pals, w, h, pix = m.read_tim(rd("CHDAT/ALLTIM.TIM")[m.TIM_STRIDE * i:m.TIM_STRIDE * (i + 1)])
    assert (w, h) == (256, 128) and len(pals) <= 16
    px = np.zeros((128, 256), np.uint8)       # the 4 bit pixels unpacked, low nibble first
    px[:, 0::2], px[:, 1::2] = np.frombuffer(pix, np.uint8).reshape(128, 128) & 15, np.frombuffer(pix, np.uint8).reshape(128, 128) >> 4
    seen = []    # texture changes: (srcY, srcX, h, w, destY, destX), x in words of 4 pixels
    q = anims + off + 2 + (n - 1) * (18 if an.count & 0x8000 else 12)
    while True:                        # the ops were parsed by Anim, the texture ones are read again here
        wd = m.u16(mmd, q); q += 2
        if wd == 0: break
        kind = wd >> 12
        if kind == 0:
            while m.u16(mmd, q) & 0x8000: q += 4 + 2 * bin(m.u16(mmd, q) >> 6 & 0x1FF).count("1")
        elif kind == 2: q += 2
        elif kind == 3:
            t = tuple(mmd[q:q + 6]); q += 6
            if t not in seen: seen.append(t)
        elif kind == 4: q += 2
    if bake is not None:
        sy, sx, hh, ww, dy, dx = seen[bake]
        px[dy:dy + hh, dx * 4:dx * 4 + ww * 4] = px[sy:sy + hh, sx * 4:sx * 4 + ww * 4].copy()
    objs = []
    for j, (obj, parent) in enumerate(skel):
        verts, faces, _ = m.read_object(mmd, tmd, obj) if obj < m.u32(mmd, tmd + 8) else ([], [], 0)
        if j and not verts: verts = [[0, 0, 0]]     # a mesh with no vertex would have its first screen position written past its empty buffer (a heap header)
        objs.append((parent, verts, faces))
    # the image: the first 128 columns, the columns from SPLIT under them, the palettes at the bottom; a face that fits neither is moved to free texels
    T = np.zeros((256, 128), np.uint8); used = np.zeros((256, 128), bool); used[PAL_ROW:] = True
    T[:128], T[128:] = px[:, :128], px[:, SPLIT:SPLIT + 128]
    place = {}
    for j, (parent, verts, faces) in enumerate(objs):
        for fi, (quad, uv, _x, _y, _i) in enumerate(faces):
            nv = 4 if quad else 3; us = [uv[2 * c] for c in range(nv)]; vs = [uv[2 * c + 1] for c in range(nv)]
            if max(us) < 128: place[j, fi] = (0, 0); used[min(vs):max(vs) + 1, min(us):max(us) + 1] = True
            elif SPLIT <= min(us) and max(us) < SPLIT + 128: place[j, fi] = (-SPLIT, 128); used[128 + min(vs):129 + max(vs), min(us) - SPLIT:max(us) - SPLIT + 1] = True
    for j, (parent, verts, faces) in enumerate(objs):
        for fi, (quad, uv, _x, _y, _i) in enumerate(faces):
            if (j, fi) in place: continue
            nv = 4 if quad else 3; us = [uv[2 * c] for c in range(nv)]; vs = [uv[2 * c + 1] for c in range(nv)]
            u0, u1, v0, v1 = min(us), max(us), min(vs), max(vs); w, h = u1 - u0 + 1, v1 - v0 + 1
            at = next(((y, x) for y in range(PAL_ROW - h + 1) for x in range(128 - w + 1) if not used[y:y + h, x:x + w].any()), None)
            assert at, "no room for a face's texels"
            T[at[0]:at[0] + h, at[1]:at[1] + w] = px[v0:v1 + 1, u0:u1 + 1]; used[at[0]:at[0] + h, at[1]:at[1] + w] = True
            place[j, fi] = (at[1] - u0, at[0] - v0)
    img = np.zeros((256, 64), np.uint8); img[:] = T[:, 0::2] | (T[:, 1::2] << 4)
    bones = []
    for j, (parent, verts, faces) in enumerate(objs):
        fl = []
        for fi, (quad, uv, px_, py, idx) in enumerate(faces):
            nv = 4 if quad else 3; du, dv = place[j, fi]
            pl = min(max(py - cy, 0), len(pals) - 1) if px_ == cx else 0
            uvs = [[uv[2 * c] + du, uv[2 * c + 1] + dv] for c in range(nv)]
            row = PAL_ROW + pl // 2; x = (pl % 2) * 16
            fl.append(dict(v=list(idx[:nv]), c=list(idx[:nv]), uv=uvs, clut=row * 64 + x // 16, blend=False))
        V = np.array(verts, float).reshape(-1, 3); N = np.zeros_like(V)
        for f in fl:
            a, b, c = (V[f["v"][t]] for t in range(3)); nrm = np.cross(b - a, c - a)
            if np.linalg.norm(nrm): nrm /= np.linalg.norm(nrm)
            for t in f["v"]: N[t] += nrm * SIGN
        nl = np.linalg.norm(N, axis=1, keepdims=True); N = np.where(nl > 0, N / np.maximum(nl, 1e-9), 0)
        bones.append(dict(parent=parent if parent < n and parent != j else -1, verts=[list(map(int, v)) for v in verts],
                          normals=[[int(round(c * 4096)) for c in v] for v in N], faces=fl))
    for r in range(8):         # palettes, two a row
        for s in range(2):
            pl = r * 2 + s
            if pl < len(pals): img[PAL_ROW + r, 32 * s:32 * s + 32] = np.frombuffer(struct.pack("<16H", *pals[pl][:16]), np.uint8)
    keys = []
    for j in range(n):
        ks = []
        for fr in frames:
            if j == 0: ks.append(([4096, 0, 0, 0, 4096, 0, 0, 0, 4096], [0, 0, 0])); continue
            v = fr[j]; sx, sy, sz = v[:3]
            ca, cb, cc = (math.cos(math.radians(a)) for a in v[3:6]); sa, sb, sc = (math.sin(math.radians(a)) for a in v[3:6])
            R = ((cb * cc, -cb * sc, sb), (ca * sc + sa * sb * cc, ca * cc - sa * sb * sc, -sa * cb), (sa * sc - ca * sb * cc, sa * cc + ca * sb * sc, ca * cb))
            ks.append(([int(round(R[r][c] * (sx, sy, sz)[c] * 4096)) for r in range(3) for c in range(3)], [int(round(x)) for x in v[6:9]]))
        keys.append(ks)
    model = dict(bones=bones, animfiles={"A.BIN": dict(keys=keys, group=0, anims=[dict(index=0, frames=[[f] * n for f in range(len(frames))], end="loop", loop=0)])})
    return "%03d_%s" % (i, name), model, img.tobytes()

STEP = {17: 80, 45: 48}       # ticks between two poses: a sleeper breathes slowly (the game steps 2 for the motions of DW2)
TURN = {17}        # Digimon turned half a way round to face the other way (the sprite looks to the other side)

def turn(model):
    """the root turned 180 degrees about the vertical through the middle of the body (the root's origin is not in the middle: it is moved back)"""
    P = npc.idle_poses(model, "A:0"); Wl, Wt = npc.fk(model, P[0])
    V = np.concatenate([(Wl[b] @ np.array(bo["verts"], float).T).T + Wt[b] for b, bo in enumerate(model["bones"]) if len(bo["verts"])])
    cx, cz = (V.min(0)[0] + V.max(0)[0]) / 2, (V.min(0)[2] + V.max(0)[2]) / 2
    ks = model["animfiles"]["A.BIN"]["keys"][1]       # the root's only child: the game sets the root's own turn (the control's), so the turn goes in the child
    for f, (r, t) in enumerate(ks): ks[f] = ([-c for c in r[:3]] + r[3:6] + [-c for c in r[6:]], [int(round(-t[0] + 2 * cx)), t[1], int(round(-t[2] + 2 * cz))])

SIGN = -1.0      # DW2's stored normals point the other way than (b - a) x (c - a): the same winding as these faces
if __name__ == "__main__":
    want = sys.argv[1:]
    for i, k, fid, height, bake, drop, keys in NPCS:
        name, model, image = load(i, k, bake, keys)
        if i in TURN: turn(model)
        if want and not any(w.lower() in name.lower() for w in want): continue
        d = os.environ.get("DW1_TMP", os.path.join(HERE, "..", "build", "dw1")); os.makedirs(os.path.join(d, name), exist_ok=True)
        json.dump(model, open(os.path.join(d, name, "model.json"), "w")); open(os.path.join(d, name, "image.bin"), "wb").write(image)
        npc.SRC, npc.FEET, npc.STEP = d, 10 + drop, STEP.get(i, 2)
        if keys:       # the height given is the Digimon standing (the motion's first frame): a lying one is as long, not as tall
            ext = lambda mo: (lambda e: e[1] - e[0])(npc.extent(mo, npc.idle_poses(mo, "A:0")[0]))
            height = height * ext(model) / ext(load(i, k, bake)[1])
        print(json.dumps(npc.build(name, fid, height, arms=[])))        # no DW2 arm table: its bone numbers are DW2's (for Gabumon they are the head and neck)
