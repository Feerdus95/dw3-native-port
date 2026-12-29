"""The kinds of effect a Digital Card Battle effect script creates, each ticked as the game ticks it and drawn as the primitives the game would
send to the GPU, for dcbview.py. Read from dcb_decomp: rings and streaks src/main/model/effect_prims.c, sprites src/sugseg/effect/
sug_sprite_effect.c and src/sugseg/battle/sug_sprite.c, model effects sug_model_effect.c, trails sug_trail.c and sug_history.c, screen fades
sug_fade_rect.c, scrolling textures sug_scroll_texture.c.

A primitive is (kind, points, texels, colours, look, blend, cull, facing): 'T' a triangle or 'L' a line, its points in the view's space; LOOK
the texture (page x, y, depth, palette x, y) or None; BLEND the GPU's semi-transparency mode or None; FACING the centre of what the game turns
to the camera (the side view turns it to itself)."""
import struct
from dcbanim import Model, apply, chunk
from dcbmotion import Fx, Xform, rsin, rcos, RNG
from dcbvm import REG, cdiv, s16


def quad(out, p, uv, col, look, blend, cull=0, facing=None):
    """a GPU quad: the strip 0-1-2, 1-3-2"""
    for a, b, c in ((0, 1, 2), (1, 3, 2)):
        out.append(('T', (p[a], p[b], p[c]), uv and (uv[a], uv[b], uv[c]), (col[a], col[b], col[c]), look, blend, cull, facing))


def page_of(regs, side):
    """the texture a ring or a trail names in the registers -> (look, (u, v, w, h)) (sug_effect_script.c:956, SUG_createRingFromParams)"""
    r = lambda n: regs[REG[n]]; depth = r('texDepth') & 3; y = side * 256 + r('texY')
    u = (r('texX') & 63) << (2 if depth == 0 else 1 if depth == 1 else 0)
    return (r('texX') & 0x3C0, y & 0x100, depth, r('clutX') & 0x3F0, side * 256 + r('clutY')), (u & 255, y & 255, r('texW') & 255, r('texH') & 255)


class Plain(Fx):
    """EFFECT_OBJECT: a motion with nothing drawn, for other effects to hang from"""
    name = 'object'
    def __init__(s, regs, parent, host): Fx.__init__(s, regs, parent)
    def step(s, out): s.tick(0)


class Ring(Fx):
    name = 'ring'
    def __init__(s, regs, parent, host):
        Fx.__init__(s, regs, parent); r = lambda n: regs[REG[n]]
        s.n = r('count'); s.kind = r('primKind'); s.level = s16(r('brightness')); s.last = -1; s.axis = r('flags') & 255; s.cull = r('cull') & 255
        s.blend = (r('abr') & 3) if r('semiTrans') & 255 else None      # createRingEffect's 'abr' is the script's semiTrans, its 'texDepth' the mode
        s.cols = [tuple(r(c + str(i)) & 255 for c in 'rgb') for i in range(3)]
        ri, ro, mid, zi, zo = (s16(r(n)) for n in ('innerR', 'outerR', 'midPercent', 'innerZ', 'outerZ'))
        s.look, s.uv = page_of(regs, host.side) if s.kind == 13 else (None, None); s.verts = []
        for i in range(s.n):      # buildRingEffectMesh: inner, middle and outer ring at both edges of the segment
            for rad, z in ((ri, zi), (ri + cdiv((ro - ri) * mid, 100), zi + cdiv((zo - zi) * mid, 100)), (ro, zo)):
                for j in (i, i + 1):
                    a = cdiv(j << 12, s.n); s.verts.append((s16(cdiv(rsin(a) * rad, 4096)), s16(cdiv(rcos(a) * rad, 4096)), z))

    def step(s, out):
        if s.suspended: s.delay(); return
        s.tick(s.axis); s.level = s.brightness(s.level)
        if s.level == 0: return
        c = [tuple(v * s.level // 256 for v in col) for col in s.cols]; uv = None
        if s.uv: u, v, w, h = s.uv; uv = ((u, v), (u + w, v), (u, v + h), (u + w, v + h))      # setPrimQuadUvRect: the whole rect on every quad
        if s.kind not in (9, 13): return
        for i in range(s.n):
            p = [apply(s.m, v) for v in s.verts[6 * i:6 * i + 6]]
            quad(out, p[0:4], uv, (c[0], c[0], c[1], c[1]), s.look, s.blend, s.cull)
            quad(out, p[2:6], uv, (c[1], c[1], c[2], c[2]), s.look, s.blend, s.cull)


class Sprite(Fx):
    name = 'sprite'
    def __init__(s, regs, parent, host):
        r = lambda n: regs[REG[n]]; s.moves = r('vramEnt') != 0
        Fx.__init__(s, regs, parent if s.moves else None)
        s.sheet = host.scene.sprites.get((r('id'), host.side)); s.level = r('brightness') if s.moves else 0xFF
        s.flip = (r('flipX') & 1, r('flipY') & 1); s.axis = 1 if r('unk724') == 0 else 0; s.origin = r('useOrigin') & 255; s.frame = 0; s.timer = -1

    def step(s, out):
        if s.moves:
            if s.suspended: s.delay(); return
            s.level = s.brightness(s.level)
            if s.level == 0: s.delay(); return
            s.tick(s.axis)
        if not s.sheet or s.frame < 0 or not s.moves: return      # (one that doesn't move is drawn with the identity: at the eye, unseen)
        frames = s.sheet['frames']; f = frames[s.frame]; s.timer += 1
        if s.timer >= f[0]:      # SUG_drawSprite: the next frame, the loop frame after the last, hidden for good when that is negative
            s.frame += 1
            if s.frame >= len(frames):
                s.frame = s.sheet['loop']
                if s.frame < 0: s.frame = -8; return
            s.timer -= f[0]; f = frames[s.frame]
        dur, u0, u1, v0, v1, w, h, attr, shade, row, ox, oy = f
        xs = [-(w * 4 // 2)]; xs.append(w * 4 + xs[0] - 1); ys = [-(h * 4 // 2)]; ys.append(h * 4 + ys[0] - 1)
        x = [xs[s.flip[0]], xs[s.flip[0] ^ 1]]; y = [ys[s.flip[1]], ys[s.flip[1] ^ 1]]
        if s.origin: x = [c - ox * 4 for c in x]; y = [c - oy * 4 for c in y]
        p = [apply(s.m, c) for c in ((x[0], y[0], 0), (x[1], y[0], 0), (x[0], y[1], 0), (x[1], y[1], 0))]
        sh = s.sheet; mode = sh['mode'] & 3; col = (shade * s.level // 256,) * 3
        look = (sh['x'] & (-64 << mode) & 0x3C0, sh['y'] & 0x100, mode, sh['clutX'] & 0x3F0, sh['clutY'] + row)
        quad(out, p, ((u0, v0), (u1, v0), (u0, v1), (u1, v1)), (col,) * 4, look, (attr & 3) if attr >= 0 else None, 0, tuple(s.m[i][3] for i in range(3)))


class ModelFx(Fx):
    """EFFECT_MODEL: a model of the effect's PAK, in a scene slot of its own, with the effect's matrix for its root"""
    name = 'model'
    def __init__(s, regs, parent, host):
        Fx.__init__(s, regs, parent); r = lambda n: regs[REG[n]]; ident = r('id'); scene = host.scene; s.scene = scene
        s.slot = scene.free_slot(); s.vram_slot = r('vramEnt') + 16 * host.side if r('vramEnt') else 0      # the table's row of the script's side
        data = chunk(host.pak, 0, ident) if host.pak else None
        s.model = Model(data, ident, s.vram_slot, scene.vram, chunk(host.pak, 5, ident)) if data else None
        s.shown = -1; s.axis = r('flags') & 255; s.level = s.last = s16(r('brightness')); s.bank = host.a2
        if not s.model: return
        scene.models[s.slot] = s.model; s.model.owner = s; clip = chunk(host.pak, 1, ident if ident > 1000 else r('anim'))
        if s16(r('anim')) >= 0 and clip: s.model.add_clip(0, clip); s.model.pose_first(0); s.model.start(0, (r('allBones') & 1) ^ 1)
        if s.vram_slot:      # the model's 16 palettes, kept to shade them by the effect's brightness (sug_model_effect.c:85)
            s.rect = (0x30 + ((s.vram_slot & 15) << 6), (0x70 if s.bank else 0xF0) + ((s.vram_slot >> 4) << 8), 16, 16)
            s.clut = scene.vram.store(*s.rect)
            if s.level != 0xFF: s.shade()

    def shade(s):
        """SUG_uploadShadedClut: every colour but 0 at LEVEL of 255, its mask bit set"""
        out = []
        for c in s.clut:
            if c: c = 0x8000 | (c & 0x8000) | sum(min(31, (c >> sh & 31) * s.level // 255) << sh for sh in (0, 5, 10))
            out.append(c)
        s.scene.vram.load(*s.rect, out)

    def step(s, out):
        if not s.model: return
        if s.suspended: s.delay(); s.shown = -1; return
        if s.vram_slot:
            s.level = s.brightness(s.level)
            if s.level != s.last: s.last = s.level; s.shade()
            if s.level == 0: s.shown = -1; return
        s.shown = 3

    def bone(s, n): return s.model.matrices(s.m)[n]


class Streaks(Fx):
    name = 'streaks'
    def __init__(s, regs, parent, host):
        Fx.__init__(s, regs, parent); r = lambda n: s16(regs[REG[n]]); rnd = lambda: host.scene.rng.randrange(0x8000)
        s.count = r('streaks'); s.frames = r('frames') or 1; s.frame = 0; s.z_off = r('zOff'); s.axis = regs[REG['flags']] & 1; s.swirl = regs[REG['flags']] & 2
        s.rgb = [regs[REG[c + '0']] & 255 for c in 'rgb']; end = [regs[REG[c + '1']] & 255 for c in 'rgb']; s.end = end
        s.drgb = [cdiv(e - c, s.frames) for c, e in zip(s.rgb, end)]; s.way = -1 if r('reverse') else 1; s.kind = r('kind')
        s.blend = 1 if r('semiTrans') else None      # (a line has no page of its own: the mode is whatever was set last; additive is assumed)
        length, end_len, spread_x, spread_y, spin, pattern = (r(n) for n in ('length', 'endLen', 'spreadX', 'spreadY', 'spin', 'pattern'))
        s.step_len = cdiv((end_len - length) * 8, s.frames) if end_len else 0; s.parts = []
        for i in range(s.count):
            x = Xform(s); speed = rnd() % (r('speedRng') or 1) + 1; spread_y = spread_y or 1; spread_x = spread_x or 1; up = 0
            if pattern < 3: x.rot = [rnd() % spread_y - spread_y // 2, rnd() % spread_x - spread_x // 2, 0]
            if spin:
                which = pattern % 3; x.rot[2] = cdiv(i << 12, s.count) if which == 0 else rnd() % 4096; up = spin if which < 2 else rnd() % spin
            angle = rnd() & 0xFFF; turn = rnd() & 0x1FF
            s.parts.append([x, length * 8, speed, speed * s.frames, angle, -turn if i & 1 else turn, up])

    def step(s, out):
        if s.suspended: s.delay(); return
        s.tick(s.axis); limit = cdiv(s.period + s.frames - 1, s.frames) * s.frames      # the period, to whole turns of the particles
        for i, part in enumerate(s.parts):
            x, length, speed, far, angle, turn, up = part; frame = s.frame + i
            if frame < limit:      # a particle is a turn under the effect and a point on its own z, the line running on from the point
                frame %= s.frames; x.update(0); z = (far - speed * frame if s.way < 0 else speed * frame) + s.z_off
                n = cdiv((length + s.step_len * frame) * s.way, 16 if s.swirl else 8)
                if s.swirl:
                    dx = s16(cdiv(n * rsin(angle), 4096)); dz = s16(cdiv(n * rcos(angle), 4096)); a = apply(x.m, (dx, up, z + dz)); b = apply(x.m, (0, up, z))
                else: a = apply(x.m, (0, up, z)); b = apply(x.m, (0, up, z + n))
                c = tuple((s.rgb[k] + s.drgb[k] * frame) & 255 for k in range(3)) if s.kind == 0 else tuple(s.rgb)
                out.append(('L', (a, b), None, (c, c if s.kind == 0 else tuple(s.end)), None, s.blend, 0, None))
            if s.swirl: part[4] += turn
        s.frame += 1


class Trail(Fx):
    """EFFECT_TRAIL: the last COUNT places of two points beside the effect, joined into a ribbon. The places are kept as they were in the
    view when recorded, so a ribbon does not follow the camera"""
    name = 'trail'
    def __init__(s, regs, parent, host):
        Fx.__init__(s, regs, parent); r = lambda n: regs[REG[n]]
        s.count = r('count'); s.rows = s16(r('rows')) or 1; s.follow = r('variant') & 255; s.color_mode = r('pulseMode') & 255; s.kind = r('primKind') & 255
        s.blend = (r('abr') & 3) if r('semiTrans') & 255 else None; s.level = s16(r('brightness')); s.primed = 0
        s.edges = [Xform(s, (s16(r('edgeX0')), 0, 0)), Xform(s, (s16(r('edgeX1')), 0, 0))]
        n = (s.count + 1) * s.rows; s.hist = [[[0, 0, 0] for _ in range(n)] for _ in range(2)]; s.head = [0, 0]; s.newest = [n - 1, n - 1]
        s.last = [[0, 0, 0], [0, 0, 0]]; s.was = [(list(s.pos), list(s.rot)), (list(s.pos), list(s.rot))]
        c = [tuple(r(k + str(i)) & 255 for k in 'rgb') for i in range(4)]; s.cols = []
        for y in range(s.count):      # SUG_fillGradientColors: the four colours on every stretch, or blended along the ribbon
            if s.color_mode == 0: s.cols.append(c); continue
            mix = lambda a, b, w: tuple((a[k] * (s.count - w) + b[k] * w) // s.count for k in range(3))
            s.cols.append((mix(c[0], c[2], y), mix(c[1], c[3], y), mix(c[0], c[2], y + 1), mix(c[1], c[3], y + 1)))
        s.look, s.uv = page_of(regs, host.side) if s.kind in (12, 13) else (None, None)

    def back(s, i, n):
        if n == 0: return s.hist[i][s.newest[i]]
        return s.hist[i][(s.head[i] - n * s.rows) % len(s.hist[i])]

    def step(s, out):
        if s.suspended: s.delay(); return
        s.tick(0); s.level = s.brightness(s.level)
        if s.level == 0: return
        for i in range(2):
            s.edges[i].update(0); pos = s.edges[i].world(); moved = 1
            if s.follow == 1: moved = int(s.last[i] != pos)
            elif s.follow >= 2:
                if s.was[i] == (s.pos, s.rot):      # the effect itself stood still: the whole ribbon moves with the point
                    moved = 2
                    for h in s.hist[i]:
                        for a in range(3): h[a] -= s.last[i][a] - pos[a]
                s.was[i] = (list(s.pos), list(s.rot))
            if s.primed != 2:
                s.hist[i] = [list(pos) for _ in s.hist[i]]; s.last[i] = pos; s.primed += 1
            if moved == 1: s.hist[i][s.head[i]] = list(pos); s.newest[i] = s.head[i]; s.head[i] = (s.head[i] + 1) % len(s.hist[i])
            s.last[i] = pos
        uv = None
        if s.uv: u, v, w, h = s.uv; uv = ((u, v), (u + w, v), (u, v + h), (u + w, v + h))
        for n in range(s.count):
            c = [tuple(k * s.level // 256 for k in col) for col in s.cols[n]]
            if s.kind == 1: out.append(('L', (s.back(0, n), s.back(0, n + 1)), None, (c[0], c[0]), None, s.blend, 0, None))
            elif s.kind in (9, 12, 13):
                quad(out, (s.back(0, n), s.back(1, n), s.back(0, n + 1), s.back(1, n + 1)), uv, c if s.kind != 12 else (c[0],) * 4, s.look, s.blend)


class FadeRect:
    """EFFECT_FADE_RECT: a rectangle over the screen whose colour steps from one to another (and back, for modes 1 and 3)"""
    name = 'fadeRect'
    def __init__(s, regs, parent, host):
        r = lambda n: regs[REG[n]]
        s.rect = tuple(s16(r(n)) for n in ('rectX', 'rectY', 'rectW', 'rectH')); s.a = [r(c + '0') & 255 for c in 'rgb']; s.b = [r(c + '1') & 255 for c in 'rgb']
        s.now = list(s.a); s.step_by = s16(r('rate')); s.mode = r('variant') & 255; s.blend = r('abr') & 3; s.visible = 1 if s.mode < 2 or s.mode == 3 else 0

    def toward(s, goal):
        """stepColorToward: a channel counts as there only when it starts the tick there or overshoots"""
        done = 0
        for k in range(3):
            v = s.now[k]
            if v < goal[k]:
                v += s.step_by
                if v > goal[k]: v = goal[k]; done += 1
            elif v > goal[k]:
                v -= s.step_by
                if v < goal[k]: v = goal[k]; done += 1
            else: done += 1
            s.now[k] = v & 255
        return done == 3

    def step(s, out):
        if not s.visible: return
        there = back = False
        if s.visible == 1: there = s.toward(s.b)
        else:
            back = s.toward(s.a)
            if back and s.mode == 3: s.visible = 1
        if any(s.now): out.append(('R', s.rect, None, tuple(s.now), None, s.blend, 0, None))
        if there and s.mode in (1, 3): s.visible = 2


class ScrollTex:
    """EFFECT_SCROLL_TEXTURE: a rectangle of video memory rolled sideways or up and down, a step every PERIOD ticks"""
    name = 'scrollTex'
    def __init__(s, regs, parent, host):
        r = lambda n: regs[REG[n]]; depth = r('texDepth'); s.vram = host.scene.vram
        s.x, s.y, s.w, s.h = r('texX'), r('texY') + host.side * 256, cdiv(r('texW'), 4 - depth * 2), r('texH')
        s.mode = r('variant'); s.speed = s16(r('rate')); s.period = s.timer = s.mode // 2 * 2

    def step(s, out):
        if not s.speed or s.w <= 0 or s.h <= 0: return
        s.timer += 1
        if s.timer < s.period: return
        s.timer = 0; rows = [s.vram.store(s.x, s.y + n, s.w, 1) for n in range(s.h)]
        if s.mode & 1: k = s.speed = s.speed - cdiv(s.speed, s.h) * s.h; rows = rows[-k:] + rows[:-k] if k else rows
        else: k = s.speed = s.speed - cdiv(s.speed, s.w) * s.w; rows = [row[-k:] + row[:-k] for row in rows] if k else rows
        s.vram.load(s.x, s.y, s.w, s.h, [v for row in rows for v in row])


class Unmade:
    """a kind the viewer does not draw (10 sphere, 3 light motion): the scene says so on the sheet"""
    def __init__(s, regs, parent, host): pass
    def step(s, out): pass


KINDS = {0: FadeRect, 1: ScrollTex, 12: Trail, 13: Ring, 14: Plain, 15: ModelFx, 16: Sprite, 17: Streaks}
