"""Runs a Digital Card Battle effect script (mscd.py's disassembly of an MSCD chunk) and returns what it does and when.

-> [(tick, event, effect id or number, kind, registers)] with event: create, on, off, start (the live effect reinitialised with the
registers), sound, voice (a sound on a voice of its own, the event's kind), unvoice, anim. Registers persist between creations, as in the game; a creation's copy is what the effect is made with."""
import os, random, re, struct, sys
import math
import mscd, pak

OPS = {'=': lambda a, b: b, '+=': lambda a, b: a + b, '-=': lambda a, b: a - b, '*=': lambda a, b: a * b,
       '/=': lambda a, b: int(a / b) if b else 0, '%=': lambda a, b: a - int(a / b) * b if b else 0, '= rand%': lambda a, b: RAND.randrange(abs(b)) if b else 0}
RAND = random.Random(1)      # the same sparks every build
CMP = {'==': lambda a, b: a == b, '<=': lambda a, b: a <= b, '<': lambda a, b: a < b, '!=': lambda a, b: a != b, '>': lambda a, b: a > b, '>=': lambda a, b: a >= b}
KEPT = [mscd.RN[o] for o in range(0x65C, 0x6E8, 4)] + ['source']      # what an effect gives back (SUG_getEffectParams): its motion, not the script's counters


def run(path, sub, limit=20000):
    b = open(path, 'rb').read()
    for i, s, o, sz in pak.chunks(b):
        if i == 2 and s == sub: break
    else: raise KeyError(sub)
    d = b[o:o + sz]; code = mscd.disasm(d[16:], min(struct.unpack_from('<I', d, 8)[0], sz - 16))
    at = {pc: n for n, (pc, _) in enumerate(code)}
    regs = {}; live = {}; kinds = {}; out = []; tick = 0; n = 0; steps = 0
    val = lambda x: int(x) if re.fullmatch(r'-?\d+', x) else regs.get(x, 0)
    while n < len(code) and steps < limit:
        steps += 1; s = code[n][1]; n += 1
        if s.startswith('jump'): n = at.get(int(s.split('@')[1], 16), len(code)); continue
        if s.startswith('cond'):
            a, op, v = re.match(r'cond  if NOT\((\S+) (\S+) (\S+)\)', s).groups()
            if CMP[op](val(a), val(v)): n += 1      # a comparison that holds skips the next instruction
            continue
        if s.startswith('EV '):
            name, args = re.match(r'EV (\w+)\((.*)\)', s).groups(); args = [a for a in args.split(', ') if a]
            if name == 'wait': tick += val(args[0])
            elif name == 'createFx': i = val(args[0]); kinds[i] = args[1]; live[i] = dict(regs); out.append((tick, 'create', i, args[1], dict(regs)))
            elif name in ('fxOn', 'fxOff'): i = val(args[0]); out.append((tick, name[2:].lower(), i, kinds.get(i), None))
            elif name in ('getLive', 'getParams') and val(args[0]) in live: regs.update({n: live[val(args[0])].get(n, 0) for n in KEPT})
            elif name == 'detach' and val(args[0]) in live:      # off its bone: its params read back, as made (fxlaws.py has them live and in the world)
                i = val(args[0]); regs.update({n: live[i].get(n, 0) for n in KEPT}); out.append((tick, 'detach', i, kinds.get(i), dict(regs))); regs['target'] = -1; live[i] = dict(regs)
            elif name == 'startFx': i = val(args[0]); live[i] = dict(regs); out.append((tick, 'start', i, kinds.get(i), dict(regs)))
            elif name == 'uploadTim': regs['uploaded'] = regs.get('texAnimId')      # the TIM the next textured rings read
            elif name == 'sound': out.append((tick, 'sound', val(args[0]), None, None))
            elif name == 'soundVoice': out.append((tick, 'voice', val(args[1]), val(args[0]), None))      # a sound held on a voice (the kind) until stopVoice
            elif name == 'stopVoice': out.append((tick, 'unvoice', val(args[0]), None, None))
            elif name == 'playAnim': out.append((tick, 'anim', val(args[0]), None, None))
            elif name in ('sin', 'cos'):      # register 1 = PARAM(0) times the sine of PARAM(1), 4096 a turn (sug_effect_script.c, event 12)
                regs['r1'] = int(round(4096 * getattr(math, name)(math.tau * val(args[1]) / 4096)) * val(args[0]) / 4096)
            elif name == 'loadSprite': out.append((tick, 'sprite', [val(a) for a in args], None, None))
            continue
        m = re.match(r'(\S+) (=|\+=|-=|\*=|/=|%=|= rand%) (\S+)$', s)
        if m: a, op, v = m.groups(); regs[a] = OPS[op](regs.get(a, 0), val(v))
    return out


def voices(events, end=None):
    """-> [(tick it starts, sound, tick it stops)] of the sounds RUN's events hold on a voice; one never stopped ends at END"""
    out = []; held = {}
    for t, ev, i, kind, _ in events:
        if ev == 'voice': held[kind] = len(out); out.append((t, i, end))
        elif ev == 'unvoice' and i in held: n = held.pop(i); out[n] = out[n][:2] + (t,)
    return out
