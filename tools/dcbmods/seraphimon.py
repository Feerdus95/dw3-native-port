"""Seraphimon's Digital Card Battle attacks (Seventh Heaven, Rising Halo, Divine Breaker) on Digimon World 2003's own Seraphimon.

As phoenixmon.py: the disc's model file (1104) is kept and added to, three motions (62, 63, 64) and three signature scripts (18, 19, 20) with
DCB's camera, the effect models (7157-7159.bin) and the ones DCB plays over the Digimon that is hit (7160-7162.bin) beside OUT. DW3 drew its
Seraphimon anew and hangs it another way (rigtree.py), and DCB's scripts steer their effects as they go (fxlive.py)."""
import sys
import dcbattacks, dcbcamera, fximpact, fxlive, rigtree
from fximpact import swapped

SOURCE, DCB = 1104, '184'    # DW3's model file (the fighters' file, 460, gives it to Digimon 214 alone: no enemy uses it) and DCB's F entry
BONES, SCRIPTS = 62, 63      # the file's entries: the bone list (FighterInfo's model_entry) and the action scripts
# DW3 bone -> the DCB bone that is the same part (both rigs face -z, the same side: no mirror): body, head, the five wings of a side (DW3's
# middle one first, the other four hung from it: upper, upper middle, lower middle, lower), the loincloth's three of DCB's four (its last takes
# DCB's last), the arms (shoulder, arm and hand: DCB's small piece under the shoulder has none) and the legs (thigh, shin, foot)
TWIN = {0: 0, 1: 1, 2: 17, 3: 15, 4: 16, 5: 18, 6: 19, 7: 12, 8: 10, 9: 11, 10: 13, 11: 14, 12: 20, 13: 21, 14: 23, 15: 0,
        16: 2, 17: 4, 18: 5, 19: 6, 20: 8, 21: 9, 22: 24, 23: 25, 24: 26, 25: 26, 26: 27, 27: 28, 28: 29, 29: 29}
STILL = (15, 25, 29)         # DW3's own, with no twin: the cloth at the back and the toes keep the idle's pose on the body and the feet
FIT = 0.1                    # rigtree.fitted's: the wings and the hands are DCB's shapes (misfits 0.05 to 0.09), the rest of the body is not (0.2 up)
# DW3's size over DCB's: the whole Digimon's, wings and all (6840 high and 7330 wide over 653 and 717). DW3's is longer in the leg (13.7 times)
# and smaller above it (the trunk 9, the wings 10), so the pelvis' height (12.75) would leave it small in DCB's camera, behind DCB's effects
SIZE = 10.4
FEET = (24, 25, 28, 29), (26, 29)      # the feet, DW3's and DCB's: rigtree stands the body by them
FLOOR = -515                 # the height DCB's floor goes to at the pelvis and above: DW3's is that higher over its feet in DCB's poses (3687 less 305 x SIZE)
# motion -> (DCB clip, first timeline frame), and script -> (motion, DCB clip, hits): DCB plays clip 1 + the attack (circle, triangle, cross)
MOTIONS = {62: (1, 20000), 63: (2, 21000), 64: (3, 22000)}
SIGNATURES = {18: (62, 1, 1), 19: (63, 2, 1), 20: (64, 3, 1)}      # Seventh Heaven, Rising Halo, Divine Breaker
BLAST = {18: None, 19: None, 20: None}      # no burst of the game's own: DCB's effect over the one that is hit stands for it
# DCB sound -> (DW3 sound, 0), each measured against the fight's bank (length, envelope, pitch): 144 is the same recording as DW3's 65, and
# 82 as its 25. 82 and 0 are the clips' own, played by their keys (dcbattacks.keyed): 82 three or four times an attack, 0 once in Divine Breaker
SOUNDS = {0: (21, 0), 72: (24, 0), 82: (25, 0), 83: (26, 0), 88: (34, 0), 89: (30, 0), 91: (33, 0), 92: (64, 0), 97: (38, 0), 102: (29, 0), 103: (44, 0), 106: (46, 0),
          131: (61, 0), 133: (51, 0), 141: (49, 0), 142: (24, 0), 144: (65, 0)}
LOOPS = {100: 47}            # the loop DCB holds on a voice -> DW3's looping sound, held as long: the hum of Rising Halo's pillar over the one it hits
# script -> (DCB effect script and E pak, the effect model's id in the port, its file)
EFFECTS = {18: (1138, 487, 7157), 19: (1139, 488, 7158), 20: (1140, 489, 7159)}
# and the same for DCB's second script of each attack (skills[1]), the one of the Digimon that is hit: played over the target (fximpact.py)
IMPACTS = {18: (2046, 490, 7160), 19: (2015, 491, 7161), 20: (2047, 492, 7162)}
THROWN = {1138: (0,), 1140: (0,)}      # the effects DCB throws at the enemy: Seventh Heaven's middle star (the six hang from it), Divine Breaker's ball
# an effect model's bones are few (104 is the most tried in the game) and many sprites at once take one every STEP ticks for each 31 of them:
# script -> {(first, last sprite): one in so many is made}, and script -> the ticks a mesh of them stays (fxflock.STEP)
THIN = {1139: {(40, 99): 2}, 2046: {(20, 119): 3}, 2047: {(10, 109): 4}}
STEP = {}
# Rising Halo's pillar and rings are made where DCB's enemy stands, 1612 ahead: DW3's is 11500 ahead of the fighter, in DCB's units at SIZE
# (and 37 the body's own shift)
SPOT = {1139: (-1000, round(1612 - 11500 / SIZE - 37))}
BACK = 30                    # keys' own
# the stars fly at DCB's camera and past it, the ball off its side: both as DCB's own (fxlive.thrown_at), not to the enemy's spot and no farther
FREE = (1138, 1140)
# DCB's floor for what hangs from nothing: DW3's own under what is on it, FLOOR's over what is as high as DCB's pelvis (305), and between them between
LIFT = (-FLOOR / SIZE, 305)
# the effects over the one that is hit are made for the game's big enemies, and what DCB draws over everything in front of them
STRUCK = fximpact.LARGE
FX = {**{e[0]: fxlive.attack(THROWN, THIN, STEP, SPOT, LIFT, FREE) for e in EFFECTS.values()},
      **{e[0]: fxlive.struck(THIN, STEP) for e in IMPACTS.values()}}


def frames(model, clips, pak, clip, k, mirror_x=True, shift=(0, 0, 0), base=dcbcamera.frames, **more):
    """dcbcamera.frames for a model that is DCB's the same way round (TWIN: no mirror), as omnimon.py's: the game stands the fighter turned half
    round, its +x at the stage's -x, and a script's camera has the stage's x as it is, so DCB's camera goes over with its x turned as the model's is"""
    return base(model, clips, pak, clip, k, mirror_x=False, shift=(-shift[0],) + tuple(shift[1:]), **more)


def keys(fr, tol=220.0, base=dcbcamera.keys):
    """dcbcamera.keys for a signature move: its opening is the game's own, which takes the camera behind the fighter and leaves it there until
    the script's next command, and that one brings it over in its own time, across the body. So the camera is put where DCB has it at frame
    BACK, as the opening ends, in no time (the same frame twice), and a camera DCB holds still does not stay behind until it moves again"""
    ks = [f for f in base(fr, tol) if not 0 < f <= BACK]
    return ks[:1] + [BACK, BACK] + ks[1:]


def build(src, pak, out, fx=FX):
    """SRC: DW3's 1104.bin; PAK: DCB's F/184, with E/1138-1140 in ../E, and E/2046, 2015 and 2047 for IMPACTS; OUT: the model file to write.
    FX: the effect models' makers, {DCB effect script: one}; with None the attacks play with no effect model (dcbattacks.build)"""
    me = sys.modules[__name__]
    with rigtree.fitted(me), fxlive.laws(THROWN, THIN), swapped(dcbcamera, frames=frames, keys=keys): return dcbattacks.build(me, src, pak, out, fx)
