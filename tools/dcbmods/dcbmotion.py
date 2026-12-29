"""Digital Card Battle's effect object: the transform an effect hangs from its parent with and the motion law that moves it a tick, ported line
for line from dcb_decomp src/main/model/effect_object.c (tickEffectMotion, restartEffectMotion, initEffectObject, tickEffectStartDelay,
updateEffectBrightness) and src/main/gfx/transform.c (updateTransformMatrix, constrainRotationAxis). dcbfx.py's state() is the closed form of
a few modes for the converters; this is the whole law, stepped, with the states and flags a script can read back.

Matrices are 3x4 in the view's space: the game builds every effect inside its parent's matrix, and the chain starts at the view matrix."""
import math
from dcbanim import TURN, rot_xyz, affine, apply
from dcbvm import REG, cdiv, s16

VEC = lambda regs, name: [regs[REG[name + '.x']], regs[REG[name + '.y']], regs[REG[name + '.z']]]
STILL = (0, 47, 48, 49, 56, 69, 82, 90)      # modes that stay at their start (6 too, and it never leaves state -1)
PATHS = {1: 'line', 2: 'arc', 3: 'wavex', 4: 'wavey', 5: 'tilt', 7: 'tilt2', 8: 'shake', 89: 'shake'}
for first, kind in ((11, 'line'), (14, 'arc'), (17, 'wavex'), (20, 'wavey'), (23, 'tilt'), (26, 'tilt2')):
    for m in range(first, first + 3): PATHS[m] = kind; PATHS[m + 18] = kind      # 11-28 end at the target, 29-46 at the period
for n, kind in enumerate(('line', 'arc', 'wavex', 'wavey', 'tilt', 'tilt2')):
    for base in (50, 57, 63, 70, 76, 83): PATHS[base + n] = kind


def rsin(a): return int(round(4096 * math.sin(a * TURN)))
def rcos(a): return int(round(4096 * math.cos(a * TURN)))


class Xform:
    """Transform: a place, a turn and a size under a parent (anything with a 3x4 .m), None for the view's own space"""
    def __init__(s, parent, pos=(0, 0, 0), rot=(0, 0, 0)):
        s.parent = parent; s.pos = list(pos); s.rot = list(rot); s.size = [4096, 4096, 4096]; s.m = [[1.0, 0, 0, 0], [0, 1.0, 0, 0], [0, 0, 1.0, 0]]

    def update(s, axis=0):
        """updateTransformMatrix: AXIS 1, 2, 3 keep only the turn about z, y, x and drop the parent's turn (what faces the camera), 4 drops
        every turn and the size"""
        P = s.parent.m if s.parent is not None else None
        R = rot_xyz(s.rot)
        if P: R = [[P[i][0] * R[0][j] + P[i][1] * R[1][j] + P[i][2] * R[2][j] for j in range(3)] for i in range(3)]
        if axis:
            if axis == 4: R = rot_xyz((0, 0, 0))
            else:
                s.rot = [s.rot[0] if axis == 3 else 0, s.rot[1] if axis == 2 else 0, s.rot[2] if axis == 1 else 0]; R = rot_xyz(s.rot)
        t = apply(P, s.pos) if P else list(s.pos)
        sized = s.size[0] != 4096 or s.size[1] != s.size[0] or s.size[2] != s.size[1]
        s.m = affine(R, t, s.size if sized and (axis != 4 or not P) else None)

    def world(s): return [int(s.m[i][3]) for i in range(3)]      # getTransformWorldPos (the view's space, in fact)


class Fx(Xform):
    """EffectObject. Made from the script's registers (SUG_setEffectParams); PARENT is found by the scene (SUG_initEffectFromParams)"""
    def __init__(s, regs, parent):
        Xform.__init__(s, parent); s.target_x = Xform(parent); s.level = 0; s.fade_state = 0; s.set(regs, parent)

    def set(s, regs, parent):
        r = lambda n: regs[REG[n]]
        s.parent = s.target_x.parent = parent
        s.p0 = VEC(regs, 'pos'); s.p2 = VEC(regs, 'pos2'); s.r0 = VEC(regs, 'rot'); s.dr = VEC(regs, 'rot2'); s.ddr = VEC(regs, 'rotAcc')
        s.s0 = VEC(regs, 'scale'); s.sT = VEC(regs, 'scale2'); s.ds = [s16(v) for v in VEC(regs, 'scStep')]
        s.p0, s.p2, s.r0, s.dr, s.ddr = ([s16(v) for v in x] for x in (s.p0, s.p2, s.r0, s.dr, s.ddr))
        s.move_speed, s.move_accel, s.period, s.wave_freq, s.wave_phase, s.wave_amp, s.hit_radius, s.mode, s.speed = (
            s16(r(n)) for n in ('moveSpeed', 'moveAccel', 'period', 'waveF', 'wavePh', 'waveAmp', 'hitR', 'mode', 'speed'))
        s.fade_mode = r('fadeMode') & 255; s.target = r('target'); s.source = r('source')
        s.init()

    def init(s):
        """initEffectObject"""
        s.pos = list(s.p0); s.rot = list(s.r0); s.size = [4096, 4096, 4096]; s.target_x.pos = list(s.p2); s.target_x.rot = [0, 0, 0]
        for row in s.m: row[3] = 0.0      # (the matrix stays as it was; only its translation is cleared)
        s.size = list(s.s0); s.restart(); s.dir = direction(s.p0, s.p2); s.fx_level = 0; s.fade_state = 0

    def restart(s):
        """restartEffectMotion"""
        s.suspended = s.mode >= 91; s.state = -1; s.done = [0, 0, 0]; s.cnt = 0; s.flag = 0; s.t = 0; s.t2 = 0
        if s.mode not in (0, 90):
            s.size = list(s.s0); s.rot = list(s.r0); s.pos = list(s.p0); s.dir = direction(s.p0, s.p2)
        else: s.s0 = list(s.size); s.r0 = list(s.rot); s.p0 = list(s.pos)

    def halt(s):
        """the tail shared by the modes that stop for good: the size and the turn stay as they are"""
        s.mode = 0; s.restart(); s.sT = list(s.size); s.dr = [0, 0, 0]; s.ddr = [0, 0, 0]

    def path(s):
        mode, t = s.mode, s.t; kind = PATHS.get(mode)
        if mode in STILL or mode == 6:
            if mode == 6: s.state = -1
            s.pos = list(s.p0); return
        if kind is None: return
        if kind == 'shake':
            sp = s.move_speed or 1; s.pos = [s.p0[a] + sp // 2 - RNG.randrange(0x8000) % sp for a in range(3)]; return
        dist = s.move_speed * t + (s.move_accel * s.t2 * s.t2 if kind != 'tilt2' else 0)
        s.pos = [s.p0[a] + (dist * s.dir[a] >> 12) for a in range(3)]
        if kind == 'arc': s.pos[1] += -s.move_speed * t + cdiv(s.move_speed * t * t, 56)
        elif kind in ('wavex', 'wavey'):
            s.pos[0 if kind == 'wavex' else 1] += s.wave_amp * rsin((s.wave_phase + s.move_speed * t) * s.wave_freq) >> 10
        elif kind in ('tilt', 'tilt2'):
            h = -s.move_speed * t + cdiv((s.move_speed if kind == 'tilt' else s.move_accel) * t * t, 56)
            s.pos[0] -= h * rsin(s.r0[2]) >> 12; s.pos[1] += h * rcos(s.r0[2]) >> 12

    def tick(s, axis=0):
        """tickEffectMotion"""
        moving = s.mode < 90
        if s.mode != 10 and moving:
            for a in range(3):
                if s.size[a] != s.sT[a]:
                    s.size[a] = s.ds[a] * s.t + s.s0[a]
                    if (s.size[a] >= s.sT[a]) if s.ds[a] >= 0 else (s.size[a] <= s.sT[a]): s.size[a] = s.sT[a]; s.done[a] = 1
                else: s.done[a] = 1
            s.rot = [s16(s.r0[a] + s.dr[a] * s.t + cdiv(s.ddr[a] * s.t2 * s.t2, 64)) for a in range(3)]
        prev = s.world(); s.path()
        if s.state != -1 and s.mode != 0 and s.mode < 90:
            s.update(axis); s.target_x.update(0)
            hit = hits(prev, s.world(), s.target_x.world(), s.hit_radius)
            if hit == 1:
                m = s.mode
                if 11 <= m <= 28:
                    if (m - 11) % 3 == 0: s.mode = 0; s.restart()                       # stops where it is
                    elif (m - 11) % 3 == 1: s.pos = list(s.p2); s.p0 = list(s.p2); s.halt()      # stops on the target
                    else: s.restart()                                                    # starts over
                elif 50 <= m <= 55: s.suspended = True
                elif 76 <= m <= 81 or 63 <= m <= 68:
                    if m >= 76: s.mode = 0; s.pos = list(s.p2); s.p0 = list(s.p2)
                    s.fade_mode = 2; s.speed = -abs(s.speed)
                s.state = 1
            elif hit == -1: s.state = 2
        if s.mode < 90 and s.mode != 0 and s.state == -1: s.state = 0
        if s.flag and s.mode in (31, 34, 37, 40, 43, 46, 49): s.restart()
        if s.mode < 90:
            s.t += 1; s.t2 += 1
            if s.period and not s.flag:
                over = s.period < s.cnt; s.cnt += 1
                if over:
                    s.cnt = s.period; m = s.mode
                    if m in (29, 32, 35, 38, 41, 44, 47): s.mode = 0; s.restart()
                    elif m in (30, 33, 36, 39, 42, 45, 48): s.halt()
                    elif m in (31, 34, 37, 40, 43, 46, 49): s.restart()
                    elif 56 <= m <= 62: s.suspended = True
                    elif 82 <= m <= 89 or 69 <= m <= 75:
                        if m >= 82: s.halt()
                        s.fade_mode = 2; s.speed = -abs(s.speed)
                    s.flag = 1
        s.update(axis)

    def delay(s):
        """tickEffectStartDelay: modes from 91 wait wavePhase ticks, then run as the mode less 100"""
        if s.mode >= 91:
            if s.wave_phase > s.t: s.t += 1; return
            s.t = 0; s.suspended = False; s.mode -= 100

    def brightness(s, level):
        """updateEffectBrightness -> this tick's 0-256"""
        f = s.fade_mode
        if f == 1: level = cdiv(s.size[0], 16) if s.size[0] <= 0x1000 else 0x100 - cdiv(s.size[0] - 0x1000, 16)
        elif f == 2: level += s.speed
        elif f in (3, 4):
            if s.fade_state == 0:
                level += s.speed
                if level > 0x100: level = 0x100; s.fade_state = 1
            elif s.fade_state == 1:
                level -= s.speed
                if level < 0: level = 0; s.fade_state = 2 if f == 3 else 0
        elif f == 5:
            s.fade_state = s.fade_state + s.speed & 255
            level = s.fade_state + 0x80 if s.fade_state < 128 else 0xFF - (s.fade_state & 0x7F)
        level = max(0, min(0x100, level))
        if s.mode == 10: return s.fx_level
        s.fx_level = level; return level


import random
RNG = random.Random(7)      # the game's rand(), which nothing here can know the state of


def direction(a, b):
    """getDirectionVector: the unit vector (4096) from A to B"""
    d = [b[i] - a[i] for i in range(3)]; n = math.sqrt(sum(c * c for c in d))
    return [int(c * 4096 / n) for c in d] if n else [0, 0, 0]


def hits(prev, cur, target, radius):
    """checkEffectHitTarget: 1 when the step from PREV to CUR passes within RADIUS of TARGET, -1 when it passes it farther off, 0 else"""
    d = [cur[i] - prev[i] for i in range(3)]
    to_end = sum((cur[i] - target[i]) * d[i] for i in range(3)) >> 12; to_start = sum((prev[i] - target[i]) * d[i] for i in range(3)) >> 12
    if not ((to_end <= 0 <= to_start) or (to_start <= 0 <= to_end)): return 0
    n = math.sqrt(sum(c * c for c in d))
    if n:
        along = sum(d[i] / n * (target[i] - prev[i]) for i in range(3)); near = [prev[i] + along * d[i] / n for i in range(3)]
    else: near = prev
    return 1 if math.sqrt(sum((target[i] - near[i]) ** 2 for i in range(3))) < radius else -1
