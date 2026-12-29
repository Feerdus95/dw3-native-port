"""Digital Card Battle's effect script machine, run a tick at a time as the game runs it (dcb_decomp src/main/script/script.c:
runScriptToNextEvent, and src/sugseg/effect/sug_effect_script.c: SUG_runEffectScript, SUG_tickEffectScript). fxrun.py runs a script through in one
go for the converters; this one stops at every wait, so what a script reads back from its live effects is what the game would give it.

A script is PAK chunk 2: 'MSCD', a version, its size, its register count, then the code. Registers are 0x1CC words; the effect commands read them
as EffectParams (include/dcb/sugseg.h): REG names the ones the viewer uses."""
import random, struct
import mscd

REG = {name: off // 4 for off, name in mscd.RN.items()}
REG.update({'r2': 0xBC // 4, 'g2': 0xC0 // 4, 'b2': 0xC4 // 4, 'g3': 0xCC // 4, 'b3': 0xD0 // 4, 'midPercent': 0x114 // 4, 'otz': 0x13C // 4,
            'edgeX0': 0x168 // 4, 'edgeX1': 0x16C // 4, 'unk724': 0x724 // 4, 'g1': 0xB4 // 4})
STATE, FLAG = 107, 257      # regs[STATE + slot], regs[FLAG + slot]: each 3D effect's motion state and period flag, written back every tick
NREGS = 0x1CC


def cdiv(a, b):
    """C's integer division (towards zero); the game's own trap on zero is left out: 0"""
    if not b: return 0
    q = abs(a) // abs(b); return q if (a < 0) == (b < 0) else -q


def s32(v): return (v + 0x80000000 & 0xFFFFFFFF) - 0x80000000


def s16(v): return (v + 0x8000 & 0xFFFF) - 0x8000


class Script:
    """the script's code and where it is: next_event() runs to the next event, as runScriptToNextEvent"""
    def __init__(s, chunk, rng=None):
        s.code = chunk[16:struct.unpack_from('<I', chunk, 8)[0]]; s.pc = 0; s.regs = [0] * NREGS; s.rng = rng or random.Random(1)

    def next_event(s):
        """-> (op, arg, [params]) of the next event, None at the script's end"""
        code, regs = s.code, s.regs; skip = cond = False
        while s.pc + 4 <= len(code):
            pc = s.pc; op, a = struct.unpack_from('<HH', code, pc); event = None
            if op == 6:      # an event with an inline block: no command reads it
                n = a + 4
            elif op == 5:
                if not skip: s.pc = struct.unpack_from('<i', code, pc + 4)[0]; continue      # (a jump taken clears no flag: there is none to clear)
                n = 8
            elif op == 8:      # the address of an inline block: any value that is not 0 does for what reads it (a model's VRAM slot table)
                b = struct.unpack_from('<H', code, pc + 4)[0]; n = b + 6
                if not skip: regs[a] = struct.unpack_from('<i', code, pc + 6)[0] if b >= 4 else 1
            elif op in (7, 9):
                b, mode = struct.unpack_from('<HH', code, pc + 4); v = struct.unpack_from('<i', code, pc + 8)[0]; n = 12
                if not skip:
                    if mode: v = regs[v]
                    x = regs[a]
                    if op == 7:
                        regs[a] = s32((v, x + v, x - v, x * v, cdiv(x, v), x - cdiv(x, v) * v if v else 0, 0)[b] if b < 6 else s.rng.randrange(0x8000) % (v + 1 or 1))
                    else: cond = (x == v, x <= v, x < v, x != v, x > v, x >= v)[b]
                elif op == 9: cond = True      # script.c:210: a skipped comparison still skips the one after it
            elif 10 <= op <= 14:
                k = op - 10; n = 4 + 4 * k
                if not skip:
                    ps = []
                    for i in range(k):
                        t, v = struct.unpack_from('<HH', code, pc + 4 + 4 * i); ps.append(regs[v] if t else v)
                    event = (op, a, ps)
            else: n = 4
            s.pc = (pc + n + 3) & ~3; skip, cond = cond, False
            if event: return event
        return None


class Runner:
    """one running effect script. HOST.event(runner, op, arg, params) handles every event but the waits; params are as the script gives them
    (PARAM(n) in the game is the low halfword, signed: p16())"""
    def __init__(s, chunk, host, rng=None):
        s.script = Script(chunk, rng); s.regs = s.script.regs; s.host = host; s.wait = 0; s.released = False; s.ended = False; s.tick_no = 0

    def run(s):
        """SUG_runEffectScript: a wait in progress, else the script up to its next wait"""
        if s.wait: s.wait -= 1; return
        while True:
            ev = s.script.next_event()
            if ev is None: s.ended = True; return
            op, arg, ps = ev
            if op == 11 and arg == 10:      # wait: the first one holds only once the script has set register 0 to -1 (its loading is done)
                if not s.released:
                    if s.regs[0] != -1: continue
                    s.released = True
                s.wait = s16(ps[0]) - 1; return
            s.host.event(s, op, arg, ps)

    def start(s):
        """what SUG_createEffectScript runs before the script is released: its loading, up to the first wait that holds"""
        s.run()

    def tick(s):
        """SUG_tickEffectScript's script part -> False once the script has ended (register 0 left at 0)"""
        s.regs[0] = 1; s.run(); s.tick_no += 1
        return s.regs[0] != 0 and not s.ended
