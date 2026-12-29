"""Digital Card Battle's models as the game holds and plays them, for dcbview.py: a model of a PAK (its OMD, chunk 0, and its clips, chunk 1), the
key easing a tick at a time (dcb_decomp src/main/model/model_anim.c and anim_control.c), the bones' matrices (scene3d.c: renderSceneModels) and
the video memory its textures are read from (src/main/gfx/vram_upload.c). todcbm.py replays one clip alone from its first key; this one keeps the
channels across clips, so a clip starts from wherever the last one left the bones, the way the game blends them."""
import math, struct
from array import array
import omd, pak
from dcblib import decompress
from dcbvm import cdiv, s16

TURN = math.tau / 4096


def rot_x(a): c, s = math.cos(a * TURN), math.sin(a * TURN); return [[1, 0, 0], [0, c, -s], [0, s, c]]
def rot_y(a): c, s = math.cos(a * TURN), math.sin(a * TURN); return [[c, 0, s], [0, 1, 0], [-s, 0, c]]
def rot_z(a): c, s = math.cos(a * TURN), math.sin(a * TURN); return [[c, -s, 0], [s, c, 0], [0, 0, 1]]
def mul3(A, B): return [[A[i][0] * B[0][j] + A[i][1] * B[1][j] + A[i][2] * B[2][j] for j in range(3)] for i in range(3)]
def rot_xyz(r): return mul3(mul3(rot_x(r[0]), rot_y(r[1])), rot_z(r[2]))      # libgte's RotMatrix
def rot_yxz(r): return mul3(mul3(rot_y(r[1]), rot_x(r[0])), rot_z(r[2]))      # libgte's RotMatrixYXZ


def affine(R, t, scale=None):
    """a 3x4 [R with its columns sized by SCALE | t] (libgte's ScaleMatrix sizes the columns: 4096 is 1)"""
    if scale: R = [[R[i][j] * scale[j] / 4096.0 for j in range(3)] for i in range(3)]
    return [R[i] + [t[i]] for i in range(3)]


def compose(A, B):
    """A after B, both 3x4"""
    return [[A[i][0] * B[0][j] + A[i][1] * B[1][j] + A[i][2] * B[2][j] + (A[i][3] if j == 3 else 0) for j in range(4)] for i in range(3)]


def apply(M, p): return [M[i][0] * p[0] + M[i][1] * p[1] + M[i][2] * p[2] + M[i][3] for i in range(3)]


IDENTITY = [[1.0, 0, 0, 0], [0, 1.0, 0, 0], [0, 0, 1.0, 0]]


class Vram:
    """the 1024x512 words of video memory; SERIAL changes with every write, for what caches its texels"""
    def __init__(s): s.w = array('H', bytes(1024 * 512 * 2)); s.serial = 0

    def load(s, x, y, w, h, words):
        for r in range(h):
            if 0 <= y + r < 512 and 0 <= x and x + w <= 1024: s.w[(y + r) * 1024 + x:(y + r) * 1024 + x + w] = array('H', words[r * w:(r + 1) * w])
        s.serial += 1

    def store(s, x, y, w, h): return [v for r in range(h) for v in s.w[(y + r) * 1024 + x:(y + r) * 1024 + x + w]]

    def tims(s, data, dx=0, dy=0, pixel=None, clut=None):
        """every TIM of a list, at its own place moved by (DX, DY) (uploadTimListOffset), or the first one at PIXEL and CLUT (uploadTim) -> their
        (clut rect, pixel rect)"""
        o = 0; out = []
        while o + 8 <= len(data) and struct.unpack_from('<I', data, o)[0] == 0x10:
            flags = struct.unpack_from('<I', data, o + 4)[0]; o += 8; rects = []
            for part in ((1, 0) if flags & 8 else (0,)):
                n, x, y, w, h = struct.unpack_from('<I4H', data, o); words = struct.unpack_from('<%dH' % (w * h), data, o + 12); o += n
                at = (clut if part else pixel) if pixel else None
                x, y = at if at else (x + dx, y + dy); s.load(x, y, w, h, words); rects.append((x, y, w, h))
            out.append(tuple(rects) if flags & 8 else (None, rects[0]))
            if pixel: break
        return out


def chunk(data, kind, sub):
    """the PAK's chunk KIND of number SUB, or None (findPakChunk)"""
    for i, s, o, n in pak.chunks(data):
        if i == kind and s == sub: return data[o:o + n]
    return None


def keys_of(raw):
    """a clip's chunk (stored plain or packed) -> its keys' bytes: a count, then 772 bytes a key"""
    n = struct.unpack_from('<i', raw, 0)[0]
    return raw if 0 < n < 5000 and len(raw) == 4 + n * 772 else decompress(raw, 0)


class Model:
    """Model of the game: its bones and faces, where it stands, and the nine eased channels a bone (and one more entry after the last bone: the
    camera that follows the model). SLOT picks its place in video memory as loadModel does (model_load.c:171-177)"""
    def __init__(s, data, ident, vram_slot, vram, tim=None):
        m = omd.parse(data); s.id = ident; s.nobj = len(m['bones']); s.parent = [b['parent'] for b in m['bones']]; s.bonepos = [b['pos'] for b in m['bones']]
        s.pos = [0, 0, 0]; s.rot = [0, 0, 0]; s.scale = [4096, 4096, 4096]; s.textured = bool(vram_slot)
        dx, dy = ((vram_slot & 15) * 64 - 320, 256 if vram_slot & 16 else 0) if vram_slot else (0, 0)
        if vram_slot and tim: vram.tims(tim, dx, dy)
        s.page = ((vram_slot & 15) * 64, 256 if vram_slot & 16 else 0)
        s.bones = []
        for b in m['bones']:
            verts = []; faces = []
            for part in b['parts']:
                base = len(verts); verts += [tuple(v) for v in part['verts']]
                for tri, (cl, tp, tex, code, col) in zip(part['tris'], part['attr']):
                    look = None
                    if tex and vram_slot:      # the face's page and palette, moved with the model (tmd_sort.c adds tpageOffset and clutOffset)
                        look = ((tp & 15) * 64 + dx, (tp >> 4 & 1) * 256 + dy, tp >> 7 & 3, (cl & 63) * 16 + dx, (cl >> 6) + dy)
                    faces.append(([base + c[0] for c in tri], [(c[1] & 255, c[1] >> 8 & 255) for c in tri], look, (tp >> 5 & 3) if code & 2 else None,
                                  (col & 255, col >> 8 & 255, col >> 16 & 255)))
            s.bones.append((verts, faces))
        s.anims = {}; s.ch = [[[0, 0, 0, 0] for _ in range(9)] for _ in range(33)]      # value, velocity, accel0, accel1
        for b in range(33):
            for i in range(6, 9): s.ch[b][i][0] = 0x10000000
        s.attr = [0] * s.nobj; s.key_timer = -1; s.half_timer = 0; s.key = 0; s.clip = 0; s.loop_key = -1; s.root_only = 0
        s.rots = [(0, 0, 0)] * s.nobj; s.trans = [tuple(p) for p in s.bonepos]; s.sizes = [(4096, 4096, 4096)] * s.nobj; s.sounds = []

    def add_clip(s, index, raw):
        d = keys_of(raw); n = struct.unpack_from('<i', d, 0)[0]
        s.anims[index] = [(struct.unpack_from('<hh', d, 4 + 772 * k), [struct.unpack_from('<12h', d, 8 + 772 * k + 24 * b) for b in range(32)]) for k in range(n)]

    def snapshot(s):
        """updateModelBoneMatrices' first half: the bones' matrices are built from the channels as they are now"""
        for b in range(s.nobj):
            c = s.ch[b]
            s.rots[b] = tuple(cdiv(c[i][0], 0x100000) for i in range(3))
            s.trans[b] = tuple(s16(c[3 + i][0] >> 16) + s.bonepos[b][i] for i in range(3)); s.sizes[b] = tuple(s16(c[6 + i][0] >> 16) for i in range(3))

    def pose_first(s, clip):
        """applyAnimationFirstFrame: on the clip's first key, held"""
        for b, k in enumerate(s.anims[clip][0][1]):
            for i, v in enumerate((k[0], k[1], k[2], k[4], k[5], k[6], k[8], k[9], k[10])): s.ch[b][i][:2] = [v << (20 if i < 3 else 16), 0]
        s.snapshot(); s.pause()

    def pause(s): s.key_timer = -1 if s.key_timer <= 0 else -s.key_timer      # anim_control.c:19
    def resume(s): s.key_timer = abs(s.key_timer) if s.key_timer < 0 else s.key_timer

    def start(s, clip, root_only=0):
        """startModelAnimation(slot, clip, -2, rootOnly): towards the clip's first key from wherever the bones are"""
        s.clip = clip; s.root_only = root_only; s.loop_key = s.anims[clip][0][1][0][11]; s.key = 0; s.load_next(0, -1)

    def load_next(s, loop_key, mode):
        """loadNextAnimationKeyframe: ease every channel to key s.key, to arrive with the mean of this key's slope and the next one's"""
        keys = s.anims[s.clip]
        if s.key < 0: s.key_timer = -1; return
        (dur, sound), key = keys[s.key]; nxt = key
        if sound: s.sounds.append(sound - 1)
        half = dur; length = half * 2; s.half_timer = half; s.key_timer = length; nlen = 1
        to = s.key + 1 if mode == 0 and s.key + 1 < len(keys) else loop_key
        if to >= 0: s.key = to; nlen = keys[to][0][0] * 2; nxt = keys[to][1]
        else: s.key = -1
        if s.root_only: length //= 2; s.key_timer = length; s.half_timer //= 2
        for b in range(s.nobj + 1):
            k, n = key[b], nxt[b]
            if b < s.nobj and s.attr[b] != 2: s.attr[b] = k[3]
            goal = (k[0], k[1], k[2], k[4], k[5], k[6], k[8], k[9], k[10]); after = (n[0], n[1], n[2], n[4], n[5], n[6], n[8], n[9], n[10])
            for i, c in enumerate(s.ch[b]):
                sh = 20 if i < 3 else 16
                if s.root_only:      # the bones go straight to the key in half the time (model_anim.c:238)
                    c[1] = cdiv((goal[i] << sh) - c[0], length or 1); continue
                c[0] = (cdiv(c[0], 0x100000) if i < 3 else s16(c[0] >> 16)) << sh
                slope = cdiv((goal[i] << sh) - c[0], length or 1); end = cdiv(cdiv((after[i] - goal[i]) << sh, nlen or 1) + slope, 2)
                mid = slope * 2 - cdiv(end + c[1], 2); c[2] = cdiv(mid - c[1], half); c[3] = cdiv(end - mid, half)

    def tick(s):
        """the model's turn in runModelAnimationTask (only a model that is shown gets it)"""
        if s.key_timer < 0: return
        s.key_timer -= 1
        if s.key_timer <= 0: s.load_next(s.loop_key, 0)
        s.snapshot()
        for b in range(s.nobj + 1):
            for c in s.ch[b]: c[0] += c[1]
        s.half_timer -= 1
        for b in (range(s.nobj, s.nobj + 1) if s.root_only else range(s.nobj + 1)):
            for c in s.ch[b]: c[1] += c[2] if s.half_timer >= 0 else c[3]

    def camera(s):
        """the entry after the last bone: (position, angles) of the camera that follows the model (camera.c:139)"""
        c = s.ch[s.nobj]
        return [s16(c[3 + i][0] >> 16) for i in range(3)], [cdiv(c[i][0], 0x100000) for i in range(3)]

    def matrices(s, root):
        """each bone's 3x4 under ROOT (the model's own root in the view, or an effect's matrix)"""
        out = [None] * s.nobj
        def get(b):
            if out[b] is None:
                L = affine(rot_yxz(s.rots[b]), list(s.trans[b]), s.sizes[b]); p = s.parent[b]
                out[b] = compose(get(p) if p >= 0 else root, L)
            return out[b]
        for b in range(s.nobj): get(b)
        return out

    def root(s, view):
        """the model's root in the view: where it stands, turned (RotMatrixYXZ) and sized (scene3d.c:61-69)"""
        return compose(view, affine(rot_yxz(s.rot), s.pos, s.scale))
