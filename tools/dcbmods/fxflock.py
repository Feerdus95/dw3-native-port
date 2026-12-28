"""Many sprites at once (a burst of sparks) for wg_fx, where a bone for each frame of each sprite would be hundreds: the sprites hung from one
thing share a mesh for a stretch of STEP ticks, each drawn in it where, as big and with the frame it has then, and the mesh shows for that
stretch only (as wg_fx.ribbons does DCB's trails)."""
import dcb2dw3 as D, fxsheet

MANY = 24       # the sprites an effect may have with bones of their own
STEP = 2        # ticks a mesh stays
HOLD = 31       # sprites in a mesh: its faces name their corners with a byte


def placed(shape, pos, rot, scale):
    """a sprite frame's shape (wg_fx.sprite_frame) moved as its bones would -> (verts, faces)"""
    bo, faces, _ = shape; m = D.mat_zyx(rot)
    at = lambda v: [int(round(max(-32000, min(32000, pos[i] + sum(m[i][j] * v[j] * scale[j] for j in range(3)))))) for i in range(3)]
    return [at(v) for v in bo[0]['verts']], faces


def frame_at(age, runs, again):
    """the sheet's frame AGE ticks in, None once it hides"""
    at = fxsheet.wrap(age, runs, again)
    return next((n for n in range(len(runs)) if sum(runs[:n]) <= at < sum(runs[:n + 1])), None)


def build(flocks, ticks, add, hung, glow, frame_of):
    """FLOCKS: {what they hang from (wg_fx.parent_of): [(the sprite's registers, its states a tick, its sheet's frames, the sheet's loop)]};
    ADD, HUNG, GLOW: wg_fx.build's own; FRAME_OF(frame) -> its shape"""
    for par, sprites in flocks.items():
        up = hung(par); live = [any(st[t][1] is not None for _, st, _, _ in sprites) for t in range(ticks + 1)]
        for t0 in range(0, ticks + 1, STEP):
            seen = []
            for r, states, frames, again in sprites:
                (pos, rot, scale), p, age = states[t0]; g = glow(r, age) if p else 0
                n = frame_at(age, [f[0] for f in frames], again) if g > 0 else None
                if n is not None: seen.append(placed(frame_of(frames[n]), pos, rot, [c * g / 4096 for c in scale]))
            for i in range(0, len(seen), HOLD):
                verts = []; faces = []
                for vs, fs in seen[i:i + HOLD]:
                    faces += [(dict(f, v=[len(verts) + x for x in f['v']]), pal) for f, pal in fs]; verts += vs
                add(up, [((0, 0, 0), (0, 0, 0), (4096, 4096, 4096) if t0 <= t < t0 + STEP and live[t] else (0, 0, 0)) for t in range(ticks + 1)], dict(verts=verts), faces)
