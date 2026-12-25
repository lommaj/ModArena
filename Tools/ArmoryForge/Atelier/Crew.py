"""Original Squad Fortress equipment in cm for Blender 5.3.
Set MA_ATELIER to a scratch directory. Generate the FBXs there and render studies.
"""
from pathlib import Path
import math, sys, os, json
import bpy
from math import cos, sin, pi
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).parent))
import BuildArsenal as af
from BuildArsenal import box, tube, rod, hull, loft, shell, oval, hose, pin_pair, spline, panel, OUT
from BuildArsenal import O,S,N,C,B,G,W,L,D,A,I
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
sc=bpy.context.scene
sc.unit_settings.system='METRIC'
sc.unit_settings.scale_length=.01
(OUT/'FBX').mkdir(exist_ok=True)
af.finishes[A]=((.52,.035,.012),.46,.34)
af.finishes[I]=((.054,.88,.97),.12,.16)
materials={}
for k,p in af.finishes.items():
    if (OUT/'Textures/T_AF_Brush.tga').exists():
        materials[k]=af.shader(k,p)
        continue
    m=bpy.data.materials.new(k)
    m.use_nodes=True
    bs=m.node_tree.nodes.get('Principled BSDF')
    bs.inputs['Base Color'].default_value=(*p[0],1)
    bs.inputs['Metallic'].default_value=p[1]
    bs.inputs['Roughness'].default_value=p[2]
    if k==I:
        bs.inputs['Emission Color'].default_value=(*p[0],1)
        bs.inputs['Emission Strength'].default_value=3
    materials[k]=m
manifest=[]
objects={}
af.dest=af.Geometry()
def emit(key):
    label='SM_Crew_'+key
    assert I in af.dest.s and A in af.dest.s
    obj=af.dest.object(label,materials)
    manifest.append(af.fbx([obj],label))
    objects[key]=obj
    af.dest=af.Geometry()
def disk(z,l,r,m,x=0,y=0,n=24,bore=0):
    tube(x,y,z,l,r,m,bore,n,'Z',.09)
def vessel(st,m,x=0,y=0,n=24):
    loft([[(x+w*cos(j*2*pi/n),y+w*sin(j*2*pi/n),z) for j in range(n)] for z,w in spline(st,2)],m)
def pod(st,m,x=0,y=0,style=.65):
    loft([[(x+dx,y+dy,z) for dx,dy in oval(w,r,style,20)] for z,w,r in spline(st,3)],m)
def bolt(x,y,z,r=.43):
    tube(x,y,z,.34,r,N,n=8)
    tube(x-.18,y,z,.08,.53*r,D,n=6,e=.01)
def spoke(z,r,a):
    return (r*cos(a),r*sin(a),z)
def tiles(z,h,r,delta,c,m,offset=0):
    for j in range(c):
        a=(j+offset)*2*pi/c
        loft([[spoke(v,w,t) for v,w in [(z-h/2,r),(z-h/2,r+delta),(z+h/2,r+delta),(z+h/2,r)]]
              for t in [a+(i/4-.5)*5.66/c for i in range(5)]],m,.12)
def ridge(x,y,z,r,m):
    tube(x,y,z,1.09,r,m,n=28,e=.14)
    tube(x-.51,y,z,.34,r*.79,G,n=28)
    tube(x-.69,y,z,.29,r*.59,L,n=28)
    tube(x-.85,y,z,.13,r*.34,I,n=24)
def cross(x,y,z,size):
    # Single continuous emissive cross, no coplanar overlaps.
    p=[(-1,-3),(1,-3),(1,-1),(3,-1),(3,1),(1,1),(1,3),(-1,3),(-1,1),(-3,1),(-3,-1),(-1,-1)]
    loft([[(v,y+j*size/6,z+k*size/6) for j,k in p] for v in [x-.22,x+.12]],I,.08)

# Medical injector. Reuse the original Mender's hand and muzzle anchors.
af.kind='syringe'; af.sci=True
af.grip(1,-8)
shell([(-9,1.15,1.15,2.1),(-7.3,.92,3.8,4.2),(1,0,4.3,5),(9,.35,4,4.65),
       (13,.8,3.3,3.84),(25,1.15,3.2,3.4),(28,1.15,2.65,2.6)],O)
shell([(-8,2.1,1.18,1.68),(-5.7,1.7,4.24,3.9),(4,1.81,4.56,3.66),
       (11,2.54,3.46,2.1),(13.5,3.14,1.2,.53)],W)
# Rear patient monitor, ECG strip and state indicators.
box(-8.56,0,1.29,1.4,6.6,6.1,S,.55,-9)
box(-9.24,0,1.15,.62,5.95,4.58,L,.24,-9)
for a,b in zip([(-2.25,1.14),(-.8,1.14),(-.41,1.8),(.1,.13),(.65,2.12),(1.04,1.14)],
               [(-.8,1.14),(-.41,1.8),(.1,.13),(.65,2.12),(1.04,1.14),(2.21,1.14)]):
    rod((-9.44-.16*a[1],*a),(-9.44-.16*b[1],*b),.123,I,n=8)
for j in range(4):box(-9.30,-1.81+j*1.2,-.58,.32,.84,.32,I if j<3 else B)
for k in [-1,1]:
    # Distinctive medical cabinet on both flanks
    tube(1.2,k*4.35,1.8,.93,3.13,A,n=32,axis='Y',e=.16)
    tube(1.2,k*4.89,1.8,.25,2.63,O,n=32,axis='Y')
    mark=len(af.dest.v);cross(0,0,0,3.9)
    for i in range(mark,len(af.dest.v)):
        x,y,z=af.dest.v[i];af.dest.v[i]=(1.2+y,k*(5.01-x),1.8+z)
    for j in range(3):box(6.1+j*1.05,4.06*k,1.35,.6,1.05,2.24,G,.13,20)
    hose([(-5,k*2,-1.8),(-3,k*4.1,-3.45),(3,k*3.9,-3.34),(10,k*2.81,-2.9),
          (12,k*2.07,-1.7)],.39,C)
# Reservoir and plunger with graduated dose window.
for x,l,r,m in [(8,5.8,1.25,O),(13,.6,2.25,N),(18,10,1.92,L),
                (18,9.8,1.86,I),(23,.59,2.18,N),(24,2,2.56,A),(25.5,1.5,2.08,O)]:
    tube(x,0,5.98,l,r,m,n=32,e=.11)
for k in (-1,1):
    box(18,k*1.91,6,9.3,.21,1.5,I,.1)
    box(18,k*1.54,7.44,10.5,.7,.7,N,.16)
    for j in range(9):box(14+j,k*2.045,5.64,.16,.1,.55 if j%3 else 1.09,O)
    box(18,1.96*k,-3.75,12.7,1.42,3.5,G,.57)
    for j in range(7):box(13.7+j*1.36,k*2.71,-3.68,.47,.35,2.2,S,.13,22)
box(18,0,-4.5,12,4.6,3.7,G,.64)
for x,r,l,m in [(12,3.86,1.25,S),(25,3.74,1.65,W),(26.3,3.84,.67,A),(28,3.21,2.9,S),(31,2.24,5.6,B),
                (34,2.57,2.5,O),(35.2,2.53,.46,I),(36.5,2.22,2.12,S),(39,1.19,4.1,N),(41.6,1.75,2.25,G)]:
    tube(x,0,1.15,l,r,m,n=32,e=.12)
for j in range(5):tube(29.2+j*.81,0,1.15,.35,2.61,O)
tube(42.75,0,1.15,.5,1.46,I,.91,n=32)
for k in (-1,1):
    panel([(23,4.1),(26.5,4.4),(34,2.75),(36,2.24),(31,1.68),(24,2.25)],k*2.88,.95,W,.18)
pin_pair(25.35,3.5,3.15,.46)
emit('Medic')
# Sliding cartridge collar, powered indicators and pump saddle.
for x,l,r,m in [(8.26,1.32,2.22,S),(9.3,.74,2.36,I),(10.83,2.31,2.64,A),(12.17,.43,2.34,O)]:
    tube(x,0,5.98,l,r,m,n=32,e=.11)
for k in (-1,1):
    box(9.82,k*2.58,5.81,2.72,.67,1.68,O,.21)
    for j in range(3):box(9.08+j*.72,k*2.93,5.84,.3,.16,.86,I if j==1 else S,.04)
emit('Medic_Action')

# Heavy rotary cannon. Common rail, enclosed drive, side feed and shoulder buffer.
af.kind='rotor'
af.grip(2,-9.5)
zz=-.59
shell([(-14,.04,3.4,4.42),(-11,.04,5.67,5.57),(-2,zz,6.66,6.48),
       (9,zz,6.39,6.68),(14,zz,5.42,5.42),(16,zz,4.92,4.82)],O,p=.77)
shell([(-15,zz,2.61,3.67),(-14,zz,4.83,5.36),(-12.4,zz,4.92,5.57),(-11.63,zz,4.61,5.24)],G,p=.64)
tube(-14.79,0,zz,1.18,3.86,S,n=32,e=.19)
ridge(-15.58,0,zz,3.21,O)
# Strained metal overmold latches and insulated armor cheekplates
for k in [-1,1]:
    panel([(-10.91,3.21),(-8.91,4.54),(2.5,5.23),(9.35,3.66),(10,-.07),
           (6.4,-1.38),(-7.1,-.53),(-11,1.76)],k*5.63,2.43,A,.36)
    panel([(-10,3.13),(-6,4.02),(1,3.24),(2.41,.38),(-8.1,.66)],k*6.81,.55,O,.14)
    for j in range(5):
        box(-7.4+1.53*j,k*7.14,2.16,.72,.42,2.17,I if j==0 else G,.13,-21)
    hose([(-12,3.81*k,-1.8),(-8.43,6.41*k,-2.71),(-3,7.26*k,-3.24),
          (6.1,6.76*k,-3.57),(9.5,5.83*k,-2)],.56,B,n=10)
    for j in range(4):box(11.8+j*1.58,k*2.24,6.52,1.27,2.24,1.09,S,.17)
for x in (-9,7):pin_pair(x,7.18,2.34,.41)
hull([(-9.71,5.79,2.55,1.31),(-6.81,6.7,3.04,1.09),(8.27,6.71,3.14,1.24),
      (12.16,5.96,2.69,1.09)],S,.32)
for j in range(9):box(-6.1+j*1.64,0,7.97,1.21,5.43,.73,O,.15)
for x,l,r,m in [(10.85,3.1,7.47,O),(12.44,1.15,7.28,S),(13.54,1.46,7.16,B),
                (14.37,.75,6.94,I),(16.92,4.55,7.32,O),(19.56,1.52,7.12,A),
                (20.67,.79,6.95,S),(21.35,.74,6.61,D)]:
    tube(x,0,zz,l,r,m,n=36,e=.21)
af.fold_around(14,17,zz,3.66,7.28,1.04,.65,S)
for j in range(12):
    a=j*pi/6
    tube(21.73,6.12*cos(a),zz+6.12*sin(a),.31,.33,N,n=6)
# Offset feed drum and lift hoop. Keep hand stations at +2 and +18.
for y,h,r,m in [(-7.35,3.98,6.52,G),(-10.27,4.61,5.88,O),(-12.4,1.47,6.1,A),
                (-13.55,.97,5.56,S),(-14.08,.47,4.84,G),(-14.44,.43,2.6,B),(-14.79,.4,1.7,I)]:
    tube(6.1,y,-1.65,h,r,m,n=28,axis='Y',e=.15)
for j in range(9):
    a=j*pi*2/9
    tube(6.1+4.16*cos(a),-14.36,-1.65+4.16*sin(a),.61,.44,S,n=8,axis='Y')
for j in range(7):
    t=j*pi*.123+.51
    x,z=6.1+6.41*cos(t),-1.65+6.41*sin(t)
    tube(x,-10.23,z,3.26,.61,B,axis='Y',n=12)
    tube(x,-12.02,z,.55,.77,C,axis='Y',n=12)
    tube(x,-8.52,z,.93,.48,N,axis='Y',n=12)
hull([(12,-6.86,2.18,1.3),(15.73,-7.67,3.14,1.93),(21.33,-7.63,3,1.98),
      (23.23,-7.04,2.17,1.44)],G,.51)
for j in range(5):box(15.12+j*1.45,0,-8.86,.79,6.5,1.05,O,.17,-20)
emit('Weaver')

# Rotor axis (0,0,-0.59) in assembled weapon coordinates.
tube(31.2,0,zz,20,1.44,O,n=24)
tube(41.24,0,zz,.71,1.28,N,n=12)
tube(41.64,0,zz,.62,.77,I,n=12)
for x,l,r,m in [(22.58,2.12,5.83,O),(23.93,1.24,5.71,A),(25.29,.98,5.61,S),
                (32.32,2.28,5.76,O),(33.65,.7,5.81,B),(37.27,1.26,5.76,S),(38.63,1.91,5.82,O)]:
    tube(x,0,zz,l,r,m,n=36,e=.14)
for j in range(6):
    a=j*pi/3
    y,z=3.91*cos(a),zz+3.91*sin(a)
    tube(31.24,y,z,18.81,1.46,S,n=18)
    tube(40.65,y,z,2.7,1.69,N,1.21,n=20,e=.11)
    tube(40.14,y,z,3.07,1.23,D,.84,n=20)
    tube(39.83,y,z,.58,.85,G,n=16)
    for m in range(3):tube(26.27+m*1.06,y,z,.47,1.59,O,n=16)
    af.band(32.51,zz,1.67,5.86,2.93,.55,A,a)
    af.band(38.64,zz,1.14,5.79,2.02,.33,I if j%3==0 else O,a)
emit('Weaver_Action')

# The sticky charge is built around its own X axis for alignment in flight.
for x,l,r,m in [(0,13.5,3.82,G),(0,5.4,4.07,A),(-6.9,2.93,4.48,O),(6.9,2.93,4.48,O)]:
    tube(x,0,0,l,r,m,n=32,e=.22)
for s in [-1,1]:
    for x,r,l,m in [(3.21,4.22,.84,N),(4.63,3.97,.67,I),(6.21,4.56,.77,B),(8.1,4.66,.89,S),(8.71,3.85,.52,G)]:
        tube(s*x,0,0,l,r,m,n=32,e=.11)
    for j in range(8):
        a=pi*j/4
        tube(s*8.95,2.77*cos(a),2.77*sin(a),.42,.54,N,n=8)
    tube(s*8.98,0,0,.54,1.65,I,1.13)
af.fold_around(8,0,0,3.75,4.04,.92,.62,S)
emit('Detpipe')

def trigger(height):
    disk(height,.84,2.32,S,n=12)
    disk(height+.6,.76,1.74,O)
    box(.53,0,height+1.11,4.99,1.55,1.28,S,.28)
    tube(-1.46,0,height+1.09,2.44,.76,B,axis='Y')
    hose([(-1.48,-1.18,height+1.13),(-2.75,-1.68,height+1.55),(-3.93,-1.60,height+.54),
          (-3.16,-1.62,height-.51),(-1.73,-1.34,height+.08),(-1.46,-1.2,height+1.17)],.17,N,n=8)
    af.line((2.61,height+1.3),(4.96,height-.6),0,1.54,.63,S)
    af.line((4.96,height-.6),(5.15,height-4.91),0,1.54,.63,S)

vessel([(-6.17,2),(-5.74,3.12),(-3.2,3.99),(1,4.17),(3.8,3.05),(4.67,2.03)],G)
for j,r in enumerate((3.7,4.04,4.26,4.29,4.24,3.76)):
    tiles(-4.79+j*1.55,1.38,r-.33,.72,10,A if j==2 else S,j*.07)
disk(3.8,.45,3.25,I)
trigger(4.5)
emit('Frag')
# Impulse grenade, luminous induction rings.
vessel([(-6,2),(-4.62,3.46),(-2.6,3.88),(2.6,3.88),(4.46,2.55)],S)
for s in [-1,1]:
    for z,r,l,m in [(4.07,3.42,.87,A),(3.29,3.93,.55,O),(2,4.1,1.4,I),(.92,4.82,.7,S)]:
        disk(z*s,l,r,m)
disk(0,1.25,4.6,L)
tiles(0,.89,4.43,.37,9,N)
trigger(4.55)
emit('Conc')
# Cluster charge, six independent lobes captured by two collars.
disk(0,11.5,3.52,O)
for j in range(6):
    a=j*pi/3
    x,y=3.91*cos(a),3.91*sin(a)
    for z,l,r,m in [(0,8.65,1.85,S),(0,6.3,1.93,A),(4.17,1.14,1.45,B),(-4.27,1.4,1.56,O)]:
        disk(z,l,r,m,x,y,n=12)
    disk(0,1.1,1.99,I,x,y,n=12)
for s in [-1,1]:
    disk(s*3.47,1.12,5.82,O,n=12,bore=4.87)
    disk(s*5.52,1.34,3.63,S,n=12)
disk(-6.42,.72,3.4,G)
trigger(6.57)
emit('MIRV')
disk(-1,10,3.15,L)
for k in [-1,1]:
    disk(-1+k*4.84,2.75,4.12,A,n=16)
    disk(-1+k*3.27,.6,4.19,S,n=16)
    disk(-1+k*5.91,.8,4.22,O,n=16)
disk(-1,6,3.41,I)
for j in range(6):disk(-3.42+j*.96,.69,4.12,C,bore=3.26)
for j in range(4):rod(spoke(-5,4,j*pi/2),spoke(3,4,j*pi/2),.45,S,n=8)
trigger(5.28)
emit('EMP')
vessel([(-7.11,3.06),(-6.48,3.51),(2.18,3.52),(3.96,2.32),(4.8,1.96)],A)
for z,l,r,m in [(-6.36,1.35,3.77,O),(-5.41,.48,3.71,N),(-1.31,4.98,3.7,B),
                (-1.31,3.73,3.76,G),(2.24,.61,3.7,S),(4.1,.94,2.69,S)]:
    disk(z,l,r,m)
tiles(-1.31,3.68,3.67,.28,10,A)
for j in range(4):disk(-4+j*1.08,.41,4.17,I,bore=3.47)
trigger(4.96)
emit('Napalm')


# Back mount X0. The common plate and pair of clamps sit against spine_03.
def rail(h=24,w=17):
    box(-1.67,0,0,3.32,w,h,G,.82)
    for k in (-1,1):
        box(-3,k*w*.405,0,2,2.18,h+2,O,.47)
        for j in (-1,1):
            box(-3.28,k*w*.405,j*h*.45,3.1,3.34,3.2,S,.46)
            bolt(-4.91,k*w*.405,j*h*.45)
def can(x,y,z,r,h,m):
    t=h/2
    vessel([(-t,.69*r),(-t+1.3,.98*r),(-t+2,r),(t-3,r),(t-1,.86*r),(t,.54*r)],m,x,y,16) if z==0 else disk(z,h,r,m,x,y,n=16)
    for k in [-1,1]:disk(z+k*(t-2.81),1.52,r+.24,O,x,y,n=16)
def shutter(x,y,z,width,n):
    box(x,y,z,.47,width+1.17,n*1.26+.83,G,.22)
    for j in range(n):box(x-.39,y,z+(j-(n-1)*.5)*1.26,.69,width,.62,S,.14,14)
# Courier: twin compact vector pods, chevrons and lower nozzles.
rail(17,14)
for k in [-1,1]:
    y=6.44*k
    pod([(-10,2.88,3.17),(-7,4.53,4.46),(2,4.82,5.62),(9,4.31,4.78),(13,1.4,1.7)],A,-7.2,y)
    for z,r,h,m in [(-9,3.56,2,S),(-10.62,3.31,1.54,O),(-11.44,3.22,.72,I),(-12.54,3.71,1.48,S)]:
        disk(z,h,r,m,-7.2,y,n=16)
    disk(-13.28,.5,2.62,D,-7.2,y)
    disk(-13.49,.35,1.67,I,-7.2,y)
    for j in range(4):box(-11.62,y,4.72-j*1.82,.88,6.84,1.02,O,.26,-19)
    rod((-9,0,5),(-9,8*k,11),.86,S)
box(-10,0,-.41,4.9,5,12,O,.93)
for j in range(2):
    for k in [-1,1]:
        rod((-12.42,0,4.61-j*4.66),(-12.42,k*3.25,1.56-j*4.66),.76,I,n=8)
for k in [-1,1]:
    panel([(-4.6,8),(-6,11),(-8,9),(-11,1),(-12,-7),(-8,-5)],k*10.5,2.31,O,.38)
    for j in range(2):
        rod((-11.4,k*10.54,-4+j*4),(-12.04,k*6.54,-6+j*4),.56,W,n=8)
emit('CourierPack')

# Warden: a remote control board surrounded by four pipe cassettes.
rail(24,20)
box(-6.3,0,0,7.26,26,22,O,1.6)
for y in [-11.1,-3.7,3.7,11.1]:
    can(-9.2,y,0,3.48,29,A)
    for k in [-1,1]:
        disk(k*14.77,1.44,2.93,S,-9.2,y,n=12)
        disk(k*15.63,.52,2.1,I,-9.2,y,n=12,bore=1.2)
for k in [-1,1]:
    box(-12.17,0,k*8.83,3.23,30.24,3.58,S,.7)
    for j in range(7):
        box(-13.86,(j-3)*3.96,k*8.83,.45,2.16,3.14,B if j%2 else O,.1,0,22)
box(-13.2,0,0,4.41,14.41,14.7,O,1.17)
box(-15.52,0,1.88,1.14,11.68,6.91,L,.52)
for j in range(5):
    box(-16.24,(j-2)*1.95,1.87,.7,1.29,3.46,I if j<4 else B,.17)
for j in [-1,0,1]:tube(-15.71,3.4*j,-4,1.51,1.16,B if not j else S,n=12)
hose([(-4,10,8),(-6,16.28,6),(-11,16.03,2),(-15.1,12,.32),(-14.4,6,-1)],.54,C,n=8)
emit('WardenPack')

# Field clinic, white hard shell, illuminated medical insignia and reagent flasks.
rail(27,17)
pod([(-16,3.8,6.42),(-14,5.62,8.97),(-8,6.37,10.16),(10,6.37,10.16),(14,5.4,9.23),(16.18,3.93,7.64)],W,-8)
for k in [-1,1]:
    y=12.63*k
    can(-7.32,y,0,3.61,24,L)
    disk(0,16,3.83,A,-7.32,y,20)
    box(-11.25,y,0,.53,2.77,12.21,O,.22)
    box(-11.6,y,0,.46,1.4,10.1,I,.13)
    disk(12,2.34,2.05,N,-7.32,y,12)
    hose([(-7.32,y,12.42),(-7.32,y,15.21),(-7.32,k*9,17.42),(-7.32,k*6,15)],.69,G,n=10)
    for j in [-1,1]:bolt(-13.33,7*k,j*10)
tube(-14.1,0,2,2.42,8.09,A,n=12,e=.46)
tube(-15.36,0,2,1.1,6.9,O,n=32)
cross(-16.01,0,2,10.74)
shutter(-14.32,0,-9.75,10,3)
emit('MenderPack')

# Soldier: twin heavy launch tubes, ribbed backs and insulated cable.
rail(31,21)
for k in [-1,1]:
    y=7.87*k
    can(-9,y,0,7.23,35,O)
    for z,r,h,m in [(-17.06,7.1,2.22,A),(-18.71,6.05,1.46,N),(-19.56,5.7,.81,O),(12,7.65,4.05,S),
                    (16,7.19,4.3,A),(18.84,6.11,1.68,G),(20.11,5.88,1.13,N)]:
        disk(z,h,r,m,-9,y,n=16)
    disk(21.02,.74,4.15,D,-9,y,n=16)
    for j in range(3):disk(-9.08+j*1.7,.79,7.62,S,-9,y,n=16)
    box(-16.04,y,3,1.37,6.37,14,A,.62)
    for j in range(3):box(-16.87,y,6-j*2,.5,4.4,.9,I if j==0 else G,.17)
box(-14,0,0,4.81,4.61,22,S,.75)
for j in range(5):bolt(-16.53,0,8-4*j)
box(-16.38,0,-2,2.26,22,10.7,G,.72)
for k in [-1,1]:
    for j in range(2):
        rod((-17.64,0,-j*4),(-17.64,k*7.46,3.16-j*4),.93,A if j==0 else N,n=8)
    bolt(-17.54,k*9.22,-1.7)
emit('AnchorPack')

# Sniper: electronic spotting station, asymmetric rangefinder mast.
rail(22,15)
pod([(-14,2,4),(-10,4.69,7.1),(4,4.69,7.1),(9,3.9,6.32),(12,2.59,4.4)],A,-7.3,1)
box(-11,0,1,4.1,12,12,O,1)
ridge(-13.7,0,1,5.83,S)
for j in range(6):
    a=pi*j/3
    bolt(-14.35,4.91*cos(a),1+4.91*sin(a),.37)
shutter(-12.14,1,-8,6.94,3)
can(-6.41,9.12,0,3.27,22,S)
disk(7,4.5,3.44,A,-6.41,9.12,16)
disk(12,5.4,2.34,O,-6.41,9.12,16)
disk(16,6,.94,N,-6.41,9.12,12)
disk(19,2,.71,I,-6.41,9.12,12)
for j in range(3):
    y=-6-j*2.5
    rod((-5.71,y,-14.3),(-5.71,y,12),.91,G,n=12)
    rod((-5.71,y,8.12),(-5.71,y,11.62),1.16,S,n=12)
for k in [-1,1]:
    box(-6,-9.3,k*6,4,8,3,O,.7)
    bolt(-8.12,-9.3,k*6)
emit('KitePack')

# Heavy: large mechanical ammunition drum and a curved cartridge feed.
rail(28,23)
box(-5.61,0,-.2,8.68,30,27,G,2.33)
for x,r,l,m in [(-9,15.42,8.63,O),(-12.63,15.88,2.31,A),(-14.19,14.86,1.1,S),(-15,12,1.5,G),
                (-16,8,2,A),(-17,5.8,1.24,S),(-18,4.14,1.04,O),(-18.5,2.42,.43,I)]:
    tube(x,0,0,l,r,m,n=32,e=.33)
for j in range(14):
    a=j*pi/7
    bolt(-14.95,13.75*cos(a),13.75*sin(a))
    v=Vector((0,cos(a),sin(a)))
    rod(Vector((-15.8,0,0))+v*8.59,Vector((-15.8,0,0))+v*11.61,.72,S,n=8)
for j in range(13):
    a=pi*.79*j/12+.36
    y,z=17*cos(a),17*sin(a)
    tube(-9,y,z,9.4,1.42,B,n=12)
    tube(-14,y,z,1,1.56,C,n=12)
    tube(-14.58,y,z,.38,.86,O,n=8)
emit('WeaverPack')

# Pyro: straps, twin fuel tanks, regulator assembly and valve wheels.
rail(30,23)
for k in [-1,1]:
    y=k*7.82
    can(-9.86,y,0,7.14,34,A)
    disk(17,2.76,3.56,B,-9.86,y,n=12)
    disk(19.21,3,1.62,S,-9.86,y,n=12)
    disk(20.76,1.5,4.16,O,-9.86,y,n=16,bore=3.18)
    for j in range(3):
        a=j*2*pi/3
        rod((-9.86,y,20.7),(-9.86+3.8*cos(a),y+3.8*sin(a),20.7),.58,B,n=8)
    for j in [-1,1]:
        disk(j*9,2.34,7.57,S,-9.86,y,n=20)
        bolt(-17.51,y,9*j,.61)
    disk(0,7.16,7.25,B,-9.86,y,n=20)
    for j in [-1,0,1]:box(-17.22,y+j*2,0,.62,1.06,5.1,G,.21,0,28)
    hose([(-9,y,17),(-7,k*4,18.3),(-8,k*2,16),(-12,k*1,13),(-13,k*1,3)],.78,C,n=10)
box(-12,0,0,5,5.01,22,O,.82)
ridge(-15.21,0,5.24,3.4,N)
for j in range(5):box(-14.67,0,-2-j*1.56,1.01,2.72,.84,I if j<3 else B,.12)
emit('PyroPack')

# Spy: compact optical countermeasure pack with a split shutter and three sensors.
rail(17,14)
pod([(-11,2.4,3.6),(-6.7,4.28,9.81),(5,4.12,10.77),(9.5,2.14,6.78)],O,-6.67)
for k in [-1,1]:
    rod((-10.75,0,-8.8),(-10.76,k*8.1,-2.91),.91,A,n=10)
    rod((-10.76,k*8.1,-2.91),(-9.66,k*9.4,5.12),.87,S,n=10)
    ridge(-10.84,k*5.67,2.6,2.22,G)
    for j in range(3):
        box(-11.18,k*(5.8-j*.73),-1-j*1.26,.69,3,.77,S,.13,0,k*14)
ridge(-11.55,0,2.42,3.54,S)
emit('SpyPack')

for key,obj in objects.items():
    pts=[v.co for v in obj.data.vertices]
    if key.endswith('Pack'):
        assert all(-20.1<=v.x<=.01 and abs(v.y)<=19 and abs(v.z)<=23 for v in pts),key
    print(key,len(obj.data.loop_triangles),flush=True)
assert len(manifest)==18
(OUT/'Crew.json').write_text(json.dumps(manifest))


# Matched inspection views. One scene collection per family.
sc.render.engine='CYCLES'
sc.cycles.samples=12
sc.cycles.max_bounces=4
sc.cycles.use_denoising=True
prefs=bpy.context.preferences.addons['cycles'].preferences
try:
    prefs.compute_device_type='OPTIX'
    prefs.get_devices()
    if any(d.type=='OPTIX' for d in prefs.devices):
        for d in prefs.devices:d.use=d.type=='OPTIX'
        sc.cycles.device='GPU'
except TypeError:pass
sc.render.resolution_percentage=100
sc.render.resolution_x=1200
sc.render.resolution_y=720
sc.world=bpy.data.worlds.new('Service bay')
sc.world.color=(.44,.54,.71)
sc.view_settings.look='AgX - Medium High Contrast'
bpy.ops.object.camera_add()
sc.camera=bpy.context.object
sc.camera.data.type='ORTHO'
def look(o,at):
    o.rotation_euler=(Vector(at)-o.location).to_track_quat('-Z','Y').to_euler()
for loc,power,size,c in [((-120,160,160),930000,150,(.96,.91,.84)),((40,-45,150),1180000,150,(.73,.86,1)),((-140,-120,45),750000,100,(.57,.82,1)),((120,-85,80),710000,110,(1,.72,.43))]:
    bpy.ops.object.light_add(type='AREA',location=loc)
    o=bpy.context.object; o.data.energy=power;o.data.shape='DISK';o.data.size=size;o.data.color=c;look(o,(0,0,0))
for o in objects.values():o.hide_render=True
def render(name,eye,aim,width):
    sc.camera.data.ortho_scale=width
    sc.camera.location=eye
    look(sc.camera,aim)
    sc.render.filepath=str(OUT/(name+'.png'))
    bpy.ops.render.render(write_still=True)
bpy.ops.mesh.primitive_plane_add(size=2500,location=(0,0,-19))
floor=bpy.context.object
mat=bpy.data.materials.new('Floor');mat.diffuse_color=(.026,.031,.042,1);mat.roughness=.5
mat.use_nodes=True
mat.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(.012,.019,.027,1)
floor.data.materials.append(mat)
objects['Medic_Action'].hide_render=objects['Medic'].hide_render=False
render('medic-close',(-70,-132,46),(14,0,-1.7),58)
render('medic-mid',(118,172,70),(14,0,-1.7),103)
objects['Medic_Action'].hide_render=objects['Medic'].hide_render=True
objects['Weaver_Action'].hide_render=objects['Weaver'].hide_render=False
render('weaver-close',(100,-147,55),(11,-1,-1.7),66)
render('weaver-mid',(-90,-166,64),(11,-1,-1.7),112)
objects['Weaver_Action'].hide_render=objects['Weaver'].hide_render=True
grenades=['Frag','MIRV','Conc','Napalm','EMP','Detpipe']
floor.location.z=0
for j,key in enumerate(grenades):
    o=objects[key]
    o.location=((j%3-1)*18+(j//3)*4,(.5-j//3)*25,.0)
    o.location.z=-min(v.co.z for v in o.data.vertices)
    o.hide_render=False
    if j!=5:o.rotation_euler.z=-.53
render('ordnance-mid',(10,-121,121),(1,0,6),72)
for j in range(2):
    for k,name in enumerate(grenades):objects[name].hide_render=(j!=k//3)
    render('ordnance'+str(j),(52,-159,58),(j*4,(.5-j)*25,7),57)
for key in grenades:objects[key].hide_render=True
floor.hide_render=True
packs=[name for name in objects if name.endswith('Pack')]
for j,key in enumerate(packs):
    o=objects[key];o.hide_render=False
    o.location=(0,(1.5-j%4)*47,(.5-j//4)*53)
    o.rotation_euler.z=.45
for i in [0,1]:
    for j,key in enumerate(packs):objects[key].hide_render=j//4!=i
    for pair in [0,1]:
        for j,key in enumerate(packs):objects[key].hide_render=j//2!=2*i+pair
        render('pack'+str(i*2+pair),(-210,0,45),(-9,47-94*pair,(.5-i)*53),96)
for key in packs:objects[key].hide_render=False
render('packs-mid',(-280,0,55),(-9,-3,0),199)
for j,key in enumerate(grenades):
    o=objects[key];o.hide_render=False
    o.location=(0,63-25*j,-67)
objects['Medic_Action'].hide_render=objects['Medic'].hide_render=False
objects['Medic_Action'].location=objects['Medic'].location=(0,-17,75)
objects['Medic_Action'].rotation_euler.z=objects['Medic'].rotation_euler.z=pi*.5
objects['Weaver_Action'].hide_render=objects['Weaver'].hide_render=False
objects['Weaver_Action'].location=objects['Weaver'].location=(0,-18,-104)
objects['Weaver_Action'].rotation_euler.z=objects['Weaver'].rotation_euler.z=pi*.5
sc.camera.data.ortho_scale=345
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Crew.blend'),compress=True)

