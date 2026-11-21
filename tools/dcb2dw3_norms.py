
"""dcb-extract/dcb2dw3.py with identical normals of a bone sharing one index (a few DCB bones have over 255 normals; the format indexes with a byte).
  python tools/dcb2dw3_norms.py DIR TEMPLATE.bin OUT.bin      (same arguments as dcb2dw3.py; DCB-derived output stays local)"""
import sys
p=r"F:/Juegos/DW2003 - Decomp/dcb-extract/dcb2dw3.py"
s=open(p,encoding="utf-8").read()
old="        if len(verts) > 255 or len(norms) > 255: raise"
new="""        if len(norms) > 255:      # identical normals share one index (the format indexes with a byte)
            uq = {}; rm = [uq.setdefault(tuple(n), len(uq)) for n in norms]; norms = [list(k) for k in uq]
            for f in faces: f['c'] = [rm[c] for c in f['c']]
        if len(verts) > 255 or len(norms) > 255: raise"""
assert old in s
# a skeleton that lists a child before its parent (Shurimon's): bones, root and every clip's poses reordered parent-first (stable)
old2 = "    model0, image, clips, loops = load_dcb(pak, None, load_pose(os.path.join(d, 'pose.txt')))\n"
new2 = old2 + """    _B = model0['bones']; _o = []
    while len(_o) < len(_B): _o += [i for i in range(len(_B)) if i not in _o and (_B[i]['parent'] < 0 or _B[i]['parent'] in _o)]
    if _o != list(range(len(_B))):
        _n = {b: i for i, b in enumerate(_o)}
        model0['bones'] = [dict(_B[b], parent=_n[_B[b]['parent']] if _B[b]['parent'] >= 0 else -1) for b in _o]; model0['root'] = _n[model0['root']]
        clips = {c: [[row[b] for b in _o] for row in P] for c, P in clips.items()}
"""
assert old2 in s
s=s.replace(old2,new2)
s=s.replace(old,new)
sys.argv=[p]+sys.argv[1:]
exec(compile(s,p,"exec"),{"__name__":"__main__","__file__":p})
