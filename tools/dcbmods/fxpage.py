"""The pieces of an effect model file that wg_fx.py puts together: a bone's mesh, the file's one texture page and what goes into it, and the
faces of what Digital Card Battle draws flat. Everything is read from the player's own disc."""
import struct
import dcb2dw3 as D, pak


def mesh_archive(bone):      # as dw2todw3.mesh_archive, unlit; a face's 'tint' is its colour (128 as drawn)
    v = bone['verts']
    vb = struct.pack('<h4x', len(v)) + b''.join(struct.pack('<3h', *p) for p in v); nb = struct.pack('<h4x', 0)
    groups = {}
    for f in bone['faces']: groups.setdefault((len(f['v']) == 4, f['abr'] + 1 if f['blend'] else 0, f['clut'], f.get('tint', (128, 128, 128))), []).append(f)      # 0 opaque, else the PSX mode + 1
    cmd = bytearray()
    for (quad, semi, clut, tint), fs in sorted(groups.items()):
        cmd += bytes([0xD0, 0x80 | (1 if quad else 0), 0x91, 0xC0, 0xE0 | semi, 0x02, *tint, 0xA0, 0xB0, 0x01, 0, 0, 0, (clut & 63) * 16, clut >> 6, 0])
        for f in fs:
            cmd += bytes([0]) + bytes(f['v'])
            for u, w in f['uv']: cmd += bytes([u, w])
    cmd.append(0xFF)
    return D.archive([vb, nb, bytes(cmd)], 6)


class Page:
    """the file's one texture page: 256 wide, 4 bits, rows of pieces side by side, then the 16 palettes"""
    def __init__(s): s.rows = [bytearray(128) for _ in range(252)]; s.pals = []; s.x = s.y = s.h = 0
    def place(s, w, h):      # w in bytes (two texels each)
        if s.x + w > 128: s.x = 0; s.y += s.h; s.h = 0
        at = (s.x, s.y); s.x += w; s.h = max(s.h, h); assert s.y + h <= 252, 'the texture page is full'
        return at
    def palette(s, colours):
        if colours not in s.pals: s.pals.append(colours); assert len(s.pals) <= 16
        return s.pals.index(colours)
    def image(s):
        h = s.y + s.h; pr = [bytearray(128) for _ in range(4)]
        for r, p in enumerate(s.pals): pr[r // 4][(r % 4) * 32:(r % 4) * 32 + 32] = p
        return b''.join(s.rows[:h] + pr), h


def tim(pak_path, sub):
    """the pak's TIM SUB, 4 bits -> (palettes, pixel rows, bytes a row)"""
    b = open(pak_path, 'rb').read(); c = next(c for c in pak.chunks(b) if c[0] == 5 and c[1] == sub); t = b[c[2]:c[2] + c[3]]
    cl, _, _, cw, ch = struct.unpack_from('<I4H', t, 8); iw, ih = struct.unpack_from('<2H', t, 8 + cl + 8); at = 8 + cl + 12
    return [t[20 + 2 * cw * r:20 + 2 * cw * r + 32] for r in range(ch)], [t[at + 2 * iw * y:at + 2 * iw * (y + 1)] for y in range(ih)], 2 * iw


def put(page, rows):
    """4-bit pixel rows (a list of equal byte strings) into the page -> (u, v) of their top left"""
    w = len(rows[0]); x, y = page.place(w, len(rows))
    for n, row in enumerate(rows): page.rows[y + n][x:x + w] = row
    return x * 2, y


def white(page):
    """a white palette over a solid texel block, for what DCB draws untextured: its colour is the face's tint"""
    if not hasattr(page, 'solid'):
        u, v = put(page, [b'\x11' * 2] * 4); page.solid = ([[u + 1, v + 1]] * 4, page.palette(struct.pack('<2H', 0, 0xFFFF) + bytes(28)))
    return page.solid


def quad(corners, uv, pal, tint, abr=1):
    """a quad seen from both sides (the game culls one of them), corners in strip order"""
    return [(dict(v=[0, 1, 2, 3], uv=uv, blend=True, abr=abr, tint=tint, bone=0), pal), (dict(v=[1, 0, 3, 2], uv=[uv[1], uv[0], uv[3], uv[2]], blend=True, abr=abr, tint=tint, bone=0), pal)], corners


def shape(faces_verts):
    """[(faces, corners)] as one bone"""
    verts = []; faces = []
    for fs, corners in faces_verts:
        o = len(verts); verts += corners
        for f, p in fs: f['v'] = [o + x for x in f['v']]; faces.append((f, p))
    return [dict(parent=-1, verts=verts, pos=[0, 0, 0])], faces, None


def tinted(rgb, a=1.0): return tuple(max(0, min(255, int(c * a / 2))) for c in rgb)
