"""Digital Card Battle's effect motion law, from dcb_decomp src/main/model/effect_object.c (tickEffectMotion), for one effect object W ticks (engine
frames: the unit of the script's waits) after it starts:
  scale   moves from SCALE toward SCALE2 by STEP a tick on each axis and stops there (4096 = 1);
  rot     ROT + ROT2 * t + ROTACC * t^2 / 64 (4096 = a turn);
  pos     fixed at POS (modes 56, 69), or along POS -> POS2 at MOVESPEED * t + MOVEACC * t^2 (mode 70), stopping at POS2;
  it lives PERIOD ticks, then fades out (SPEED a tick of its 255).
The specs below are the values the scripts' registers hold when each effect is created (dcb-extract/mscd.py drv/F/187 1147, 1148)."""
import math

def state(s, t):
    """-> (pos, rot, scale) of the spec S at tick T, DCB's units"""
    scale = []
    for a in range(3):
        v = s['scale'][a] + s['step'][a] * t
        lo, hi = sorted((s['scale'][a], s['scale2'][a])); scale.append(min(max(v, lo), hi))
        if s['scale'][a] != s['scale2'][a] and (s['scale'][a] > s['scale2'][a]) == (s['step'][a] >= 0): scale[a] = s['scale2'][a]      # a step that leads away: there at once
    rot = [s['rot'][a] + s['rot2'][a] * t + s.get('rotacc', (0, 0, 0))[a] * t * t // 64 for a in range(3)]
    pos = list(s['pos'])
    if s['mode'] == 70:
        d = [s['pos2'][a] - s['pos'][a] for a in range(3)]; n = math.sqrt(sum(c * c for c in d)) or 1.0
        dist = min(s['speed'] * t + s.get('acc', 0) * t * t, n); pos = [s['pos'][a] + d[a] / n * dist for a in range(3)]
    return pos, rot, scale
