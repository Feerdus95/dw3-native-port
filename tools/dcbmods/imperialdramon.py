"""Imperialdramon's Digital Card Battle attacks (Mega Fire, Eternal Zeal, Shining Blade) on Digimon World 2003's own Imperialdramon.

DCB's Imperialdramon (F/181) is the Dragon Mode: four legs, two wings of three flat pieces, a tail of three. So is DW3's Digimon 37 (model file
503; the Fighter Mode, Digimon 44, is file 849), and the two are one rig: the same 26 bones in the same order with the same parents, DW3's some
10.7 times DCB's. The disc's file is kept and added to as Phoenixmon's (phoenixmon.py): three motions (62, 63, 64) and three signature scripts
(18, 19, 20) with DCB's camera; its own scripts (0-17) stay. build() also has the effect models made beside OUT: 7139-7141.bin, and
7142-7144.bin for what DCB plays over the one that is hit. These scripts need more of DCB's laws than wg_fx.py has: fxlate.py."""
import sys
import dcbattacks, dcbcamera, fximpact, fxlate, fxrun
from fximpact import swapped

SOURCE, DCB = 503, '181'     # DW3's model file (the fighters' file, 460, gives it to Digimon 37 alone: no enemy uses it) and DCB's F entry
BONES, SCRIPTS = 27, 55      # the file's entries: the bone list (FighterInfo's model_entry) and the action scripts
# DW3 bone -> the DCB bone that is the same part: the same number, all 26 (body 0, neck 1, head 2, jaw 3, the wings 4-6 and 7-9, the forelegs
# 10-12 and 13-15, the hips 16, the tail 17-19, the hind legs 20-22 and 23-25). Both rigs face -z, the same side
TWIN = {b: b for b in range(26)}
FLOOR = 0                    # DCB's floor is its y 0, and its Imperialdramon's feet stand on it
# motion -> (DCB clip, first timeline frame), and script -> (motion, DCB clip, hits): DCB plays clip 1 + the attack (circle, triangle, cross)
MOTIONS = {62: (1, 20000), 63: (2, 21000), 64: (3, 22000)}
SIGNATURES = {18: (62, 1, 1), 19: (63, 2, 1), 20: (64, 3, 1)}      # Mega Fire, Eternal Zeal, Shining Blade
BLAST = {18: None, 19: None, 20: None}      # DCB's own effect over the target stands for the game's burst (IMPACTS)
# DCB's effect sounds -> DW3's battle sound (id, time) nearest in length, attack and pitch (each one's samples measured: DCB's bank SE0 against
# the port's data/sounds; 83, 89, 97, 106, 141 and 142 as Phoenixmon's). Mega Fire: the breath drawn in (72, with 0), the fire lighting (83), its
# hiss (88), its roar (92) and the blast (144); Eternal Zeal: the swell (97) and the explosions (141, 142, 144); Shining Blade: the roar (92), a
# crack (89), the cut (131); over the one that is hit: a rising whine (91), the roar (106), a thud (82), the claws (133, 131) and Eternal Zeal's
# rumble (94: a loop DCB holds 40 ticks after the hit, where dcbattacks.heard holds none: DW3's loop with that time)
SOUNDS = {0: (21, 0), 72: (24, 0), 83: (26, 0), 88: (46, 0), 92: (64, 0), 144: (65, 0), 97: (38, 0), 141: (65, 0), 142: (64, 0), 89: (30, 0),
          131: (61, 0), 91: (33, 0), 106: (64, 0), 82: (25, 0), 133: (32, 0), 94: (35, 40)}
LOOPS = {99: 40}             # the loop DCB holds on a voice -> DW3's looping sound, held as long: Eternal Zeal's hum
# script -> (DCB effect script and E pak, the effect model's id in the port, its file)
EFFECTS = {18: (1129, 469, 7139), 19: (1130, 470, 7140), 20: (1131, 471, 7141)}
# and the same for DCB's second script of each attack (skills[1]), the one of the Digimon that is hit: played over the target (fximpact.py)
IMPACTS = {18: (2043, 472, 7142), 19: (416, 473, 7143), 20: (415, 474, 7144)}
STRUCK = fximpact.LARGE      # they are made for the game's big enemies, and what DCB draws over everything in front of them
# each script's maker: the streaks that follow DCB's law (the most lines), the rings that face the camera, and over the target what is left out
# (Eternal Zeal's model 4161, 52 bytes and no texture: what DCB's camera rides, camera(1); DW3's stays the enemy's own)
# The sparks' meshes stay 3 and 4 ticks and Shining Blade's trail goes two stretches a bone: with DCB's 2 and 1 the files have 115, 155 and 196
# bones, and the most tried in the game is 104
# The models that fade go through three brightnesses; Mega Fire's white stays until the hit's own flash, three ticks after its end; Shining
# Blade's last twelve ticks show the stage alone, the attacker gone past DCB's view; Eternal Zeal's walls of fire over the one that is hit go
# across, behind it and before it (fxlate.model_of)
MAKERS = {1129: fxlate.attacker(facing=True, step=3, steps=3, past=3), 1130: fxlate.attacker(step=4, steps=3), 1131: fxlate.attacker(bursts=12, facing=True, step=4, join=2, trim=12),
          2043: fxlate.struck(facing=True, steps=3), 416: fxlate.struck(drop=(50,), steps=3, turned=(4160,)), 415: fxlate.struck(bursts=24, facing=True)}


def frames(model, clips, pak, clip, k, mirror_x=True, shift=(0, 0, 0), base=dcbcamera.frames, **more):
    """dcbcamera.frames for a model that is DCB's the same way round (TWIN: no mirror), as omnimon.py's: the game stands the fighter turned half
    round, its +x at the stage's -x (models.c: rot.y 0x800), and a script's camera has the stage's x as it is"""
    return base(model, clips, pak, clip, k, mirror_x=False, shift=(-shift[0],) + tuple(shift[1:]), **more)


SNAP = (70, 72, 74)      # the ticks around the end of the game's aura, which has the camera until then


def script(fr, tol=220.0, lead=10, base=dcbcamera.script):
    """dcbcamera.script, the camera put on DCB's own at each of SNAP's ticks: after its aura the game would have it glide from the aura's
    close-up to the next key, through the fighter and round the stage"""
    s, ks = base(fr, tol, lead); moves = []; t = i = 0
    while i < len(s):
        if s[i] == 5: moves.append((t, s[i:i + 17])); i += 17
        else: t += s[i + 1]; i += 2
    for at in SNAP:
        n = max((n for n, m in enumerate(moves) if m[0] <= at), default=0); t0, op = moves[n]; end = t0 + op[1]
        if not t0 < at < end - 1: continue
        e, a = fr[min(max((at + 1 - lead) // dcbcamera.TICKS, 0), len(fr) - 1)]; spot = [int(round(max(-32000, min(32000, c)))) for c in e + a]
        moves[n + 1:n + 1] = [(at, [5, 1, 1] + spot + [0] * 7 + [dcbcamera.PROJ]), (at + 1, [5, end - at - 1] + op[2:])]
    out = []; now = 0
    for t0, op in moves: out += [11, t0 - now] * (t0 > now) + op; now = t0
    return out + [11, t - now], ks


def build(src, pak, out, fx=MAKERS):
    """SRC: DW3's 0503.bin; PAK: DCB's F/181, with E/1129-1131 in ../E; OUT: the model file to write. FX: the effect models' makers,
    {DCB effect script: a function as wg_fx.build, or as fximpact.build for IMPACTS' own}; with None the attacks play with no effect model
    (dcbattacks.build). E/2043, 416 and 415 go there too, for IMPACTS"""
    with swapped(fxrun, run=fxlate.run(fxrun.run)), swapped(dcbcamera, frames=frames, script=script):
        return dcbattacks.build(sys.modules[__name__], src, pak, out, fx)
