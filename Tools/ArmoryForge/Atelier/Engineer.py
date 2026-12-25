"""Engineer deployables. Blender cm, +X forward, each file at its mechanical pivot."""
import sys, os, json, math, bpy
from pathlib import Path
from math import sin,cos,pi
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).parent))
import BuildArsenal as af
from BuildArsenal import box,tube,hull,rod,loft,OUT,O,S,N,B,C,G,D,A,I,W,L
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.unit_settings.system='METRIC'
sc.unit_settings.scale_length=.01
(OUT/'FBX').mkdir(exist_ok=True)
af.finishes[A]=((.70,.042,.015),.41,.29)
af.finishes[I]=((.05,.8,1.),.1,.2)
materials={}
for name,(color,metal,rough) in af.finishes.items():
    m=bpy.data.materials.new(name)
    m.use_nodes=True
    bs=m.node_tree.nodes.get('Principled BSDF')
    bs.inputs['Base Color'].default_value=(*color,1)
    bs.inputs['Metallic'].default_value=metal
    bs.inputs['Roughness'].default_value=rough
    if name==I:
        bs.inputs['Emission Color'].default_value=(*color,1)
        bs.inputs['Emission Strength'].default_value=4
    materials[name]=m
manifest=[]
parts={}
def start():af.dest=af.Geometry()
def finish(key):
    label='SM_Rig_'+key
    obj=af.dest.object(label,materials)
    manifest.append(af.fbx([obj],label))
    parts[key]=obj
def disk(z,h,r,m,hole=0,x=0,y=0,n=48):
    tube(x,y,z,h,r,m,hole,n,'Z',.17)
def radial(a,r,z):
    return (r*cos(a),r*sin(a),z)
def arc(z,h,ri,ro,a,b,m):
    loft([[(r*cos(t),r*sin(t),v) for r,v in [(ri,z),(ro,z),(ro,z+h),(ri,z+h)]]
          for t in [a+(b-a)*i/12 for i in range(13)]],m,.11)
def ringbolts(z,r,n):
    for j in range(n):
        x,y,_=radial(j*2*pi/n,r,z)
        disk(z,.7,.88,N,x=x,y=y,n=6)
start()
# Outriggers, telescoping cylinders, armored rotating collar
for j in range(4):
    a=pi*(.25+j*.5)
    x,y,_=radial(a,35,0)
    disk(2,4,7.8,G,x=x,y=y,n=12)
    disk(5,3,6.5,S,x=x,y=y,n=12)
    disk(7,2,4,A,x=x,y=y,n=12)
    rod(radial(a,35,8),radial(a,23,18),4.8,O,n=8,e=.6)
    rod(radial(a,28,14),radial(a,12,27),5.5,A,n=8,e=.7)
    for k in [-1,1]:
        v=Vector((-sin(a)*k*5.6,cos(a)*k*5.6,1))
        rod(Vector(radial(a,15,21))+v,Vector(radial(a,33,7))+v,1.25,N)
        rod(Vector(radial(a,15,21))+v,Vector(radial(a,25,13))+v,1.75,O)
for z,h,r,m in [(13,8,13,O),(17,2,16,S),(22,8,17,G),(27,4,19,S),(30,2,19,B),(32,2,18,O),
                (36,6,16,A),(40,3,17,O),(43,3,15,S),(45,1,14,I),(47,2,15,O)]:
    disk(z,h,r,m)
ringbolts(29,17,10)
for j in range(12):
    a=pi*j/6
    arc(34,4,15,16.6,a,a+.19,O)
finish('Stand')
start()
disk(2,4,19,O)
disk(4,2,17,A)
for k in [-1,1]:
    y=k*17
    box(0,y,15,15,5,26,S,1.5)
    tube(0,y,25,6,9.6,O,axis='Y',n=40,e=.45)
    for r,d,m in [(8,3,A),(5.3,4,S),(4.5,5,G),(2.7,5.5,B),(1,6,I)]:
        tube(0,k*19.5,25,d,r,m,axis='Y',n=32,e=.15)
    for j in range(6):
        a=j*pi/3
        tube(6.7*cos(a),k*21,25+6.7*sin(a),1,.59,N,n=6,axis='Y')
finish('Cradle')
start()
hull([(-24,0,9,7),(-19,0,14,11),(6,0,14,11),(15,0,11,8)],O,.76)
hull([(-23,6,9,4),(-16,8,14.6,6),(4,8,14.6,6),(13,5,11,4)],A,.62)
for k in [-1,1]:
    for j in range(5):box(-17+2.5*j,11*k,13.9,1.28,4,.46,G,.14)
    tube(-16,k*12,-1,4.4,7.4,S,axis='Y',e=.35)
    tube(-16,k*14,-1,1.5,6,O,axis='Y')
    tube(-16,k*15,-1,.82,4.8,B,3.9,axis='Y')
    for j in range(4):box(-24,k*5,4-j*2,.9,6,1,G,.22)
box(1,0,15.8,18,12,5,S,1.1)
box(6,0,18.8,14,10,6,G,1.15)
for k in [-1,1]:
    tube(13,k*2.3,19,2,1.97,N)
    tube(14,k*2.3,19,1,1.52,L)
    tube(14.6,k*2.3,19,.55,.99,I)
tube(6,0,-9,20,2.2,O)
tube(16,0,-9,2,1.45,I)
finish('Receiver')
start()
for x,l,r,m in [(2,9,6,O),(6,3,5.7,S),(9,3,4,B),(19,19,3.3,S),(28,6,4.4,O)]:
    tube(x,0,0,l,r,m,n=32,e=.22)
for j in range(6):tube(12+j*1.9,0,0,.95,3.82,O)
tube(32,0,0,3,4,S,2.64,n=32)
tube(31.5,0,0,3,2.6,D,1.8)
finish('Cannon')
start()
for x,l,r,m in [(0,8,6.75,S),(5,3,6.2,O),(7,1,6.3,B),(10,3,5.75,O),(22,2.4,6.05,S),(24,1,6.1,A),(29,3,5.95,O)]:
    tube(x,0,0,l,r,m,n=32,e=.16)
for j in range(5):
    t=j*pi*2/5
    y,z=3.93*sin(t),3.93*cos(t)
    tube(19,y,z,27,1.5,S,n=16)
    tube(32,y,z,3,1.68,N,1.08,n=16)
    tube(32,y,z,2.8,1.08,D,.7,n=16)
tube(32,0,0,3,1.73,B,n=8)
finish('Rotary')
start()
for k in [-1,1]:
    y=k*12
    box(-7,y,14,11,5,8,S,.7)
    mark=len(af.dest.v)
    hull([(-21,20,4.8,4),(-18,20,7.3,5.7),(6,20,7.3,5.7),(9,20,6.6,5)],A,.45)
    # offset the two independent armored pod housings
    for n in range(mark,len(af.dest.v)):
        x,b,z=af.dest.v[n]; af.dest.v[n]=(x,b+y,z)
    for d in [-3.05,3.05]:
        tube(9,y+d,20,5,2.96,O,2.23)
        tube(10,y+d,20,2.3,2.21,N,1.91)
        tube(10,y+d,20,2.1,1.9,D)
        tube(10.5,y+d,20,1.4,1.15,C)
    box(-6,y+k*7.25,20,19,1,6.2,O,.4)
    box(-5,y+k*7.76,20,12,.24,3.5,G)
    for x in (-14,2):tube(x,y+k*7.86,20,.5,.72,N,n=6,axis='Y')
    for j in range(4):box(-9+j*2.4,y+k*8,20,1,.5,2.8,I if j==0 else S)
    for j in range(4):box(-15+3*j,y,25.7,1.4,8,.63,O,.17)
finish('Pods')
start()
# twin pressure flasks and an inset service terminal
for z,h,r,m in [(3,6,30,G),(7,5,29,S),(10,2,27,A),(12,2,27,O),(14,1,26,I)]:
    disk(z,h,r,m,hole=24 if m==I else 0,n=12)
disk(14.2,1,23.8,O,n=12)
box(-4,0,40,33,43,58,O,3.5)
for k in [-1,1]:
    y=k*22
    for z,h,r,m in [(20,9,8,O),(39,36,7,S),(54,6,8,B),(61,9,6,O),(67,4,4.4,N),(69,3,3,C)]:
        disk(z,h,r,m,x=-5,y=y,n=24)
    for z in (26,46):disk(z,3,7.65,A,x=-5,y=y,n=24)
    box(2.1,y,36,1.4,3.6,14,G,.4)
    box(3,y,37,1,1.5,11,I)
    rod((-5,y,69),(-5,k*8,69),1.6,C)
    box(13,k*17.5,40,9,6,52,A,1.8)
    for z in range(22,59,9):tube(18,k*17.5,z,1,1,N,n=6)
box(14,0,50,10,29,28,S,2.6)
box(19,0,50,3,26,25,G,1)
box(21,0,50,2,23,22,L,.75)
box(22,0,50,1.35,15,4.7,I)
box(22,0,50,1.36,4.7,15,I)
box(13,0,26,10,30,17,G,1.2)
for j in range(5):box(18,0,21+j*2.5,2,24,1.2,S,.32)
box(-2,0,69,38,34,6,A,2)
for j in range(6):box(-12+j*4,0,72,2,15,.65,G)
finish('Station')
start()
disk(2,4,39,G)
disk(4.5,3.5,38,S)
disk(7,3,33,O)
disk(8,2,26,S)
disk(9,2,23,G)
for j in range(8):
    a=j*pi/4
    arc(6,4,33.1,38.6,a+.02,a+.76,A)
    arc(8,1.5,27,32,a+.05,a+.71,I)
    arc(10,.9,34.5,37,a+.25,a+.53,O)
ringbolts(10,35,8)
finish('Pad')
for key,k in [('Inbound',1),('Outbound',-1)]:
    start()
    for j in range(4):
        a=j*pi/2
        arc(0,1,17,21,a+.06,a+1.5,B)
    # Three converging vectors versus four expanding vectors, legible at any yaw.
    count=3 if k==1 else 4
    for j in range(count):
        a=j*2*pi/count
        for side in [-1,1]:
            rod(radial(a+.47*side if k==1 else a+.71*side,13 if k==1 else 8,1),radial(a,4 if k==1 else 14,1),1.55,I)
    if k==-1:disk(1,2,3.2,I)
    finish(key)
(OUT/'Engineer.json').write_text(json.dumps(manifest))
for key,obj in parts.items():
    obj.location={'Cradle':(0,0,48),'Receiver':(0,0,73),'Pods':(0,0,73),
                  'Cannon':(13,0,73),'Rotary':(13,-9,73),'Station':(0,95,0),
                  'Pad':(75,75,0),'Inbound':(75,75,10),'Outbound':(75,-75,10)}.get(key,(0,0,0))
parts['Cannon'].hide_render=True
parts['Cannon'].hide_set(True)
def clone(key,at):
    o=parts[key].copy();sc.collection.objects.link(o);o.location=at
clone('Rotary',(13,9,73));clone('Pad',(75,-75,0))
sc.world=bpy.data.worlds.new('Hangar')
sc.world.color=(.33,.39,.53)
sc.render.engine='CYCLES'
sc.cycles.samples=8
sc.cycles.max_bounces=4
sc.cycles.use_denoising=True
sc.render.resolution_percentage=100
sc.render.resolution_x=1024; sc.render.resolution_y=640
bpy.ops.mesh.primitive_plane_add(size=2600,location=(0,0,-.02))
bpy.context.object.data.materials.append(materials[O])
def aim(o,at):o.rotation_euler=(Vector(at)-o.location).to_track_quat('-Z','Y').to_euler()
for loc,power,size,c in [((150,-120,210),1200000,170,(1,.85,.69)),((-110,70,180),1600000,130,(.56,.75,1)),((100,215,150),900000,140,(.81,.91,1))]:
    bpy.ops.object.light_add(type='AREA',location=loc)
    o=bpy.context.object; o.data.energy=power;o.data.shape='DISK';o.data.size=size;o.data.color=c;aim(o,(0,0,42))
bpy.ops.object.camera_add()
sc.camera=bpy.context.object
sc.camera.data.lens=51
for i,(pos,target) in enumerate([((172,-133,124),(0,0,49)),((387,-194,183),(33,15,37)),((169,37,108),(0,94,40))]):
    sc.camera.location=pos;aim(sc.camera,target)
    if not i:bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Engineer.blend'),compress=True)
    sc.render.filepath=str(OUT/f'study{i}.png')
    bpy.ops.render.render(write_still=True)

