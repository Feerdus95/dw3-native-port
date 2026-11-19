"""Field motions for the 3D Agumon (patches/src/field/field_mode/actor_control.c.patch): idle, walk, run, stop.
Adds four looping/one-shot motions to a DW3 model archive (the custom battle model data/custom/0499.bin) as NEW slots; the output is the field model, data/custom/0499-field.bin, with the viewer's writer
(viewer/tools/euler/e41_writer.add_motion, found at ../../viewer/tools/euler or F3D_EULER). The ticks follow the sprite's sets (stand 52, walk 72,
run 20, stop 24). Poses are forward kinematics on a rest pose (hanging arms, planted legs); angles in degrees, + pitch = lean forward, + arm/thigh = back.
  F3D_SRC=<model.bin> F3D_OUT=<out.bin> python tools/f3d_motions.py     (prints the motion numbers; the patch expects 53 idle, 54 walk, 55 run, 56 stop)
Never overwrite the source: the output is a new file. Needs numpy and PIL."""

import sys, os, math, numpy as np
HERE=os.path.dirname(os.path.abspath(__file__)); EULER=os.environ.get("F3D_EULER", os.path.join(HERE,"..","..","viewer","tools","euler")); sys.path.insert(0,EULER); sys.path.insert(0,os.path.join(EULER,".."))
from e7_compare import load_raw, pose_track
from e8_resample import parents_of, World
from dw3_euler import key_matrix, rotations_to_keys
from PIL import Image, ImageDraw
SRC=os.environ.get("F3D_SRC", os.path.join(HERE,"..","data","custom","0499.bin"))
tr,mo=load_raw(SRC); par=parents_of(SRC); N=18
BASE=[[list(pose_track(tr[b][0],10)),list(pose_track(tr[b][1],10)),list(pose_track(tr[b][2],10))] for b in range(N)]
def world(pose):
    w=World(par,N); w.update(pose); return [m.copy() for m in w.W]
# the field's rest pose: upright torso, arms hanging (the idle's is the battle stance)
REST={1:(0,0,0),2:(0,0,0),3:(24,0,0),4:(0,0,0),5:(0,0,0),6:(0,0,0),7:(0,0,0),8:(0,0,0),9:(0,0,0)}
ARMZ=int(os.environ.get("ARMZ","-60")); ELB=int(os.environ.get("ELB","-200"))
for b,v in REST.items(): BASE[b-1][1]=list(v)
BASE[3][1]=[0,0,ARMZ]; BASE[6][1]=[0,0,-ARMZ]; BASE[4][1]=[ELB,0,0]; BASE[7][1]=[ELB,0,0]
W0=world(BASE)
def Rx(a): a=math.radians(a); c,s=math.cos(a),math.sin(a); return np.array([[1,0,0],[0,c,-s],[0,s,c]])
def Ry(a): a=math.radians(a); c,s=math.cos(a),math.sin(a); return np.array([[c,0,s],[0,1,0],[-s,0,c]])
def Rz(a): a=math.radians(a); c,s=math.cos(a),math.sin(a); return np.array([[c,-s,0],[s,c,0],[0,0,1]])
def make(d=None, root=(0,0,0)):
    """d: {bone:(rx,ry,rz) deg, world axes, FK: a bone also carries its parent's delta}. root: offset added to the position of bones 1 and 10 (DW3 units, y down)."""
    d=d or {}
    D={0:np.eye(3)}; Wn={0:np.eye(3)}; pose=[]
    for b in range(1,N+1):
        p=par[b-1]; o=d.get(b,(0,0,0))
        D[b]=(Rz(o[2])@Ry(o[1])@Rx(o[0]))@D[p]
        Wn[b]=D[b]@W0[b][:3,:3]
        L=np.linalg.inv(Wn[p] if p else np.eye(3)) @ Wn[b] if p else Wn[b]
        # parent's new world rotation (control block = identity)
        k=rotations_to_keys([L],start_keys=tuple(BASE[b-1][1]))[0]
        pos=list(BASE[b-1][0])
        if b in (1,10): pos=[pos[0]+root[0],pos[1]+root[1],pos[2]+root[2]]
        pose.append([pos,list(k),list(BASE[b-1][2])])
    return pose
def draw(pose,view,img,box,col=(255,255,255)):
    """view 'side': screen x = z (forward = -z is to the left), 'front': x"""
    W=world(pose); x0,y0,w,h=box; sc=h/1050
    def pt(b):
        m=W[b][:3,3]; u=m[2] if view=='side' else -m[0]; return (x0+w/2+u*sc, y0+h-40+m[1]*sc)
    dr=ImageDraw.Draw(img)
    for b in range(1,N+1):
        p=par[b-1]
        if p: dr.line([pt(p),pt(b)],fill=col,width=3)
        r=4 if b in (3,6,9,14,18) else 2
        c=pt(b); dr.ellipse([c[0]-r,c[1]-r,c[0]+r,c[1]+r],fill=(255,80,80) if b in (4,5,6,11,12,13,14) else col)
    dr.line([(x0,y0+h-40),(x0+w,y0+h-40)],fill=(90,90,90))
def sheet(poses,path,labels=None,views=('side','front')):
    cw=260; ch=330
    im=Image.new('RGB',(cw*len(poses),ch*len(views)),(30,30,40))
    for i,p in enumerate(poses):
        for j,v in enumerate(views): draw(p,v,im,(i*cw,j*ch,cw,ch))
        if labels: ImageDraw.Draw(im).text((i*cw+6,6),str(labels[i]),fill=(255,255,0))
    im.save(path)

U=4096/360
def lk(deg): return int(round(deg*U))
LEG_L=(-750,1126,-376,0)  # idle thigh/knee/shin-foot/toe (pure X, units): thigh -66, knee +99, foot -33
def legs(L,R):
    """L,R = (thigh,knee,foot,toe) extra degrees on top of the planted stance; both legs start from the left idle leg (pure X rotations)"""
    o={}
    for side,(ids,v) in (("L",((11,12,13,14),L)),("R",((15,16,17,18),R))):
        for i,b in enumerate(ids): o[b]=(LEG_L[i]+lk(v[i]),0,0)
    return o
def mk(torso=0,head=0,armL=(0,0),armR=(0,0),L=(0,0,0,0),R=(0,0,0,0),bob=0,fwd=0):
    """degrees; torso/head pitch: + = forward lean; arm = (swing, extra elbow) with + = swing BACK (world X, y down); bob: units up; ground is kept by the feet"""
    d={1:(torso,0,0),3:(head,0,0),4:(armL[0],0,0),5:(armL[1],0,0),7:(armR[0],0,0),8:(armR[1],0,0)}
    p=make(d,(0,0,0))
    for b,v in legs(L,R).items(): p[b-1][1]=list(v)
    # ground: toes/ankles lowest point back to the planted stance's
    W=world(p); y=max(W[b][1,3] for b in (13,14,17,18))
    p=make(d,(0,0,0))
    for b,v in legs(L,R).items(): p[b-1][1]=list(v)
    return p, y
GROUND=None
def build(spec):
    global GROUND
    """spec = list of dict(mk args). returns poses with root y so that the lowest foot sits at the planted stance's ground, minus bob"""
    ps=[]
    for s in spec:
        s=dict(s); bob=s.pop("bob",0); p,y=mk(**s)
        ps.append((p,y,bob))
    if GROUND is None:
        GROUND=mk()[1]
    out=[]
    for p,y,bob in ps:
        dy=int(round(GROUND-y-bob))
        for b in (1,10): p[b-1][0][1]+=dy
        out.append(p)
    return out

import os, hashlib, math, struct, tempfile
from e41_writer import add_motion
C=math.cos; S_=math.sin; TAU=2*math.pi
def gait(ph, A, K, torso, head, arm, elbow, bobamp, armbase=0):
    """one phase (0..1) of a symmetrical step cycle. + thigh = back; L leads at ph=0.25 backward..."""
    def leg(p):
        th=-A*S_(TAU*p); kn=K*max(0.0,C(TAU*p)); ft=-(th+kn)
        return (th,kn,ft,0)
    sw=lambda p: arm*S_(TAU*p)
    return dict(torso=torso,head=head,L=leg(ph),R=leg(ph+.5),armL=(armbase+sw(ph+.5),elbow),armR=(armbase+sw(ph),elbow),bob=bobamp*0.5*(1-C(2*TAU*ph)))
def cyc(ticks,**kw):
    n=len(ticks); t=0; ks=[]
    for i,d in enumerate(ticks):
        ks.append((t,gait(i/n,**kw))); t+=d
    return ks,t
IDLE=([(0,dict()),(14,dict(bob=5,torso=1,head=-1.5,armL=(2,0),armR=(2,0))),(24,dict(bob=2,torso=.5,armL=(1,0),armR=(1,0))),(40,dict(bob=-2,torso=-.5,head=1,armL=(-1,0),armR=(-1,0)))],52)
WALK=cyc([12,14,10,12,14,10],A=20,K=26,torso=6,head=-3,arm=20,elbow=-12,bobamp=7)
RUN =cyc([3,3,4,3,3,4],A=50,K=80,torso=8,head=-6,arm=14,elbow=-8,bobamp=26,armbase=85)
STOP=([(0,dict(torso=-14,head=-8,armL=(-50,-15),armR=(-50,-15),L=(-18,-22,20,0),R=(-18,-22,20,0))),
       (4,dict(torso=-18,head=-4,armL=(-35,-20),armR=(-35,-20),L=(-22,28,-4,0),R=(-22,28,-4,0),bob=0)),
       (14,dict(torso=-5,armL=(-12,5),armR=(-12,5),L=(-6,8,0,0),R=(-6,8,0,0))),
       (23,dict())],24)
MOT={"idle":(IDLE,"loop"),"walk":(WALK,"loop"),"run":(RUN,"loop"),"stop":(STOP,"once")}
def rebuild(srcpath,outpath,only=None):
    raw=open(srcpath,'rb').read(); slots={}
    for name,((keys,n),mode) in MOT.items():
        if only and name not in only: continue
        tmp=os.path.join(tempfile.gettempdir(),"f3dm.bin"); open(tmp,'wb').write(raw)
        trk,_=load_raw(tmp)
        maxf=max(k[3] for b in trk for t in b for k in t if k[3]<30000); F0=(maxf//10+2)*10
        poses=build([k[1] for k in keys]); ticks=[k[0] for k in keys]
        if mode=="loop": poses=poses+[poses[0]]; ticks=ticks+[n]
        tracks={}
        for b in range(1,N+1):
            tt=[]
            for t in range(3):
                if t==0 and b in (1,10): seq=[tuple(p[b-1][0]) for p in poses]
                elif t==1: seq=[tuple(p[b-1][1]) for p in poses]
                else: seq=[tuple(poses[0][b-1][t])]*len(poses)
                if all(s==seq[0] for s in seq): tt.append([(*seq[0],F0),(*seq[0],F0+ticks[-1])])
                else: tt.append([(*s,F0+tk) for s,tk in zip(seq,ticks)])
            tracks[b]=tt
        Bk=4 if name!="stop" else 3
        steps=[(0,Bk,0,0),(Bk,n,F0,F0+n-1),(Bk+n,0,-32768,Bk)] if mode=="loop" else [(0,Bk,0,0),(Bk,n,F0,F0+n-1),(Bk+n,0,-1,0)]
        raw=bytes(add_motion(raw,tracks,steps)); slots[name]=add_motion.slot+1
    open(outpath,'wb').write(raw); return slots

if __name__=="__main__":
    print(rebuild(SRC,os.environ.get("F3D_OUT",os.path.join(HERE,"..","data","custom","0499-field.bin"))))
