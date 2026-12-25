"""Disassemble DCB MSCD effect scripts (PAK chunk id 2)."""
import struct

EV = {10: {0:'rootGet',1:'rootSet',2:'scrCopyOn',3:'scrCopyOff',4:'bgOff',5:'bgOn',6:'uploadTim',7:'pauseAnim',8:'resumeAnim',9:'faceTowards',10:'scrCopy'},
 11: {0:'loadTim',1:'animPose',2:'playAnim',3:'sound',5:'getParams',6:'startFx',7:'stopVoice',8:'fxOn',9:'fxOff',10:'wait',13:'fxWorldPos',14:'camera',15:'getLive',16:'loadPak',17:'detach',18:'scrCopyMode',19:'shadeClut'},
 12: {0:'createFx',1:'sin',2:'cos',3:'soundVoice',4:'angle',5:'fxMode'},
 13: {0:'loadSprite'}}
KIND = {0:'fadeRect',1:'scrollTex',3:'lightMotion',10:'sphere',12:'trail',13:'ring',14:'object',15:'model',16:'sprite',17:'streaks'}
RN = {0x5C:'count',0x60:'slices',0x64:'segments',0x68:'pulse',0x6C:'pulseMode',0x70:'texDepth',0x74:'semiTrans',0x78:'abr',0x80:'rate',0x84:'x',0x88:'y',
 0xA4:'r0',0xA8:'g0',0xAC:'b0',0xB0:'r1',0xB4:'g1',0xB8:'b1',0xC8:'r3',0xE4:'hold',0xEC:'brightness',0xF8:'radius',0x104:'innerR',0x108:'outerR',0x10C:'innerZ',0x110:'outerZ',
 0x118:'rows',0x120:'variant',0x128:'flags',0x12C:'primKind',0x130:'texAnimId',0x138:'cull',0x13C:'otz',0x140:'rectX',0x144:'rectY',0x148:'rectW',0x14C:'rectH',0x150:'texX',0x154:'texY',
 0x158:'texW',0x15C:'texH',0x160:'clutX',0x164:'clutY',0x190:'pattern',0x194:'zOff',0x198:'spin',0x19C:'kind',
 0x65C:'pos.x',0x660:'pos.y',0x664:'pos.z',0x668:'pos2.x',0x66C:'pos2.y',0x670:'pos2.z',0x674:'moveSpeed',0x678:'moveAccel',0x67C:'rot.x',0x680:'rot.y',0x684:'rot.z',
 0x688:'rot2.x',0x68C:'rot2.y',0x690:'rot2.z',0x694:'rotAcc.x',0x698:'rotAcc.y',0x69C:'rotAcc.z',0x6A0:'scale.x',0x6A4:'scale.y',0x6A8:'scale.z',0x6AC:'scale2.x',0x6B0:'scale2.y',0x6B4:'scale2.z',
 0x6B8:'scStep.x',0x6BC:'scStep.y',0x6C0:'scStep.z',0x6C4:'hitR',0x6C8:'period',0x6CC:'fadeMode',0x6D0:'speed',0x6D4:'mode',0x6D8:'wavePh',0x6DC:'waveAmp',0x6E0:'waveF',
 0x6E4:'target',0x6E8:'id',0x6EC:'anim',0x6F0:'vramEnt',0x6F4:'mTexAnim',0x6F8:'source',0x6FC:'spreadY',0x700:'spreadX',0x704:'length',0x708:'frames',0x70C:'speedRng',
 0x710:'reverse',0x714:'streaks',0x718:'endLen',0x71C:'flipX',0x720:'flipY',0x728:'useOrigin',0x72C:'allBones'}


def reg(i):
    return RN.get(i*4, 'r%d'%i) if i < 0x1CC else 'r%d'%i


def disasm(code, size):
    pc = 0; out = []; frame = 0
    while pc + 4 <= size:
        op, a = struct.unpack_from('<HH', code, pc)
        if op == 5:
            t, = struct.unpack_from('<i', code, pc+4); s = 'jump  @%X' % t; n = 8
        elif op == 6:
            s = 'blob  %d bytes' % a; n = a + 4
        elif op == 8:
            b, = struct.unpack_from('<H', code, pc+4); s = '%s = &blob[%d]' % (reg(a), b); n = b + 6
        elif op in (7, 9):
            b, m = struct.unpack_from('<HH', code, pc+4); v, = struct.unpack_from('<i', code, pc+8)
            vs = reg(v) if m else str(v)
            if op == 7:
                s = '%s %s %s' % (reg(a), ['=','+=','-=','*=','/=','%=','= rand%'][b], vs)
            else:
                s = 'if NOT(%s %s %s) skip next' % (reg(a), ['==','<=','<','!=','>','>='][b], vs)
                s = 'cond  ' + s
            n = 12
        elif 10 <= op <= 14:
            k = op - 10; ps = []
            for i in range(k):
                t, v = struct.unpack_from('<Hh', code, pc+4+4*i); ps.append(reg(v) if t else str(v))
            nm = EV[op].get(a, str(a)) if op in EV else str(a)
            if op == 12 and a == 0 and len(ps) == 2:
                try: ps[1] = KIND.get(int(ps[1]), ps[1])
                except ValueError: pass
            s = 'EV %s(%s)' % (nm, ', '.join(ps)); n = 4 + 4*k
        else:
            s = '?op%d' % op; n = 4
        out.append((pc, s)); pc = (pc + n + 3) & ~3
    return out
