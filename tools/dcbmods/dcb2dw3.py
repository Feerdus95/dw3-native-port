"""The part of the DCB to DW3 model converter that WarGreymon's attacks use: DW3's archives, poses and key tracks, and DCB's models and clips."""
import math, struct
from pak import chunks
from dcblib import decompress, anim
import omd, todcbm

END = 30000
TOL_POS, TOL_ROT, TOL_SCALE = 3, 4, 6    # what a dropped key may differ by: model units, 1/4096 of a turn, 1/4096 of a size
FEET = 10       # the template's idle's lowest point (the model's y points down; the viewer's floor is y 0)


# ---------------------------------------------------------------- archives (dw2todw3.py's)
def rd32(b, o): return struct.unpack('<I', b[o:o + 4])[0]


def archive(entries, header_slots=None):
    n = header_slots or len(entries)
    out = bytearray(4 * n); offs = []
    for e in entries:
        while len(out) % 4: out.append(0)
        offs.append(len(out)); out += e
    for i, o in enumerate(offs): out[4 * i:4 * i + 4] = struct.pack('<I', o)
    return bytes(out)


def split_archive(a):
    n = rd32(a, 0) // 4; offs = [rd32(a, 4 * i) for i in range(n)]
    ends = sorted(set(offs)) + [len(a)]
    return [a[o:min(x for x in ends if x > o)] for o in offs]


def motions_of(entry):
    slots = []
    for e in split_archive(entry):
        steps = []
        for p in range(0, len(e), 8):
            s = struct.unpack('<4h', e[p:p + 8]); steps.append(s)
            if s[0] == 0x7FFF: break
        slots.append(steps)
    return slots


# ---------------------------------------------------------------- poses
def unwrap(vals):
    out = [vals[0]]
    for v in vals[1:]:
        while v - out[-1] > 2048: v -= 4096
        while v - out[-1] < -2048: v += 4096
        out.append(v)
    return out


def near_idle(P, rest):
    """a motion's rotations made continuous along it, and moved by whole turns to lie within half a turn of the idle's first pose"""
    out = [[None] * len(row) for row in P]
    turn = lambda a, b: sum(abs((x - y + 2048) % 4096 - 2048) for x, y in zip(a, b))
    for b in range(len(P[0])):
        cols = []
        r0 = P[0][b][1]; flip = turn((r0[0] + 2048, 2048 - r0[1], r0[2] + 2048), rest[b][1]) < turn(r0, rest[b][1])    # the other triple of the same orientation, when it is the nearer to the idle's
        for ax in range(3):
            v = unwrap([(row[b][1][0] + 2048, 2048 - row[b][1][1], row[b][1][2] + 2048)[ax] if flip else row[b][1][ax] for row in P]); k = 4096 * round((v[0] - rest[b][1][ax]) / 4096)
            cols.append([x - k for x in v])
        for i, row in enumerate(P): out[i][b] = (row[b][0], tuple(int(cols[ax][i]) for ax in range(3)), row[b][2])
    return out


def lerp_pose(P, f):
    """the pose a fraction of the way from frame i to i+1: positions and scales linearly, rotations along the orientation's own shortest turn (the angles
    lerped would swing through odd orientations, most near the order's poles), the angles then taken on the triple nearest frame i's"""
    i = int(f); w = f - i
    if w == 0: return P[i]
    a, b = P[i], P[(i + 1) % len(P)]
    return [(tuple(round(x + (y - x) * w) for x, y in zip(pa, pb)), slerp_euler(ra, rb, w), tuple(round(x + (y - x) * w) for x, y in zip(sa, sb)))
            for (pa, ra, sa), (pb, rb, sb) in zip(a, b)]


def quat_of(R):
    t = R[0][0] + R[1][1] + R[2][2]
    if t > 0: s = math.sqrt(t + 1) * 2; return ((R[2][1] - R[1][2]) / s, (R[0][2] - R[2][0]) / s, (R[1][0] - R[0][1]) / s, s / 4)
    i = max(range(3), key=lambda k: R[k][k]); j, k = (i + 1) % 3, (i + 2) % 3
    s = math.sqrt(R[i][i] - R[j][j] - R[k][k] + 1) * 2; q = [0.0] * 4; q[i] = s / 4; q[3] = (R[k][j] - R[j][k]) / s; q[j] = (R[j][i] + R[i][j]) / s; q[k] = (R[k][i] + R[i][k]) / s
    return tuple(q)


def slerp_euler(ra, rb, w):
    if ra == rb: return ra
    q0, q1 = quat_of(mat_zyx(ra)), quat_of(mat_zyx(rb)); d = sum(x * y for x, y in zip(q0, q1))
    if d < 0: q1 = tuple(-x for x in q1); d = -d
    if d > 0.9995: q = tuple(x + (y - x) * w for x, y in zip(q0, q1))
    else:
        th = math.acos(d); q = tuple((math.sin((1 - w) * th) * x + math.sin(w * th) * y) / math.sin(th) for x, y in zip(q0, q1))
    m = math.sqrt(sum(x * x for x in q)); x, y, z, c = (v / m for v in q)
    R = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * c), 2 * (x * z + y * c)], [2 * (x * y + z * c), 1 - 2 * (x * x + z * z), 2 * (y * z - x * c)], [2 * (x * z - y * c), 2 * (y * z + x * c), 1 - 2 * (x * x + y * y)]]
    e = todcbm.euler_zyx(R)
    cands = []
    for t in (e, (e[0] + 2048, 2048 - e[1], e[2] + 2048)):
        cands.append(tuple(ra[k] + (t[k] - ra[k] + 2048) % 4096 - 2048 for k in range(3)))
    return min(cands, key=lambda t: sum(abs(t[k] - ra[k]) for k in range(3)))


def mat_zyx(r):
    a, b, c = (x * 2 * math.pi / 4096 for x in r)
    Rx = [[1, 0, 0], [0, math.cos(a), -math.sin(a)], [0, math.sin(a), math.cos(a)]]
    Ry = [[math.cos(b), 0, math.sin(b)], [0, 1, 0], [-math.sin(b), 0, math.cos(b)]]
    Rz = [[math.cos(c), -math.sin(c), 0], [math.sin(c), math.cos(c), 0], [0, 0, 1]]
    mm = lambda A, B: [[sum(A[i][k] * B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
    return mm(mm(Rz, Ry), Rx)


def fk(model, P):
    """each bone's world (rows of [3x3 with the columns scaled | translation]) under the pose P"""
    W = [None] * len(P)
    def get(b):
        if W[b] is None:
            p, r, s = P[b]; R = mat_zyx(r)
            L = [[R[i][j] * s[j] / 4096.0 for j in range(3)] + [p[i]] for i in range(3)]
            par = model['bones'][b]['parent']
            if par >= 0:
                A = get(par)
                L = [[sum(A[i][k] * L[k][j] for k in range(3)) + (A[i][3] if j == 3 else 0) for j in range(4)] for i in range(3)]
            W[b] = L
        return W[b]
    for b in range(len(P)): get(b)
    return W


def extent(model, P):
    """(lowest, highest) y of the posed model (y points down: the lowest is the largest)"""
    W = fk(model, P); lo, hi = -1e9, 1e9
    for b, bo in enumerate(model['bones']):
        M = W[b]
        for v in bo['verts']:
            y = M[1][0] * v[0] + M[1][1] * v[1] + M[1][2] * v[2] + M[1][3]
            lo, hi = max(lo, y), min(hi, y)
    return lo, hi


# ---------------------------------------------------------------- tracks
def simplify(pts, tol):
    if len(pts) <= 2: return list(pts)
    (f0, v0), (f1, v1) = pts[0], pts[-1]
    worst, wi = -1, 0
    for i in range(1, len(pts) - 1):
        f, v = pts[i]; t = (f - f0) / (f1 - f0) if f1 != f0 else 0
        err = max(abs(v[k] - (v0[k] + (v1[k] - v0[k]) * t)) for k in range(3))
        if err > worst: worst, wi = err, i
    if worst <= tol: return [pts[0], pts[-1]]
    return simplify(pts[:wi + 1], tol)[:-1] + simplify(pts[wi:], tol)


def track(frames_vals, tol=0):
    keys = []; i = 0; n = len(frames_vals)
    while i < n:
        j = i
        while j + 1 < n and frames_vals[j + 1][2] == frames_vals[i][2]: j += 1
        keys += simplify([(f, v) for f, v, g in frames_vals[i:j + 1]], tol)
        i = j + 1
    if not keys or keys[-1][0] != END: keys.append((END, keys[-1][1]))
    return keys


def pack_track(keys): return b''.join(struct.pack('<4h', *[max(-32768, min(32767, c)) for c in v], f) for f, v in keys)


def sample(keys, f):
    """what the engine's pose_bone gives at frame F from a track's keys (linear between the kept keys)"""
    prev = keys[0]
    for k in keys:
        if k[0] == f: return k[1]
        if k[0] > f:
            t = (f - prev[0]) / max(k[0] - prev[0], 1); return tuple(a + (b - a) * t for a, b in zip(prev[1], k[1]))
        prev = k
    return keys[-1][1]


def keys_archive(pos, rot, scl):
    return archive([pack_track(pos), pack_track(rot), pack_track(scl), struct.pack('<4h', 0, 0, 30000, 0)])


def tim_archive(image, wpx=256, h=256):
    hw = wpx // 4
    image = image + bytes(hw * 2 * h - len(image))
    tim = struct.pack('<II', 0x10, 0) + struct.pack('<IHHHH', 12 + len(image), 0, 0, hw, h) + image
    return struct.pack('<II', 8, 0) + tim


def branched(P):
    """a clip with each bone's Euler angles on the branch that stays continuous: one orientation has two (rx, ry, rz) triples, (rx+turn/2, turn/2-ry,
    rz+turn/2) being the other, and the principal one flips between them whenever ry crosses a quarter turn (a pole of the order): the engine
    interpolates the angles linearly, so a flip is a spin through half a turn between two frames"""
    out = [list(row) for row in P]
    for b in range(len(P[0])):
        prev = None
        for i, row in enumerate(P):
            p, r, s_ = row[b]; alt = (r[0] + 2048, 2048 - r[1], r[2] + 2048)
            if prev is not None:
                cost = lambda t: sum(abs((t[k] - prev[k] + 2048) % 4096 - 2048) for k in range(3))
                if cost(alt) < cost(r): r = alt
            prev = r; out[i][b] = (p, r, s_)
    return out


def load_dcb(pakpath, scale_to, pose=None, face=True):
    """-> the model dict (bones: parent, verts, normals, faces, pos), its image, and the poses of each clip [frame][bone] = (pos, euler, scale),
    with the model scaled by SCALE_TO: a function of the model's own height giving the factor"""
    b = open(pakpath, 'rb').read(); cs = chunks(b)
    mc = [c for c in cs if c[0] == 0][0]; m = omd.parse(b[mc[2]:mc[2] + mc[3]])
    tc = [c for c in cs if c[0] == 5][0]; t = b[tc[2]:tc[2] + tc[3]]
    bl, cx, cy, cw, ch_ = struct.unpack_from('<IHHHH', t, 8)
    pal = [struct.unpack_from('<%dH' % cw, t, 20 + 2 * cw * r) for r in range(ch_)]
    o = 8 + bl; bl2, ix, iy, iw, ih = struct.unpack_from('<IHHHH', t, o)
    img = t[o + 12:o + 12 + iw * 2 * ih]; ox = (ix % 64) * 2
    rows = bytearray()
    for y in range(ih):
        row = bytearray(128); row[ox:ox + iw * 2] = img[y * iw * 2:(y + 1) * iw * 2][:128 - ox]; rows += row
    H = ih
    B = m['bones']; nb = len(B)
    flat = {}
    model = dict(bones=[], root=next(i for i, x in enumerate(B) if x['parent'] < 0), skipped=0)
    for bi, bn in enumerate(B):
        verts = []; norms = []; faces = []
        for pt in bn['parts']:
            vo, no = len(verts), len(norms); verts += [list(v) for v in pt['verts']]; norms += [list(n) for n in pt['norms']]
            for tri, (cl, tp, tex, code, col) in zip(pt['tris'], pt['attr']):
                if tex: r = (cl >> 6) - cy
                else:       # a flat-colour polygon (the tail's cap): a palette row of that colour alone, any texel of the page then gives it
                    c555 = ((col & 255) >> 3) | (((col >> 8 & 255) >> 3) << 5) | (((col >> 16 & 255) >> 3) << 10)
                    if c555 not in flat:
                        if len(pal) >= 16: model['skipped'] += 1; continue
                        flat[c555] = len(pal); pal.append([c555] * 16)
                    r = flat[c555]
                if not 0 <= r < min(len(pal), 16): r = 0
                clut = ((H + r // 4) << 6) | (r % 4)
                cn = [(no + pt['slot'][x[2]]) if 0 <= x[2] < len(pt['slot']) and pt['slot'][x[2]] >= 0 else 0 for x in tri]
                faces.append(dict(v=[x[0] + vo for x in tri], c=cn, uv=[[x[1] & 0xFF, (x[1] >> 8) & 0xFF] for x in tri], clut=clut, blend=bool(code & 2), abr=(tp >> 5) & 3))
        if len(verts) > 255 or len(norms) > 255: raise ValueError('bone %d: %d vertices, %d normals (the format indexes with a byte)' % (bi, len(verts), len(norms)))
        model['bones'].append(dict(parent=bn['parent'], verts=verts, normals=norms, faces=faces, pos=bn['pos']))
    pr = [bytearray(128) for _ in range(4)]
    for r, p in enumerate(pal[:16]):
        for i, v in enumerate(p[:16]): struct.pack_into('<H', pr[r // 4], (r % 4) * 32 + 2 * i, v)
    for r in pr: rows += r
    clips = {}; loops = {}
    root = model['root']
    def facing(ry):
        """DCB's idle stands turned 447/4096 of a turn to show a three-quarter view to its camera (the attacks face straight on); DW3's idle
        faces straight: the turn is taken out, continuously (the attacks' own turns stay)"""
        return ry + 447 if ry < -447 else (0 if ry <= 0 else ry)
    for i, s, o2, sz in cs:
        if i != 1 or sz < 16: continue
        raw = b[o2:o2 + sz]; n0 = struct.unpack_from('<i', raw, 0)[0]
        d = raw if 0 < n0 < 5000 and sz == 4 + n0 * 772 else decompress(b, o2)
        loop, keys = anim(d)
        fr, looped, ls = todcbm.sim(keys, loop)
        def rot(k, f):
            r = f[k][1]
            if ('mirror', k, -1) in (pose or {}): r = f[pose[('mirror', k, -1)]][1]; r = (r[0], -r[1], -r[2])
            for c_ in (s, -1):
                if ('rot', k, c_) in (pose or {}): r = tuple(c * q for c, q in zip(r, pose[('rot', k, c_)]))
                if ('add', k, c_) in (pose or {}): r = tuple(c + q for c, q in zip(r, pose[('add', k, c_)]))
            r = tuple(int(round(c)) for c in r)
            return todcbm.rot_euler(r[0], facing(r[1]), r[2]) if k == root and face else todcbm.rot_euler(*r)
        clips[s] = [[(( bp[0] + f[k][0][0], bp[1] + f[k][0][1], bp[2] + f[k][0][2]), rot(k, f), f[k][2])
                     for k, bp in ((k, B[k]['pos']) for k in range(nb))] for f in fr]
        loops[s] = ls if looped else None
        clips[s] = branched(clips[s])
    return model, bytes(rows), clips, loops
