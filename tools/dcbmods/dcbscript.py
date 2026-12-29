"""A Flamedramon signature move's action script in DW3's signature flow, with Digital Card Battle's camera (dcbcamera.py).

The flow is flaming_rocket()'s: what it loads, the target hidden, the attacker's motion, the purple aura and the dark stage, then the move, the
target shown, the hit with DW3's own explosion, and ExVeemon's end. Its camera is DCB's for the clip. Events sit on a timeline in ticks from the start
of the motion (a DCB frame lasting dcbcamera.TICKS of them) and the script is that timeline with a wait between them."""
import struct
import dcbcamera as C

LOAD_FIRE = [3, 1, 2002, 3, 1, 5, 3, 1, 1009, 3, 1, 1020, 3, 1, 65, 4, 1, 55]      # sprite effects (aura, explosions) and the dark stage
LOAD_PHYS = [3, 1, 2002, 3, 1, 2, 3, 1, 1009, 3, 1, 1020, 4, 1, 55]                  # a physical attack's: DW3's hit (effect 2), no fire
AURA = [3, 0, 1020, 0, 0, -1]
DARK = [3, 0, 1009, 0, 0, 32767, 4, 0, 55, 1, 1, 10, 28, 0, 10, 89, 0]
FX_POS = [0, 0, 5700, 0, 2048, 0]       # where an effect model sits: the fighter's place, turned as the fighter is, so its own space is the fighter's
END = [2, 1, 0, 5, 0, 0, 0, 10, 91, 0, 2, 0, 0, 1, 4, 0, 0, 15, 15, 11, 60, 255]      # as ExVeemon's end


def tick(frame): return 10 + C.TICKS * frame      # the motion blends in for 10 ticks (flame_dcb.BLEND) before its first frame


def build(motion, cam_frames, show, hits, fire, fx=(), tol=220.0, flashes=(), sounds=(), cut=None, blast=5, tint=None, hit=15, over=()):
    """-> the script's halfwords. MOTION: the attack's motion; CAM_FRAMES: dcbcamera.frames(...) of its clip; SHOW: the DCB frame the target appears at;
    HITS: the frames it is hit at (the first starts its own reaction); FIRE: the hit is DW3's fire explosion, else its physical hit; FX: [(tick, effect model)];
    BLAST: with CUT, the sprite effect of its element over the hit (5 fire, 14 wind), None for a plain physical one; TINT: the flashes' (r, g, b),
    white without it, and a FLASHES row may end in its own (the port's fade command 2: patches, battle_script.c and white_flash.c); HIT: the ticks from CUT to the first hit. An FX row
    may end in a place of its own (x, y, z and turn, as FX_POS): the target's, for what plays over it (fximpact.PLACE). OVER: the hits (0 the
    first) whose sound plays over a timed one of SOUNDS that is still held (time -1: dcbattacks.heard)"""
    ev = {}                                      # tick -> ops
    def at(t, ops): ev.setdefault(t, []).extend(ops)
    cams, ks = C.script(cam_frames, tol)         # the camera's own ops carry their waits: split them back into (tick, op)
    i = 0; t = 0
    while i < len(cams):
        if cams[i] == 5:
            if cut is None or t + cams[i + 1] < cut: at(t, cams[i:i + 17])      # a move still under way at the cut would be left mid air
            i += 17
        else: t += cams[i + 1]; i += 2           # [11, n]
    last = t
    at(0, [2, 2, 4, 2, 0, 0, motion] + AURA)
    at(10, DARK)
    for tk, i, *place in fx: at(tk, [6, 0, i] + (place[0] if place else FX_POS))
    colour = lambda c: [7, 2, c[0] >> 3 | c[1] >> 3 << 5 | c[2] >> 3 << 10] if c else []
    for tk, n, *own in flashes: at(tk, colour(own[0] if own else tint) + [7, 0, n]); at(tk + n, [7, 1, 3 * n])      # a flash, out again more slowly
    for tk, (ident, time) in sounds: at(tk, [10, ident, time])
    if cut is not None:      # DW3's way to end a signature (its Terra Force): cut to the target, the attacker out of sight, hit it, stay on it
        at(cut, [2, 1, 4, 5, 0, 0, 5, 2, 2, 0])      # a sudden cut to the target: it shows and the attacker leaves in the same tick
        for n in range(hits):
            at(cut + hit + 20 * n, [1, 5 if n < hits - 1 else 0] + ([3, 0, blast, 0, 0, 32767] if blast else []) + [3, 0, 2, 0, 0, 32767, 10, 99, -1 if n in over else 0])
        h = cut + hit + 20 * (hits - 1)
        if blast: at(h + 20, [3, 0, blast, 10, 10, 32767, 10, 64 if blast == 5 else 99, 0])      # a second burst, fire's with its own sound
        end = h + 120
    else: at(tick(show), [2, 1, 4])
    for n, h in enumerate(hits if cut is None else ()):
        sprite = [3, 0, 65, 0, 0, 32767] if fire else [3, 0, 2, 0, 0, 32767]
        at(tick(h), ([1, 0] if n == 0 else []) + [10, 99, 0] + sprite)
    if cut is None:
        h = tick(hits[-1])
        if fire: at(h + 20, [3, 0, 5, 0, 0, 32767, 10, 34, 0, 3, 0, 5, -40, 20, 32767])
        end = max(h + 80, last)
    s = list(LOAD_FIRE if fire else LOAD_PHYS) + ([3, 1, 2] + ([3, 1, blast] if blast and blast != 5 else []) if cut is not None else []) + [x for i in sorted({f[1] for f in fx}) for x in (6, 1, i)]; now = 0
    for t in sorted(ev):
        if t > now: s += [11, t - now]; now = t
        s += ev[t]
    if end > now: s += [11, end - now]
    return struct.pack('<%dh' % (len(s) + len(END)), *(s + END))
