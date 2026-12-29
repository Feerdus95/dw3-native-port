"""A software GPU for dcbview.py, in plain Python: the primitives of dcbkinds.py and dcbscene.py drawn the way the PlayStation draws them
(textures read from the emulated video memory with their palette, colour 0 see-through, a texel times the face's colour over 128, the four
semi-transparency modes), sorted far to near by their mean depth as the game's ordering table does, and the PNG and the lettering of the sheets.

Not the PlayStation's: the depth of a primitive is its mean z, with none of the fixed places in the ordering table some effects ask for, and a
screen rectangle (a fade) always goes over everything, which is where the game puts it (ot[1], sug_fade_rect.c:46)."""
import math, struct, zlib
from dcbanim import apply

NEAR = 24
PROJECTION = 448      # setupSceneProjection(0x1C0), the centre at (160, 120) (scene3d.c:146, sug_battle.c)
GLYPHS = dict(zip("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.,:-+=()/%#_'!?<>*[]",
                  '75557 26227 71747 71717 55711 74717 74757 71222 75757 75717 25755 65656 34443 65556 74647 74644 34553 55755 72227 11152 55655 44447 '
                  '57755 65555 25552 65644 25563 65655 34216 72222 55557 55552 55775 55255 55222 71247 00002 00024 02020 00700 02720 07070 12221 42224 '
                  '11244 51245 57575 00007 22000 22202 71202 12421 42124 52725 32223 62226'.split()))


class Canvas:
    def __init__(s, w, h, bg=(0, 0, 0)): s.w, s.h = w, h; s.px = bytearray(bytes(bg) * (w * h))

    def blit(s, other, x, y):
        for r in range(other.h):
            if 0 <= y + r < s.h: s.px[((y + r) * s.w + x) * 3:((y + r) * s.w + x + other.w) * 3] = other.px[r * other.w * 3:(r + 1) * other.w * 3]

    def box(s, x, y, w, h, col):
        for r in range(max(0, y), min(s.h, y + h)): s.px[(r * s.w + x) * 3:(r * s.w + x + w) * 3] = bytes(col) * w

    def text(s, x, y, text, col=(255, 255, 255), k=1):
        """3x5 letters, K times as big; -> the x after them"""
        col = bytes(col)
        for ch in text.upper():
            g = GLYPHS.get(ch)
            if g:
                for r, row in enumerate(g):
                    for c in range(3):
                        if int(row) >> (2 - c) & 1:
                            for yy in range(y + r * k, y + r * k + k):
                                if 0 <= yy < s.h and 0 <= x + c * k and x + c * k + k <= s.w: s.px[(yy * s.w + x + c * k) * 3:(yy * s.w + x + c * k + k) * 3] = col * k
            x += 4 * k
        return x

    def png(s, path):
        raw = b''.join(b'\0' + bytes(s.px[r * s.w * 3:(r + 1) * s.w * 3]) for r in range(s.h))
        part = lambda tag, data: struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))
        with open(path, 'wb') as f:
            f.write(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', s.w, s.h, 8, 2, 0, 0, 0)) + part(b'IDAT', zlib.compress(raw, 6)) + part(b'IEND', b''))


class Texels:
    """rows of a texture page, read from video memory when first asked for and again when it has changed"""
    def __init__(s, vram): s.vram = vram; s.rows = {}; s.serial = -1

    def row(s, look, v):
        if s.serial != s.vram.serial: s.rows = {}; s.serial = s.vram.serial
        key = (look, v); got = s.rows.get(key)
        if got is None:
            px, py, depth, cx, cy = look; w = s.vram.w; base = ((py + v) & 511) * 1024; pal = (cy & 511) * 1024 + cx; got = []
            for u in range(256):
                if depth == 0: c = w[pal + (w[base + (px + (u >> 2) & 1023)] >> ((u & 3) * 4) & 15) & 0x7FFFF]
                elif depth == 1: c = w[pal + (w[base + (px + (u >> 1) & 1023)] >> ((u & 1) * 8) & 255) & 0x7FFFF]
                else: c = w[base + (px + u & 1023)]
                got.append(((c & 31) << 3, (c >> 5 & 31) << 3, (c >> 10 & 31) << 3, c >> 15) if c else None)
            s.rows[key] = got
        return got


def clip(pts, uvs, cols):
    """a polygon cut at the near plane -> [(point, texel, colour)]"""
    n = len(pts); out = []
    for i in range(n):
        a, b = pts[i], pts[(i + 1) % n]
        if a[2] >= NEAR: out.append((a, uvs and uvs[i], cols[i]))
        if (a[2] >= NEAR) != (b[2] >= NEAR) and (n > 2 or i == 0):
            t = (NEAR - a[2]) / (b[2] - a[2]); j = (i + 1) % n
            out.append(([a[k] + (b[k] - a[k]) * t for k in range(3)], uvs and tuple(uvs[i][k] + (uvs[j][k] - uvs[i][k]) * t for k in range(2)),
                        tuple(cols[i][k] + (cols[j][k] - cols[i][k]) * t for k in range(3))))
    return out


def mix(px, i, c, blend):
    """one pixel through the GPU's semi-transparency: 0 half and half, 1 added, 2 taken away, 3 a quarter added"""
    for k in range(3):
        b = px[i + k]; f = c[k]
        v = (b + f) >> 1 if blend == 0 else b + f if blend == 1 else b - f if blend == 2 else b + (f >> 2)
        px[i + k] = 255 if v > 255 else 0 if v < 0 else v


def triangle(cv, p, uv, col, look, blend, tex):
    (x0, y0), (x1, y1), (x2, y2) = p; area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
    if abs(area) < 1e-6: return
    top = max(0, math.ceil(min(y0, y1, y2) - 0.5)); bottom = min(cv.h - 1, math.floor(max(y0, y1, y2) - 0.5)); px = cv.px; w = cv.w
    flat = look is None and col[0] == col[1] == col[2]
    if flat: c = tuple(max(0, min(255, int(v))) for v in col[0]); cb = bytes(c)
    else:
        grad = lambda a0, a1, a2: (((a1 - a0) * (y2 - y0) - (a2 - a0) * (y1 - y0)) / area, ((a2 - a0) * (x1 - x0) - (a1 - a0) * (x2 - x0)) / area)
        gc = [grad(col[0][k], col[1][k], col[2][k]) for k in range(3)]; plain = col[0] == col[1] == col[2] == (128, 128, 128)
        if look:
            gu = grad(uv[0][0], uv[1][0], uv[2][0]); gv = grad(uv[0][1], uv[1][1], uv[2][1])
            ulo, uhi = min(t[0] for t in uv), max(t[0] for t in uv); vlo, vhi = min(t[1] for t in uv), max(t[1] for t in uv)
    edges = ((x0, y0, x1, y1), (x1, y1, x2, y2), (x2, y2, x0, y0))
    for y in range(top, bottom + 1):
        yc = y + 0.5; xs = [ax + (yc - ay) * (bx - ax) / (by - ay) for ax, ay, bx, by in edges if (ay <= yc < by) or (by <= yc < ay)]
        if len(xs) < 2: continue
        xl = max(0, math.ceil(min(xs) - 0.5)); xr = min(w - 1, math.floor(max(xs) - 0.5))
        if xr < xl: continue
        i = (y * w + xl) * 3
        if flat:
            if blend is None: px[i:i + (xr - xl + 1) * 3] = cb * (xr - xl + 1)
            else:
                for x in range(xl, xr + 1): mix(px, i, c, blend); i += 3
            continue
        dx = xl + 0.5 - x0; dy = yc - y0
        r, g, b = (col[0][k] + dx * gc[k][0] + dy * gc[k][1] for k in range(3)); rs, gs, bs = gc[0][0], gc[1][0], gc[2][0]
        if look:
            u = uv[0][0] + dx * gu[0] + dy * gu[1]; v = uv[0][1] + dx * gv[0] + dy * gv[1]; us, vs = gu[0], gv[0]; rows = {}
            for x in range(xl, xr + 1):
                vi = int(min(vhi, max(vlo, v))) & 255; row = rows.get(vi)
                if row is None: row = rows[vi] = tex.row(look, vi)
                t = row[int(min(uhi, max(ulo, u))) & 255]
                if t:
                    c = t if plain else (min(255, int(t[0] * r) >> 7), min(255, int(t[1] * g) >> 7), min(255, int(t[2] * b) >> 7))
                    if blend is not None and t[3]: mix(px, i, c, blend)
                    else: px[i] = c[0]; px[i + 1] = c[1]; px[i + 2] = c[2]
                u += us; v += vs; r += rs; g += gs; b += bs; i += 3
        else:
            for x in range(xl, xr + 1):
                c = (max(0, min(255, int(r))), max(0, min(255, int(g))), max(0, min(255, int(b))))
                if blend is None: px[i] = c[0]; px[i + 1] = c[1]; px[i + 2] = c[2]
                else: mix(px, i, c, blend)
                r += rs; g += gs; b += bs; i += 3


def line(cv, a, b, ca, cb, blend):
    dx, dy = b[0] - a[0], b[1] - a[1]; t0, t1 = 0.0, 1.0
    for p, q in ((-dx, a[0]), (dx, cv.w - 1 - a[0]), (-dy, a[1]), (dy, cv.h - 1 - a[1])):      # cut to the screen
        if p == 0:
            if q < 0: return
        else:
            t = q / p
            if p < 0: t0 = max(t0, t)
            else: t1 = min(t1, t)
    if t0 > t1: return
    n = int(max(abs(dx), abs(dy)) * (t1 - t0)) + 1
    for k in range(n + 1):
        t = t0 + (t1 - t0) * k / n; x = int(a[0] + dx * t + 0.5); y = int(a[1] + dy * t + 0.5)
        if 0 <= x < cv.w and 0 <= y < cv.h:
            c = tuple(max(0, min(255, int(ca[j] + (cb[j] - ca[j]) * t))) for j in range(3)); i = (y * cv.w + x) * 3
            if blend is None: cv.px[i:i + 3] = bytes(c)
            else: mix(cv.px, i, c, blend)


def draw(cv, prims, tex, flat=None):
    """PRIMS, their points in the camera's space, onto the canvas: in perspective as the game's, or, with FLAT = (scale, centre x, centre y),
    straight on without it. A face with CULL is left out when it shows its back (nclip, as the game's)"""
    items = []; rects = []
    for n, (kind, pts, uv, col, look, blend, cull, facing) in enumerate(prims):
        if kind == 'R': rects.append((pts, col, blend)); continue
        if flat:
            k, cx, cy = flat; scr = [(cx + p[0] * k, cy + p[1] * k) for p in pts]; z = sum(p[2] for p in pts) / len(pts)
        else:
            cut = clip(pts, uv, col)
            if len(cut) < len(pts): continue
            pts = [c[0] for c in cut]; uv = uv and [c[1] for c in cut]; col = [c[2] for c in cut]
            scr = [(160 + p[0] * PROJECTION / p[2], 120 + p[1] * PROJECTION / p[2]) for p in pts]; z = sum(p[2] for p in pts) / len(pts)
        if kind == 'T' and cull and (scr[1][0] - scr[0][0]) * (scr[2][1] - scr[0][1]) - (scr[2][0] - scr[0][0]) * (scr[1][1] - scr[0][1]) <= 0: continue
        items.append((-z, n, kind, scr, uv, col, look, blend))
    items.sort(key=lambda i: i[:2])
    for _, _, kind, scr, uv, col, look, blend in items:
        if kind == 'L': line(cv, scr[0], scr[1], col[0], col[1], blend)
        else:
            for j in range(1, len(scr) - 1):
                triangle(cv, (scr[0], scr[j], scr[j + 1]), uv and (uv[0], uv[j], uv[j + 1]), (col[0], col[j], col[j + 1]), look, blend, tex)
    if flat: return
    for (x, y, w, h), col, blend in rects:
        for r in range(max(0, y), min(cv.h, y + h)):
            i = (r * cv.w + max(0, x)) * 3
            for _ in range(max(0, x), min(cv.w, x + w)): mix(cv.px, i, col, blend); i += 3


def from_side(prims, inv):
    """the primitives as a camera far off on the stage's -x sees them (its x the stage's -z, its depth the stage's x): INV takes the view
    back to the stage. What the game turns to its camera is turned to this one"""
    def turn(p): w = apply(inv, p); return (-w[2], w[1], w[0])
    out = []
    for kind, pts, uv, col, look, blend, cull, facing in prims:
        if kind == 'R': continue
        if facing: c = turn(facing); pts = [(c[0] + p[0] - facing[0], c[1] + p[1] - facing[1], c[2] + p[2] - facing[2]) for p in pts]
        else: pts = [turn(p) for p in pts]
        out.append((kind, pts, uv, col, look, blend, cull, None))
    return out
