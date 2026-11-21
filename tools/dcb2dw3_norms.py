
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
s=s.replace(old,new)
sys.argv=[p]+sys.argv[1:]
exec(compile(s,p,"exec"),{"__name__":"__main__","__file__":p})
