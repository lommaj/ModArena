"""Courier-01. Original geometric hardsuit built in centimetres from named joints.
Run in the ignored authoring directory, after RigBridge has read the local bind pose.
No template vertices, normals, weights, images or UVs are consumed.
"""
import argparse
import json
import math as m
from pathlib import Path

args=argparse.ArgumentParser()
args.add_argument("--lod",type=int,choices=(0,1,2),default=None)
lod=args.parse_args().lod
parts=[]


class V(tuple):
    def __new__(cls,x=0.,y=0.,z=0.): return super().__new__(cls,(x,y,z))
    def __add__(a,b): return V(*(p+q for p,q in zip(a,b)))
    def __sub__(a,b): return V(*(p-q for p,q in zip(a,b)))
    def __mul__(a,b): return V(*(p*b for p in a))
    __rmul__=__mul__
    def dot(a,b): return sum(p*q for p,q in zip(a,b))
    def cross(a,b): return V(a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
    def unit(a): return a*(1/max(a.length(),1.e-8))
    def length(a): return m.sqrt(a.dot(a))


bones={}
for line in Path("Pose.txt").read_text().splitlines():
    name,x,y,z=line.split()
    bones[name]=V(float(x),float(y),float(z))
head=bones["head"]
hip=bones["pelvis"]
u=(head-hip).unit()
U=V(*(m.copysign(1,x) if abs(x)>.85 else 0 for x in u))
F=U.cross(bones["thigh_l"]-bones["thigh_r"]).unit()
if F.dot(bones["ball_l"]-bones["foot_l"])<0: F=F*(-1)
X=F.cross(U).unit()
origin=hip-U*hip.dot(U)
print("Basis",X,F,U)

# Color, metallic, roughness, and emission are consumed from the same source
# by the Unreal material pass.
PALETTE={
    "Rubber":(.015,.023,.031,.13,.63,0),
    "Graphite":(.067,.104,.13,.62,.31,0),
    "Porcelain":(.62,.65,.59,.32,.33,0),
    "Titanium":(.29,.33,.35,.91,.24,0),
    "Safety":(.87,.18,.027,.31,.31,0),
    "Glass":(.009,.047,.057,.66,.11,.06),
    "Signal":(.044,.87,.77,.32,.2,2.8),
}
SOFT,DARK,BONE,METAL,ORANGE,GLASS,LED=range(len(PALETTE))
vertices=[]
faces=[]


def add(bone,p,n,s,t):
    vertices.append((bone,*p,*n,s,t))
    return len(vertices)-1


def loft(joint,o,axis,side,rows,finish,n=24,power=1.,bevel=False):
    """Closed elliptical profiles with longitudinal UVs and hard bevels."""
    assert joint in bones,joint
    # The two interface assemblies that meet the animated Relay coupling
    # keep the complete source topology, including all wrist and elbow rings.
    locked=joint.startswith(("lowerarm_","hand_"))
    if lod and not locked:
        if lod==1:
            n={10:6,12:8,16:8,20:12,24:12,28:16,32:16,36:20}[n]
        else:
            n=12 if n>=28 else (6 if n<=10 else 8)
            if bevel and rows[1][1]-rows[0][1]<.85:
                # Retain full cross section and end planes. Preserve wide
                # chamfers on the large armor panels and simplify small rims.
                rows=[(rows[0][0],*rows[1][1:]),(rows[-1][0],*rows[-2][1:])]
        if len(rows)==9:
            rows=rows[::2] if lod==2 else [rows[k] for k in (0,2,3,4,5,6,8)]
    start_v,start_f=len(vertices),len(faces)
    z=axis.unit()
    y=z.cross(side).unit()
    x=y.cross(z).unit()
    assert x.length()>.98
    def point(row,a):
        h,w,d,*offset=row
        off=offset[0] if offset else 0
        def f(k): return m.copysign(abs(k)**power,k)
        return o+z*h+x*(w*f(m.cos(a)))+y*(off+d*f(m.sin(a)))
    for k,(r0,r1) in enumerate(zip(rows,rows[1:])):
        for i in range(n+1):
            a=(i%n)*m.tau/n
            p,q=point(r0,a),point(r1,a)
            tangent=point(r0,a+.01)-point(r0,a-.01)
            normal=tangent.cross(q-p).unit()
            assert normal.length()>.9,(joint,k,p,q)
            b=add(joint,p,normal,i/n,k/(len(rows)-1))
            add(joint,q,normal,i/n,(k+1)/(len(rows)-1))
            if i: faces.extend(((b-2,b,b+1,finish),(b-2,b+1,b-1,finish)))
    for sign,row in ((-1,rows[0]),(1,rows[-1])):
        root=add(joint,o+z*row[0]+y*(row[3] if len(row)>3 else 0),z*sign,.5,.5)
        for i in range(n):
            a=m.tau*i/n
            add(joint,point(row,a),z*sign,.5+.49*m.cos(a),.5+.49*m.sin(a))
        for i in range(n):
            a,b=root+i+1,root+(i+1)%n+1
            faces.append((root,a,b,finish) if sign>0 else (root,b,a,finish))
    parts.append([joint,finish,locked,start_v,len(vertices),start_f,len(faces)])


def plate(joint,o,w,d,h,material,z=U,x=X,r=.18,n=16,s=.48):
    a=min(h*.36,w*r,d*r)
    loft(joint,o,z,x,[(-h/2,w-a,d-a),(-h/2+a,w,d),(h/2-a,w,d),(h/2,w-a,d-a)],material,n,s,bevel=True)


def disk(joint,o,direction,r,h,material,x=X,n=20):
    plate(joint,o,r,r,h,material,direction,x,.16,n,1.)


def span(joint,a,b,w,d,material,side=X,s=.77,n=20):
    plate(joint,(a+b)*.5,w,d,(b-a).length(),material,b-a,side,.22,n,s)


def sphere(joint,o,w,d,h,material,x=X,z=U,n=20):
    rows=[]
    for i in range(9):
        a=(i-4)*m.pi/8.45
        rows.append((h*m.sin(a),w*m.cos(a),d*m.cos(a)))
    loft(joint,o,z,x,rows,material,n)


def body():
    # Flexible core, articulated abdomen and rigid chest cradle.
    plate("pelvis",hip-U*1,16.1,10.6,18,SOFT,r=.38,n=28)
    for key in ("spine_01","spine_02","spine_03","spine_04","spine_05"):
        p=bones[key]
        sphere(key,p,14.1,10.4,9.2,SOFT)
    top=bones["spine_05"]
    lower=hip+U*6
    for i in range(4):
        p=lower+U*(4.6*i)
        j="spine_01" if i<2 else "spine_02"
        plate(j,p,15.6-i*.58,11.1,5.25,DARK,r=.24,n=24)
        plate(j,p+F*10.7,7.4-i*.5,.72,3.8,METAL if i==0 else DARK)
    plate("pelvis",hip+U*.6,17.4,11.5,5,DARK,n=24)
    plate("pelvis",hip+U*.6+F*11.4,4.6,1.29,5.45,METAL)
    plate("pelvis",hip+U*.6+F*12.8,2.75,.23,1.55,ORANGE)
    chest=top-U*7
    j="spine_04"
    loft(j,chest,U,X,[(-13.8,13.,9.4),(-11,15.9,11.),(3.4,20.4,12.7),(9.2,18.1,11.2),(12,10.2,8.3)],DARK,32,.66)
    for side in (-1,1):
        q=chest+X*(side*9)+F*8
        loft(j,q,U,X,[(-7.8,5.7,2.6,.9),(-6,7.35,3.6,1.3),(4.2,8.75,4.9),(8.1,7.65,3.8),(9.9,5.9,2.6,-.5)],BONE,20,.51)
        for i in range(3):
            plate(j,q+F*4.94+U*(2.2-i*1.48)+X*(side*1.4),2.73,.28,.71,SOFT)
        plate(j,q+F*4.32+U*5.6+X*(side*3.25),1.92,.5,2.15,ORANGE)
        plate("pelvis",hip+X*side*12+F*8,4.6,3.35,9,DARK,n=12)
        plate("pelvis",hip+X*side*12+F*11.2+U*1.3,3.7,.5,3.2,METAL,n=10)
        span(j,chest+X*side*11-U*8-F*11,chest+X*side*14+U*10-F*5,2.65,2.4,SOFT)
    for dist,r,h,mate in [(12.1,5.75,3,DARK),(13.68,4.7,1.4,METAL),(14.57,3.87,.8,GLASS),(15.,2.46,.48,LED),(15.24,1.73,.4,DARK)]:
        disk(j,chest+F*dist+U*1.55,F,r,h,mate)
    plate(j,chest-F*12.2,11.75,5.2,25,BONE,r=.34,n=20)
    plate(j,chest-F*17,8.9,.95,18.7,DARK)
    for i in range(7):
        plate(j,chest-F*18+U*(6.3-i*2),6.6,.55,.9,METAL if i!=1 else ORANGE)


def helmet():
    # Sealed pressure neck, overlapping cowl and a continuous panoramic visor.
    for j in ("neck_01","neck_02"):
        p=bones[j]
        sphere(j,p,6.45,6.79,6.9,SOFT)
    p=bones["neck_01"]
    disk("spine_05",p-U*5,U,11.8,5.2,DARK)
    disk("spine_05",p-U*2.7,U,10.65,1.8,ORANGE)
    for k in range(4):
        disk("neck_01",p+U*(k*1.9-1),U,7.65,.97,METAL)
    h=head+U*4+F*1.9
    j="head"
    loft(j,h,U,X,[(-10,6.4,7.1,.9),(-6,9.4,10.15,1.1),(.2,10.5,11.2,.25),
                  (6,10.4,10.8),(10,9.05,9.75,-.5),(12.4,6.5,7.7,-1),(13.4,3.,4.,-1.)],BONE,36,.76)
    # Crown rail and lower chin guard.
    plate(j,h+U*11.9-F,2.7,7.8,3.7,DARK,r=.36)
    plate(j,h+U*13.86-F,1.8,5.1,.45,ORANGE)
    loft(j,h+F*4.25,U,X,[(-5.7,7.5,7.12),(-2.3,10.5,9.54),(5.4,10.2,8.9),(7.1,9.75,7.2)],DARK,36,.68)
    loft(j,h+F*6.1,U,X,[(-3.1,8.2,7.67),(-1.45,9.65,8.08),(4.62,9.38,7.61),(5.55,8.05,7.21)],GLASS,36,.7)
    loft(j,h+F*7.68,U,X,[(.98,7.71,6.63),(1.76,7.69,6.55)],LED,36,.64)
    plate(j,h+F*10.1-U*7.15,5.05,3.1,7.44,DARK,r=.31)
    for i in range(4):
        plate(j,h+F*13.22+U*(-5.47-i*1.18),3.03,.23,.55,METAL)
    for sign in (-1,1):
        outward=X*sign
        for dist,r,t,finish in ((9.9,5.24,3.1,DARK),(11.65,4.12,1.5,METAL),(12.5,3.11,.96,ORANGE),(13.,1.67,.62,DARK)):
            disk(j,h+outward*dist-F*.8,outward,r,t,finish,F,16)
        span(j,h+outward*8.7-F*.55-U*1.6,h+outward*4.5+F*10.2-U*8.6,1.3,2.5,METAL,F)
        plate(j,h+outward*5.4+F*10.1-U*5.82,1.35,1.74,3.,ORANGE)


def airborne(prefix):
    sk=lambda part: part+prefix
    pos=lambda part: bones[sk(part)]
    side=X*(1 if pos("hand").dot(X)>0 else -1)
    upper,fore,wrist=pos("upperarm"),pos("lowerarm"),pos("hand")
    j=sk("upperarm")
    span(sk("clavicle"),bones["spine_05"],upper,6,6.7,SOFT,F)
    sphere(j,upper,9.47,9.26,9.1,DARK)
    arm=(fore-upper).unit()
    basis=F.cross(arm).unit()
    span(j,upper,fore,6.37,6.03,SOFT,basis)
    loft(j,upper,arm,basis,[(-6.64,7.34,6.6),(-2,10.55,10.51),(6.24,10.25,9.84),(9.61,8.72,8.27)],BONE,24,.69)
    disk(j,upper+arm*9.52,arm,8.89,2.57,ORANGE,basis)
    disk(j,upper+arm*13.7,arm,7.52,6.7,DARK,basis)
    disk(j,upper+arm*18.2,arm,7.21,1.53,METAL,basis)
    plate(j,upper+arm*2+F*10.03,3.9,.52,4.33,DARK,arm,basis)
    plate(j,upper+arm*2+F*10.63,2.4,.25,1.14,LED,arm,basis)
    j=sk("lowerarm")
    # Fit under the optional Relay sleeve while retaining a complete standalone arm.
    sphere(j,fore,6.36,6.43,6.41,DARK)
    arm=(wrist-fore).unit()
    x=F.cross(arm).unit()
    length=(wrist-fore).length()
    span(j,fore,wrist,4.36,4.55,SOFT,x)
    loft(j,fore,arm,x,[(2,6.,6.),(4,6.65,6.52),(12,6.5,6.19),(length-5,4.87,5.47)],BONE,24,.83)
    disk(j,fore+arm*5.8,arm,6.64,1.41,ORANGE,x)
    disk(j,fore+arm*(length-3),arm,5.24,2.,DARK,x)
    disk(j,fore+arm*(length-1),arm,5.22,1.54,METAL,x)
    mid=(pos("index_01")+pos("pinky_01"))*.5
    across=(pos("pinky_01")-pos("index_01")).unit()
    palm=(mid-wrist).unit()
    back=palm.cross(across).unit()
    if back.dot(side)<0: back=back*(-1)
    j=sk("hand")
    sphere(j,wrist,4.54,4.54,4.84,SOFT)
    span(j,wrist-palm,mid+palm*1.73,5.27,3.48,DARK,across)
    plate(j,(wrist+mid)*.5+back*3.2,3.94,.82,6.41,BONE,palm,across)
    for digit in ("index","middle","ring","pinky","thumb"):
        for k in range(1,4):
            part=digit+"_0"+str(k)
            p=pos(part)
            q=pos(digit+"_0"+str(k+1)) if k<3 else p+(p-pos(digit+"_02")).unit()*2.63
            z=(q-p).unit()
            ax=z.cross(back)
            if ax.length()<.2: ax=z.cross(across)
            span(sk(part),p-z*.72,q+z*.41,1.14,1.22,DARK if k!=2 else METAL,ax,.77,10)


def boots(prefix):
    sk=lambda part: part+prefix
    pos=lambda part: bones[sk(part)]
    a,b,c=pos("thigh"),pos("calf"),pos("foot")
    side=X*(1 if c.dot(X)>0 else -1)
    j=sk("thigh")
    sphere(j,a,9.3,9.5,9.34,SOFT)
    z=(b-a).unit()
    x=F.cross(z)
    span(j,a,b,8.06,8.78,SOFT,x)
    loft(j,a,z,x,[(6,9.38,10.33),(9,10.53,11.1),(23,9.16,10.17),(33,7.33,8.48)],DARK,24,.73)
    span(j,a+z*10+F*8.6,a+z*30+F*7.45,6.88,3.48,BONE,x,.56)
    disk(j,a+z*16,z,10.68,2.14,SOFT,x)
    plate(j,a+z*17+side*10.35,4.97,1.71,15.,DARK,z,F)
    plate(j,a+z*17+side*12.09,3.3,.41,6.53,ORANGE,z,F)
    j=sk("calf")
    z=(c-b).unit()
    x=F.cross(z)
    sphere(j,b,7.25,7.55,7.26,SOFT)
    plate(j,b+F*6.28,7.15,3.74,14.68,BONE,z,x,.42)
    plate(j,b+F*10.1,4.46,.29,5.31,DARK,z,x)
    plate(j,b+F*10.41,2.53,.16,1.07,ORANGE,z,x)
    span(j,b,c,6.06,6.49,SOFT,x)
    loft(j,b,z,x,[(6,6.65,7.1),(9,7.78,8.8),(16,7.77,9.24),(31,5.7,6.77)],DARK,24,.77)
    span(j,b+z*9+F*7,b+z*32+F*5.88,5.34,2.42,BONE,x,.65)
    disk(j,b+z*32,z,6.92,3.5,METAL,x)
    disk(j,b+z*34.9,z,7.02,2.5,ORANGE,x)
    j=sk("foot")
    ground=c-U*c.dot(U)
    plate(j,ground+U*7.12+F*3.74,6.46,11.26,9.91,DARK,r=.36,n=20)
    plate(j,ground+U*1.96+F*2.59,6.88,11.63,3.81,SOFT,n=20)
    for k in range(3):
        plate(j,ground+U*(8.1+k*1.75)+F*(12.1-k*1.91),5.51,1.49,1.33,METAL,n=12)
    plate(sk("ball"),ground+U*4.31+F*18.2,6.32,6.72,8.11,DARK,n=20)
    plate(sk("ball"),ground+U*7.21+F*19.2,5.92,5.08,3.86,BONE,n=20)
    plate(sk("ball"),ground+U*1.57+F*18.2,6.57,6.99,2.97,SOFT,n=20)


body()
helmet()
for suffix in ("_l","_r"):
    airborne(suffix)
    boots(suffix)

with open("Courier.mesh","w") as out:
    print(len(vertices),len(faces),len(PALETTE),file=out)
    for name,col in PALETTE.items(): print(name,*col[:3],file=out)
    for v in vertices: print(v[0],*(round(x,7) for x in v[1:]),file=out)
    for f in faces: print(*f,file=out)
if lod is not None: Path("Parts.json").write_text(json.dumps(parts))
Path("Coats.json").write_text(json.dumps(PALETTE))
print("Courier source",len(vertices),"vertices",len(faces),"triangles")
