"""Diaboromon's Digital Card Battle attacks (Inferno Missile, Tentacle Bug, Lost Paradise) on Digimon World 2003's own Diaboromon.

Phoenixmon's way (phoenixmon.py, dcbattacks.py): the disc's model file (1057) is kept and added to, three motions (62, 63, 64) and three signature
scripts (18, 19, 20) with DCB's camera; its own signature (script 11, technique 104) stays as it is. The two rigs have the same 23 parts, but DW3
hangs the chest and the hips from nothing, side by side, where DCB hangs the chest's from the hips: transfer() gives DW3's second root its twin's
place in the world. The effect models (7175-7177.bin, and 7178-7180.bin for what DCB plays over the one that is hit) are fxdiabo.py's."""
import sys
import dcbattacks, dcbcamera, fximpact

SOURCE, DCB = 1057, '179'    # DW3's model file (the fighters' file, 460, gives it to Digimon 151 alone: no enemy uses it) and DCB's F entry
BONES, SCRIPTS = 48, 49      # the file's entries: the bone list (FighterInfo's model_entry) and the action scripts
# DW3 bone -> the DCB bone that is the same part (both rigs face -z, the same side: no mirror): the waist (a root in DW3, the hips' child in
# DCB), the chest, the neck's two, the head and its jaw, the arms of four at +x and at -x, then the hips and the legs of four, numbered alike
TWIN = {0: 13, 1: 0, 2: 1, 3: 2, 4: 3, 5: 4, 6: 5, 7: 6, 8: 7, 9: 8, 10: 9, 11: 10, 12: 11, 13: 12, 14: 14, 15: 15, 16: 16, 17: 17, 18: 18,
        19: 19, 20: 20, 21: 21, 22: 22}
FLOOR = 0                    # DCB's floor is its y 0, where both games stand its feet
# motion -> (DCB clip, first timeline frame), and script -> (motion, DCB clip, hits): DCB plays clip 1 + the attack (circle, triangle, cross)
MOTIONS = {62: (1, 20000), 63: (2, 21000), 64: (3, 22000)}
SIGNATURES = {18: (62, 1, 1), 19: (63, 2, 1), 20: (64, 3, 1)}      # Inferno Missile, Tentacle Bug, Lost Paradise
BLAST = {18: None, 19: None, 20: None}      # no burst of the game's own on the hit: IMPACTS has DCB's
# DCB's effect sounds -> DW3's battle sound (id, time) nearest in length, attack and pitch (each one's samples measured: DCB's bank SE0 against
# the port's data/sounds). Inferno Missile's: the shots (0), the swell (72), the crack (89) and the barrage (66, 67, 88); Tentacle Bug's crack
# and its sting (131); Lost Paradise's waves (97, 140, 141) and its end (142); and over the Digimon that is hit Inferno Missile's whistle (91)
# and explosions (66, 70, 141, 144, with 142 on a voice) and Tentacle Bug's thud (82), snap (133) and sting. The clips' own keys
# (dcbattacks.keyed) play 0 and 82 again, once each, and 84 twice in Lost Paradise
SOUNDS = {0: (21, 0), 72: (24, 0), 89: (30, 0), 66: (20, 0), 67: (21, 0), 88: (46, 0), 131: (61, 0), 97: (38, 0), 140: (30, 0), 141: (65, 0),
          142: (64, 0), 91: (39, 0), 70: (23, 0), 144: (65, 0), 82: (25, 0), 133: (32, 0), 84: (27, 0)}
# the loops DCB holds on a voice -> DW3's looping sound, held as long: Lost Paradise's rising roar. Its hum under it (99, Phoenixmon's 40) is
# left out: the game plays one timed sound a script
LOOPS = {107: 35}
# script -> its flashes' colour where a flash has none of its own: fxdiabo.flashes gives each one DCB's (Inferno Missile's blink and red,
# Tentacle Bug's pink and the orange over the one it hits, Lost Paradise's orange)
FLASH = {18: (255, 0, 0), 19: (255, 128, 255), 20: (255, 150, 50)}
# script -> (DCB effect script and E pak, the effect model's id in the port, its file)
EFFECTS = {18: (1123, 505, 7175), 19: (1124, 506, 7176), 20: (1125, 507, 7177)}
# and the same for DCB's second script of each attack (skills[1]), the one of the Digimon that is hit: Lost Paradise has Inferno Missile's
IMPACTS = {18: (435, 508, 7178), 19: (412, 509, 7179), 20: (435, 510, 7180)}
STRUCK = fximpact.LARGE      # they are made for the game's big enemies, and what DCB draws over everything in front of them


def transfer(model, idle, dcb, A, twin, frame, k, shift, base=dcbattacks.transfer):
    """dcbattacks.transfer, a DW3 root whose twin hangs from another bone in DCB (the waist: dcbattacks.adrift gives it its place and turn in the
    world) being given that twin's size in the world too: DCB sizes a bone and what hangs from it, and its clips size these bones the same on
    every axis (Lost Paradise shrinks the hips as it swells the waist)"""
    frame = list(frame)
    for w, bone in enumerate(model['bones']):
        d = twin[w]; up = dcb['bones'][d]['parent']; above = 1.0
        if bone['parent'] >= 0 or up < 0: continue
        while up >= 0: above *= frame[up][2][0] / 4096; up = dcb['bones'][up]['parent']
        frame[d] = frame[d][:2] + (tuple(int(round(above * c)) for c in frame[d][2]),)
    return base(model, idle, dcb, A, twin, frame, k, shift)


def frames(model, clips, pak, clip, k, mirror_x=True, shift=(0, 0, 0), base=dcbcamera.frames, **more):
    """dcbcamera.frames for a model that is DCB's the same way round (TWIN: no mirror), as omnimon.py's: the game stands the fighter turned half
    round, its +x at the stage's -x (models.c: rot.y 0x800), and a script's camera has the stage's x as it is"""
    return base(model, clips, pak, clip, k, mirror_x=False, shift=(-shift[0],) + tuple(shift[1:]), **more)


def build(src, pak, out, fx=...):
    """SRC: DW3's 1057.bin; PAK: DCB's F/179, with E/1123-1125, 435 and 412 in ../E; OUT: the model file to write. FX: the effect models' makers,
    {DCB effect script: a function as wg_fx.build}, fxdiabo.py's unless told; with None the attacks play with no effect model (dcbattacks.build)"""
    if fx is ...: import fxdiabo; fx = fxdiabo.MAKERS
    with fximpact.swapped(dcbattacks, transfer=transfer), fximpact.swapped(dcbcamera, frames=frames): return dcbattacks.build(sys.modules[__name__], src, pak, out, fx)
