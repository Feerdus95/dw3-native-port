"""Phoenixmon's Digital Card Battle attacks (Crimson Flame, Crimson Flare, Life Force) on Digimon World 2003's own Phoenixmon.

The disc's model file (682) is kept as it is and only added to, as WarGreymon's (wargreymon.py): each bone's key tracks get the attacks' frames, the
motions archive three entries (62, 63, 64) and the scripts archive three signature scripts (18, 19, 20) with DCB's camera. Its own signature (script
11, technique 100) stays as it is. The two rigs have the same 29 parts but not the same axes nor sizes: dcbattacks.py and rigfit.py take the pose across.
build() also has the effect models (7133-7135.bin, and 7136-7138.bin for what DCB plays over the one that is hit) made beside OUT when it is given
their makers."""
import sys
import dcbattacks, wg_fx

SOURCE, DCB = 682, '059'     # DW3's model file (the fighters' file, 460, gives it to Digimon 59 alone: no enemy uses it) and DCB's F entry
BONES, SCRIPTS = 60, 61      # the file's entries: the bone list (FighterInfo's model_entry) and the action scripts
# DW3 bone -> the DCB bone that is the same part (both rigs face -z, the same side: no mirror): body, tail, the neck and head's three, the legs
# (two each), the four tail feathers of two pieces (DW3's inner and outer at -x, inner and outer at +x) and the four wings of three (DW3's lower
# at -x, upper at +x, upper at -x, lower at +x)
TWIN = {0: 0, 1: 20, 2: 1, 3: 2, 4: 3, 5: 18, 6: 19, 7: 16, 8: 17, 9: 25, 10: 26, 11: 27, 12: 28, 13: 23, 14: 24, 15: 21, 16: 22,
        17: 13, 18: 14, 19: 15, 20: 4, 21: 5, 22: 6, 23: 7, 24: 8, 25: 9, 26: 10, 27: 11, 28: 12}
FLOOR = 0                    # DCB's floor is its y 0 (WarGreymon's feet stand on it); Phoenixmon hovers over it there, and so here while it attacks
# motion -> (DCB clip, first timeline frame), and script -> (motion, DCB clip, hits): DCB plays clip 1 + the attack (circle, triangle, cross)
MOTIONS = {62: (1, 20000), 63: (2, 21000), 64: (3, 22000)}
SIGNATURES = {18: (62, 1, 1), 19: (63, 2, 1), 20: (64, 3, 1)}      # Crimson Flame, Crimson Flare, Life Force
BLAST = {18: 5, 19: 5, 20: None}      # script -> its element's burst on the hit: fire, and none for Life Force (dcbscript.build's BLAST)
# DCB's effect sounds -> DW3's battle sound (id, time) nearest in length, attack and pitch (each one's samples measured: DCB's bank SE0 against
# the port's data/sounds): the swell (97, 98), the fire lighting up (83), its crack (89, 70) and roar (106, on a voice but not a loop), the blast (66), and over
# the Digimon that is hit the two explosions (141, 142) and Life Force's orbs leaving it (102)
SOUNDS = {97: (38, 0), 83: (26, 0), 89: (30, 0), 106: (64, 0), 70: (23, 0), 66: (20, 0), 98: (39, 0), 141: (65, 0), 142: (64, 0), 102: (29, 0)}
LOOPS = {95: 36, 99: 40}     # the loops DCB holds on a voice -> DW3's looping sound, held as long: Crimson Flare's rumble, Life Force's hum
FLASH = {18: (204, 238, 34), 19: (255, 34, 0)}      # script -> its flashes' colour, as DCB's fades: Crimson Flame's yellow, Crimson Flare's red
# script -> (DCB effect script and E pak, the effect model's id in the port, its file)
EFFECTS = {18: (506, 463, 7133), 19: (507, 464, 7134), 20: (508, 465, 7135)}
# and the same for DCB's second script of each attack (skills[1]), the one of the Digimon that is hit: played over the target (fximpact.py)
IMPACTS = {18: (450, 466, 7136), 19: (418, 467, 7137), 20: (431, 468, 7138)}


def build(src, pak, out, fx=wg_fx.build):
    """SRC: DW3's 0682.bin; PAK: DCB's F/059, with E/506-508 in ../E; OUT: the model file to write. FX: the effect models' maker, a function as
    wg_fx.build (the one used unless told) or {506: one, 507: one, 508: one}; with None the attacks play with no effect model (dcbattacks.build).
    E/450, 418 and 431 go there too, for IMPACTS"""
    return dcbattacks.build(sys.modules[__name__], src, pak, out, fx)
