"""Digital Card Battle's camera for one attack clip, as DW3 script camera operations.

DCB's camera (dcb_decomp src/main/model/camera.c) follows the attacker: the clip's channel after the bones' (index = bone count) holds the camera's
position (in the attacker's own space) and angles, the view being R*(p - eye) with R = RotMatrix(-angles). That camera looks at the attacker's
pelvis, about 1500 units off, through a 448 projection on the same 240-line screen as DW3's. DW3's script camera is an eye and a target (op 5, mode 1),
in the stage's space (the attacker at +Z, facing the enemy at -Z, heights up). Both rigs face -z (DCB's Express Claw runs to -1267), and DW3's
model is DCB's with x mirrored (the DW2 rig, see dcbretarget.py), the size K times DCB's: (x, y, z) -> (-x, -y, Z0 + z) times K."""
import math, struct
import dcb2dw3 as D, todcbm
from pak import chunks

STAGE_Z = 5700        # where DW3 stands the attacker (the enemy is at about -5800)
PROJ = 448            # DCB's own: the screen is 320x240 in both games, so the same framing
TICKS = 2             # DCB frames are 2 ticks of the motion (flame_dcb.py's)


def channel(pak, clip, bone=19):
    """the camera's (position, angles) in each frame of DCB's CLIP"""
    b = open(pak, 'rb').read()
    for i, s, o2, sz in chunks(b):
        if i != 1 or sz < 16 or s != clip: continue
        raw = b[o2:o2 + sz]; n0 = struct.unpack_from('<i', raw, 0)[0]
        d = raw if 0 < n0 < 5000 and sz == 4 + n0 * 772 else D.decompress(b, o2)
        loop, keys = D.anim(d); fr, _, _ = todcbm.sim(keys, loop)
        return [f[bone] for f in fr]
    raise KeyError(clip)


def frames(model, clips, pak, clip, k, mirror_x=False, pelvis=7, shift=(0, 0, 0)):
    """-> [(eye, target)] per frame in the script's space; K = DW3's size over DCB's"""
    sx = 1 if mirror_x else -1
    out = []
    for ch, pose in zip(channel(pak, clip, len(model['bones'])), clips[clip]):      # the camera's channel is the one after the bones'
        eye = [float(c) for c in ch[0]]; r = ch[1]
        Rx, Ry, Rz = (D.mat_zyx([-r[i] if j == i else 0 for j in range(3)]) for i in range(3))
        f = todcbm.mul(todcbm.mul(Rx, Ry), Rz)[2]      # the view's z axis in the attacker's space (libgte's RotMatrix turns x of y of z)
        M = D.fk(model, pose); pel = [M[pelvis][i][3] for i in range(3)]   # the pelvis it looks at
        d = max(sum(f[i] * (pel[i] - eye[i]) for i in range(3)), 300.0)
        tgt = [eye[i] + f[i] * d for i in range(3)]
        conv = lambda p: (sx * p[0] * k + shift[0], -(p[1] * k + shift[1]), STAGE_Z + p[2] * k + shift[2])
        out.append((conv(eye), conv(tgt)))
    return out


def keys(fr, tol=220.0):
    """the frames to put a camera on so that straight lines between them stay within TOL of the eye and the target: [frame, ...]"""
    pts = [e + t for e, t in fr]; ks = [0]; i = 0
    while i < len(pts) - 1:
        j = i + 1
        while j + 1 < len(pts):
            ok = all(abs(pts[m][a] - (pts[i][a] + (pts[j + 1][a] - pts[i][a]) * (m - i) / (j + 1 - i))) <= tol for m in range(i + 1, j + 1) for a in range(6))
            if not ok: break
            j += 1
        ks.append(j); i = j
    return ks


def script(fr, tol=220.0, lead=10):
    """-> the camera ops (a flat list of halfwords) from the motion's start: one camera of the clip's frame 0 reached in LEAD ticks (the motion blends in from
    the idle), then a camera at each key, each reached in the ticks since the last, and a wait for them"""
    ks = keys(fr, tol); s = []
    def cam(t, f):
        e, a = fr[f]
        # farther than a halfword holds: the eye comes closer along its own line and the projection shrinks as much, which frames the same
        k = min([1.0] + [(32000 - abs(q)) / (abs(p - q)) for p, q in zip(e, a) if abs(p) > 32000]); e = [q + (p - q) * k for p, q in zip(e, a)]
        return [5, t, 1, *[int(round(c)) for c in e], *[int(round(c)) for c in a], 0, 0, 0, 0, 0, 0, 0, int(round(PROJ * k))]
    s += cam(lead, 0) + [11, lead]
    for a, b in zip(ks, ks[1:]):
        t = (b - a) * TICKS; s += cam(t, b) + [11, t]
    return s, ks
