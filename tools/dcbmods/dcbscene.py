"""A Digital Card Battle attack as the battle plays it, a tick at a time, for dcbview.py: the two Digimon where the battle stands them, the
attacker's effect script and then the script of the one that is hit, the camera of every tick and the primitives the game would draw.

From dcb_decomp src/sugseg/battle/sug_battle.c (SUG_placeBattleModels, SUG_playAttackTurn, SUG_playBattleExchange: the attacker's script runs to
its end with the attacker alone on screen, then the other script with the one that is hit alone), src/sugseg/effect/sug_effect_script.c (the
commands) and src/main/model/camera.c (runSceneCameraTask). The Digimon that is hit is not known here: the attacker's own model stands in for it."""
import math, random, struct
import dcbkinds, dcbvm
from dcbanim import Model, Vram, affine, apply, chunk, compose, rot_xyz
from dcbmotion import Fx, Xform
from dcbvm import REG, STATE, FLAG, cdiv, s16

PLACE = 750          # SUG_placeBattleModels: the turn's Digimon at z 750 facing -z, the other at -750 turned half a turn
EVENTS = {(10, 0): 'rootGet', (10, 1): 'rootSet', (10, 2): 'scrCopyOn', (10, 3): 'scrCopyOff', (10, 4): 'bgOff', (10, 5): 'bgOn', (11, 3): 'sound',
          (11, 7): 'stopVoice', (11, 18): 'scrCopyMode', (11, 19): 'shadeClut', (12, 3): 'soundVoice', (10, 10): 'scrCopy'}
UNDRAWN = ('rootSet', 'scrCopyOn', 'scrCopyMode', 'scrCopy', 'shadeClut', 'bgOff')      # commands that change the picture and are not reproduced
MOTION = [REG[n] for n in ('moveSpeed', 'moveAccel', 'hitR', 'period', 'fadeMode', 'speed', 'wavePh', 'waveAmp', 'waveF', 'mode')]


class Bone:
    """a bone of a model as an effect's parent: its matrix in the view, as of this tick"""
    def __init__(s, scene, slot, n): s.scene, s.slot, s.n = scene, slot, n
    m = property(lambda s: s.scene.bones(s.slot)[s.n])


class Host:
    """one effect script with its slots (EffectScript and EffectSlots): SIDE is the model it plays on, A2 what SUG_playAttackTurn hands it"""
    def __init__(s, scene, code, side, a2, name):
        s.scene, s.side, s.a2, s.name = scene, side, a2, name; s.slots = {}; s.active = set(); s.pak = None; s.kinds = {}
        m = scene.models[side]; s.xform = Xform(scene.view, (0, 0, m.pos[2]), (0, m.rot[1], 0))      # sug_effect_script.c:1187
        s.models = (side, side ^ 1); s.runner = dcbvm.Runner(code, s, scene.rng)

    def parent(s, regs):
        """SUG_initEffectFromParams: the script's own space, another effect, a bone of a model effect, or a bone of a Digimon"""
        target, source = regs[REG['target']], regs[REG['source']]
        if target < 0: return s.xform
        if source == -1: return s.slots.get(target) or s.xform
        if source < -1: return Bone(s.scene, ('fx', s.slots[-source - 2]), target)
        return Bone(s.scene, s.models[source & 1], target)

    def give(s, fx, regs, live):
        """SUG_getEffectParams"""
        if not isinstance(fx, Fx): return
        for n, v in (('pos', fx.pos if live else fx.p0), ('rot', fx.rot if live else fx.r0), ('scale', fx.size if live else fx.s0), ('pos2', fx.p2),
                     ('rot2', fx.dr), ('rotAcc', fx.ddr), ('scale2', fx.sT), ('scStep', fx.ds)):
            for a, c in zip('xyz', v): regs[REG[n + '.' + a]] = int(c)
        for i, v in zip(MOTION, (fx.move_speed, fx.move_accel, fx.hit_radius, fx.period, fx.fade_mode, fx.speed, fx.wave_phase, fx.wave_amp, fx.wave_freq, fx.mode)):
            regs[i] = v
        regs[REG['source']] = fx.source; regs[REG['target']] = fx.target

    def event(s, runner, op, arg, ps):
        regs = runner.regs; scene = s.scene; p = [s16(v) for v in ps]; name = EVENTS.get((op, arg))
        model = lambda: scene.models[s.models[regs[REG['source']] & 1]]
        if name:
            scene.log(s, name, p)
            if name in UNDRAWN: scene.missing.add(name)
        elif (op, arg) == (10, 6):      # uploadTim: the PAK's TIM texAnimId to texX, texY and clutX, clutY of the script's side
            tim = s.pak and chunk(s.pak, 5, regs[REG['texAnimId']])
            if tim: scene.vram.tims(tim, pixel=(regs[REG['texX']], regs[REG['texY']] + s.side * 256), clut=(regs[REG['clutX']], regs[REG['clutY']] + s.side * 256))
            else: scene.missing.add('TIM %d (not in the PAK)' % regs[REG['texAnimId']])
        elif (op, arg) == (10, 7): model().pause()
        elif (op, arg) == (10, 8): model().resume()
        elif (op, arg) == (10, 9):
            regs[REG['rot.y']] = -angle(regs[REG['pos.x']] - regs[REG['pos2.x']], regs[REG['pos2.z']] - regs[REG['pos.z']])
        elif (op, arg) == (11, 0):
            tim = s.pak and p[0] >= 0 and chunk(s.pak, 5, p[0])
            if tim: scene.vram.tims(tim)
            elif p[0] >= 0: scene.missing.add('TIM %d (not in the PAK)' % p[0])
        elif (op, arg) == (11, 1): model().pose_first(p[0]); scene.log(s, 'animPose', p)
        elif (op, arg) == (11, 2):
            slot = s.models[regs[REG['source']] & 1]; clip = 5 if p[0] == 4 and scene.dies else p[0]      # (a Digimon out of HP plays 5 for 4)
            scene.models[slot].start(clip); scene.log(s, 'playAnim', [clip, 'model', slot])
        elif (op, arg) in ((11, 5), (11, 15)): s.give(s.slots.get(p[0]), regs, arg == 15)
        elif (op, arg) == (11, 6):
            fx = s.slots.get(p[0])
            if isinstance(fx, Fx): fx.set(regs, s.parent(regs))
            scene.log(s, 'startFx', p)
        elif (op, arg) == (11, 8):
            if p[0] in s.slots: s.active.add(p[0])
            scene.log(s, 'fxOn', [p[0], s.kinds.get(p[0])])
        elif (op, arg) == (11, 9): s.active.discard(p[0]); scene.log(s, 'fxOff', [p[0], s.kinds.get(p[0])])
        elif (op, arg) == (11, 13):
            fx = s.slots.get(p[0])
            if isinstance(fx, Fx):
                for a, c in zip('xyz', fx.world()): regs[REG['pos.' + a]] = c
        elif (op, arg) == (11, 14): scene.camera_event(p[0], regs)
        elif (op, arg) == (11, 16): s.pak = scene.disc('E', str(p[0])); scene.log(s, 'loadPak', p)
        elif (op, arg) == (11, 17): s.detach(p[0], regs)
        elif (op, arg) == (12, 0):
            kind = dcbkinds.KINDS.get(p[1], dcbkinds.Unmade); s.kinds[p[0]] = getattr(kind, 'name', 'kind %d' % p[1])
            if kind is dcbkinds.Unmade: scene.missing.add({10: 'sphere', 3: 'lightMotion'}.get(p[1], 'kind %d' % p[1]))
            s.slots[p[0]] = kind(regs, s.parent(regs), s); s.active.discard(p[0])
        elif (op, arg) == (12, 5):
            if isinstance(s.slots.get(p[0]), Fx): s.slots[p[0]].mode = p[1]
        elif (op, arg) == (12, 4): regs[1] = angle(p[0], p[1])
        elif (op, arg) == (12, 1): regs[1] = cdiv(int(round(4096 * math.sin(p[1] * math.tau / 4096))) * p[0], 4096)
        elif (op, arg) == (12, 2): regs[1] = cdiv(int(round(4096 * math.cos(p[1] * math.tau / 4096))) * p[0], 4096)
        elif (op, arg) == (13, 0): scene.load_sprite(s, p[0], (p[1] & 15) << 6, ((p[1] & 16) << 4) + (p[2] << 7) + s.side * 256)

    def detach(s, slot, regs):
        """SUG_detachEffectToWorld: the effect's live place, turn and size back in the registers, its place and its target taken through what
        it hung from into the script's own space, and the effect started again there"""
        fx = s.slots.get(slot)
        if not isinstance(fx, Fx): return
        s.give(fx, regs, True); view = s.scene.view.m; inv = inverse(s.xform.m); par = fx.parent
        if par is not None and par is not s.xform:
            for n in ('pos', 'pos2'):
                v = apply(inv, apply(par.m, [regs[REG[n + '.' + a]] for a in 'xyz']))
                for a, c in zip('xyz', v): regs[REG[n + '.' + a]] = int(c)
        regs[REG['target']] = -1; fx.set(regs, s.xform); s.scene.log(s, 'detach', [slot])

    def tick(s):
        """SUG_tickEffectScript -> (still running, this tick's primitives)"""
        s.xform.update(0); out = []; regs = s.runner.regs
        on = s.runner.tick()
        for i in sorted(s.active):
            fx = s.slots[i]; fx.step(out)
            if isinstance(fx, Fx) and i < 150: regs[STATE + i] = fx.state; regs[FLAG + i] = fx.flag
        return on, out


def angle(y, x):
    """computeVectorAngle (src/main/system/angle.c)"""
    return int(round(math.atan2(y, x) * 4096 / math.tau)) if x or y else 0


def inverse(M):
    """of a 3x4 that turns and moves (a size of its own would not survive)"""
    return [[M[0][i], M[1][i], M[2][i], -sum(M[k][i] * M[k][3] for k in range(3))] for i in range(3)]


class View:
    m = [[1.0, 0, 0, 0], [0, 1.0, 0, 0], [0, 0, 1.0, 0]]


class Scene:
    """DISC(drive, name) -> the entry's bytes. The attacker is model 0 at +750, the one that is hit model 1 at -750"""
    def __init__(s, disc, dcb, attack_script, impact_script, dies=False):
        s.disc = disc; s.vram = Vram(); s.rng = random.Random(1); s.view = View(); s.missing = set(); s.events = []; s.sprites = {}; s.dies = dies
        s.fpak = disc('F', dcb); ident = int(dcb); s.models = {}; s.state = {0: 1, 1: -1}; s.now = ('', 0); s._bones = {}
        for slot in (0, 1):
            m = Model(chunk(s.fpak, 0, ident), ident, (slot >> 1) + (slot & 1) * 16 + 5, s.vram, chunk(s.fpak, 5, ident))
            for clip in range(8):
                raw = chunk(s.fpak, 1, clip)
                if raw: m.add_clip(clip, raw)
            m.pos = [0, 0, PLACE if slot == 0 else -PLACE]; m.rot = [0, 0 if slot == 0 else 0x800, 0]; m.pose_first(0); s.models[slot] = m
        s.target = 0; s.faced = 0
        # both scripts are made (and do their loading) before the attacker's is let go: SUG_playAttackTurn spawns the next one first
        s.hosts = [Host(s, chunk(s.fpak, 2, n), side, side, name) for n, side, name in ((attack_script, 0, 'A'), (impact_script, 1, 'B')) if n is not None]
        for h in s.hosts: s.now = (h.name, -1); s.hosts_now = h; h.runner.start()

    def log(s, host, name, args): s.events.append((s.now[0], s.now[1], name, list(args)))

    def free_slot(s): return next(n for n in range(2, 23) if n not in s.models)

    def load_sprite(s, host, ident, x, y):
        """SUG_loadSprite: the sheet (chunk 3) and its TIM, moved to the script's page"""
        data = chunk(host.pak, 3, ident) if host.pak else None
        if not data: s.missing.add('sprite %d (not in the PAK)' % ident); return
        x -= 0x140; tim = chunk(host.pak, 5, ident)
        if tim: s.vram.tims(tim, x, y)
        count, loop, _, mode, cx, cy, sx, sy = struct.unpack_from('<ibBHHHHH', data, 0x14); frames = []
        for n in range(count):
            f = list(struct.unpack_from('<i4B2hh2B2x2b', data, 0x24 + 20 * n)); f[3] = f[3] + y & 255; f[4] = f[4] + y & 255; frames.append(f)
        s.sprites[ident, host.side] = dict(frames=frames, loop=loop, mode=mode, x=sx + x, y=sy + y, clutX=cx + x, clutY=cy + y)

    def bones(s, slot):
        """the bones' matrices in the view, this tick: a Digimon's (by scene slot) or a model effect's (('fx', effect))"""
        if slot not in s._bones:
            s._bones[slot] = slot[1].model.matrices(slot[1].m) if isinstance(slot, tuple) else s.models[slot].matrices(s.models[slot].root(s.view.m))
        return s._bones[slot]

    def camera_event(s, how, regs):
        """the script's camera command (sug_effect_script.c:585): 0 follow the script's Digimon, alone on screen; 1 follow a model effect; 2 let go"""
        s.log(None, 'camera', [how])
        if how == 2: s.target = -1; s.state[0] = s.state[1] = 1; s.missing.add('free camera (camera 2)')
        elif how == 1:
            fx = s.hosts_now.slots.get(regs[REG['source']])
            if getattr(fx, 'model', None): s.target = fx.slot; s.faced = s.hosts_now.models[0]
        elif how == 0:
            new = s.hosts_now.models[regs[REG['source']] & 1]; old = s.models.get(s.target) if s.target > 0 else None
            if old is not None and old.id > 1000:      # back from a model effect: the camera goes on from where that one had it
                src, dst = old.ch[old.nobj], s.models[new].ch[s.models[new].nobj]
                for i in range(9): dst[i][:] = [src[i][0], 0, 0, 0]
                owner = old.owner; dst[4][0] += int(owner.pos[1]) << 16; dst[5][0] += int(owner.pos[2]) << 16
            s.target = new; s.state[new] = 1; s.state[new ^ 1] = -1; s.faced = 0

    def look(s):
        """runSceneCameraTask's follow branch (camera.c:136-160): the view is R(-angles) * (p - eye), the eye being the followed model's
        camera entry in the model's own place and facing"""
        if s.target < 0 or s.target not in s.models: return
        m = s.models[s.target]; pos, rot = m.camera(); own = getattr(m, 'owner', None)
        place = [int(c) for c in own.pos] if own else m.pos; facing = (int(own.rot[1]) if own else m.rot[1])
        if m.id < 2000: sign = 1 if facing == 0 else -1; depth = place[2]
        else: f = s.models[s.faced]; facing = f.rot[1]; sign = 1 if facing == 0 else -1; depth = f.pos[2] + sign * place[2]
        R = rot_xyz((-rot[0], -rot[1] + facing, -rot[2])); k = [c / 4096.0 for c in m.scale]
        off = [-pos[0] * k[0] * sign, -pos[1] * k[1] - place[1], -pos[2] * k[2] * sign - depth]
        s.view.m = affine(R, [sum(R[i][j] * off[j] for j in range(3)) for i in range(3)]); s.eye = [-c for c in off]

    def frames(s):
        """every tick of the two scripts -> (script 'A' or 'B', tick, primitives, the view's 3x4, the scene slots shown)"""
        for host in s.hosts:
            s.hosts_now = host; side = host.side; t = 0
            s.models[side].start(0); s.state[side] = 1; s.state[side ^ 1] = -1; s.target = side      # SUG_playAttackTurn with switchModel
            while t < 3000:
                s.now = (host.name, t); s._bones = {}; s.look()
                for slot, m in s.models.items():      # runModelAnimationTask: the models that are shown
                    if (s.state.get(slot, 0) if slot < 2 else getattr(m.owner, 'shown', -1)) > 0: m.tick()
                on, out = host.tick(); shown = []
                for slot, m in s.models.items():      # renderSceneModels
                    fx = getattr(m, 'owner', None)
                    if fx is None and s.state[slot] == 1: root = m.root(s.view.m)
                    elif fx is not None and fx.shown == 3: fx.tick(fx.axis); root = fx.m; fx.shown = 2; s._bones.pop(('fx', fx), None)
                    else: continue
                    shown.append(slot); draw_model(m, m.matrices(root), out)
                yield host.name, t, out, s.view.m, shown
                t += 1
                if not on: break
            for fx in host.slots.values():      # SUG_freeEffectEntries: the script's model effects leave the scene
                if getattr(fx, 'model', None): s.models.pop(fx.slot, None)


def draw_model(m, mats, out):
    """a model's faces under its bones' matrices; a bone whose attribute is not 0 is left out (scene3d.c:106)"""
    for b, (verts, faces) in enumerate(m.bones):
        if m.attr[b] or not faces: continue
        M = mats[b]; pts = [apply(M, v) for v in verts]
        for vi, uv, look, blend, col in faces:
            c = (128, 128, 128) if look else col
            out.append(('T', (pts[vi[0]], pts[vi[1]], pts[vi[2]]), uv if look else None, (c, c, c), look, blend, 1, None))
