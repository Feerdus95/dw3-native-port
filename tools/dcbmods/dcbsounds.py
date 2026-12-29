"""The sounds of Digital Card Battle's attacks in Digimon World 2003: one table for the Megas' rigs, and when each sound is cut.

A rig takes them with HEARD = dcbsounds.heard (dcbattacks.build); its own SOUNDS and LOOPS, when it has them, go over the table's ({DCB sound: None}
leaves one out). Phoenixmon and WarGreymon keep their own tables and dcbattacks.heard.

DCB's sounds are its bank's (program n >> 4, tone n & 15), DW3's the battle's (FIGHTSTG_battleSounds). The pairs were chosen by measuring the two
samples (length, envelope, spectrum by half octaves), not by ear, and where two DCB sounds would fall on one DW3 sound that plays beside them the
next nearest was taken. DCB's cries (its bank's programs 1 and 2) and its short 4 and 6 have nothing like them in DW3's bank: they stay out.

DCB plays a plain sound on the next of four voices, so a fifth cuts the first, and a script's own voice (soundVoice) plays one sound at a time: a
new one cuts the last, as stopVoice does. DW3's samples are not as long as DCB's, so a cut is told here: the script's time -1 - TICKS holds the
sound for TICKS and keys it off, beside whatever else plays (FIGHTSTG_nativeHoldSound: patches, battle_sound.c)."""

SOUNDS = {0: 21, 1: 58, 66: 20, 67: 21, 70: 23, 72: 24, 82: 25, 83: 26, 84: 27, 86: 57, 88: 34, 89: 30, 91: 33, 92: 64, 97: 38, 98: 39, 101: 42,
          102: 29, 103: 44, 105: 45, 106: 46, 112: 51, 129: 55, 131: 61, 133: 55, 136: 45, 139: 60, 140: 45, 141: 65, 142: 64, 144: 65, 146: 29}
LOOPS = {94: 35, 95: 36, 99: 40, 100: 47, 107: 35, 111: 47}      # the ones DCB holds on a voice until it stops it -> DW3's looping sounds
# how long DW3's sounds last, in ticks; its loops (22, 35-37, 40, 41, 47, 53, 54) have no end
LENGTH = {20: 103, 21: 50, 23: 33, 24: 139, 25: 25, 26: 54, 27: 55, 28: 103, 29: 34, 30: 63, 31: 38, 32: 19, 33: 40, 34: 82, 38: 107, 39: 77, 42: 102,
          43: 28, 44: 54, 45: 53, 46: 132, 48: 10, 49: 151, 50: 248, 51: 18, 52: 45, 55: 20, 56: 53, 57: 27, 58: 17, 59: 15, 60: 40, 61: 26, 62: 40,
          63: 68, 64: 120, 65: 138}
RING = 4      # DCB's voices for its plain sounds (playSoundEffect)
HELD = 12     # the sounds held at once in each half of an attack: the port keeps 24 (NATIVE_HELD_SOUNDS), the attacker's and the struck one's


def heard(rig, sounds, voices, cut):
    """dcbattacks.heard for the table: -> [(tick, (DW3 sound, time))] of DCB's SOUNDS [(tick, sound)] and the ones on VOICES [(tick, sound, ticks
    until its voice stops or plays again)], both in the script's order. Time 0 plays the sound whole; -1 - TICKS holds it that long: a loop until DCB stops it, or until the
    CUT at most, and any other one that DCB cuts before DW3's sample is over. One never heard (cut in its own tick) is left out"""
    table = dict(SOUNDS, **getattr(rig, 'SOUNDS', {})); loops = dict(LOOPS, **getattr(rig, 'LOOPS', {}))
    plain = sorted(sounds, key=lambda s: s[0])      # a tick's in the script's order: the voices go round in it
    plays = [(t, n, plain[i + RING][0] - t if i + RING < len(plain) else None) for i, (t, n) in enumerate(plain)] + list(voices)
    best = {}      # (tick, DW3 sound) -> ticks it is held, None for whole: the longest of the ones that fall together
    for t, n, d in plays:
        if n in loops and loops[n]: i = loops[n]; d = min(t + d, cut) - t if d is not None else cut - t
        elif table.get(n) is not None and n not in loops: i = table[n]; d = None if d is None or d >= LENGTH[i] - 2 else d
        else: continue
        if d is not None and d <= 0: continue
        if (t, i) not in best or best[t, i] is not None and (d is None or d > best[t, i]): best[t, i] = d
    busy = []; out = []
    for (t, i), d in sorted(best.items(), key=lambda r: (r[0][0], r[0][1] in LENGTH, r[0][1])):      # a tick's loops first: they must be held
        busy = [u for u in busy if u > t]
        if d is not None and len(busy) >= HELD:
            assert i in LENGTH, 'more than %d loops held at tick %d' % (HELD, t)
            d = None
        if d is not None: busy.append(t + d + 2)      # the task that keys it off is gone a frame later
        out.append((t, (i, 0 if d is None else -1 - d)))
    return out
