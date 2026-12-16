"""Five original fixed-playlist collectors, in centimetres. Use Fixed.ps1."""
import sys
sys.dont_write_bytecode = True
from pathlib import Path
import json
import struct
import traceback
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
import Forge as f
from Forge import bpy, clip, disk, slab
from Salt import both, inspect, sweep, turn


def collar():
    # Recessed cell gauge and alternating compression bands. Keep the core clear.
    slab(clip(0,-12.54,6.12,10.61,1.46),-3.42,3.45,'Carbon',.51,3)
    for j in range(4):
        slab(clip(0,-17.12+1.1*j,6.58,.94,.32),-3.63,3.94,'Obsidian',.27)
    slab(clip(0,-13.11,6.79,.73,.22),-3.74,4.01,'Titanium',.17)
    slab(clip(0,-12.54,6.46,.49,.17),-3.55,3.88,'Ion',.13)
    slab(clip(0,-10.61,7.01,3.29,.67),-3.82,4.04,'Signal',.42,3)
    slab(clip(0,-10.6,5.69,2.21,.6),3.84,4.31,'Titanium',.16)
    slab(clip(0,-10.6,5.13,1.72,.42),4.22,4.53,'Carbon',.12)
    for i in range(-3,4):
        slab(clip(.64*i,-10.61,.36,1.03-.11*abs(i),.12,-.18),
             4.43,4.71,'Ion' if i<2 else 'Obsidian',.068,1)
    slab(sweep(5.96,8.97,190,350,20),-2.78,2.88,'Obsidian',.31)
    slab(sweep(6.06,7.71,195,345,19),2.69,3.21,'Titanium',.17)
    slab(sweep(6.29,6.91,197,343,18),3.08,3.46,'Ion',.095)
    slab(clip(0,-8.43,6.21,2.34,.61),-3.43,3.82,'Enamel',.33)
    both(clip(1.92,-8.41,1.29,.36,.14),3.74,4.02,'Obsidian',.1)
    slab(clip(0,-8.41,1.28,1.28,.19,.7854),3.68,4.11,'Ion',.17)


def pivots(x,z,depth,scale=1):
    for r,n,low,high,mat in ((1.28,12,-.18,.18,'Carbon'),(1.05,12,.09,.38,'Titanium'),
                             (.77,8,.32,.51,'Obsidian'),(.41,6,.45,.63,'Ion')):
        both(disk(x,z,r*scale,n),depth+low,depth+high,mat,.068)


def lance():
    # Twin violet tuning arches. A visible air gap separates each porcelain tip
    # from its concentric light guide. The center is intentionally open at the top.
    both(sweep(5.97,8.19,-58,77,17),-2.35,2.63,'Obsidian',.25)
    both(sweep(6.14,6.61,-52,71,16),2.52,2.94,'Ion',.12)
    both(sweep(6.94,7.66,18,75,9),2.52,3.13,'Titanium',.15)
    both([(5.03,-6.27),(7.11,-6.23),(10.04,-.37),(8.98,5.4),
          (5.62,11.37),(4.08,12.19),(6.59,4.17),(7.22,1.04)],
         -2.02,2.89,'Signal',.28,3)
    both([(8.41,.7),(8.02,5.02),(4.99,11.22),(5.67,12.65),
          (9.27,6.18),(10.36,2.76),(10.21,1.03)],-2.31,3.37,'Enamel',.23,3)
    both([(8.98,1.48),(8.49,5.11),(5.98,10.45),(6.8,9.96),
          (9.13,5.51),(9.78,1.52)],3.27,3.68,'Ion',.10)
    both([(3.11,6.57),(2.77,11.54),(3.41,10.63),(4.43,6.26)],
         -.56,.88,'Titanium',.17)
    both(clip(3.46,8.71,.41,3.32,.17,.139),.76,1.12,'Ion',.076)
    both(clip(7.84,-2.12,3.73,6.22,.98,-.38),-2.94,3.67,'Obsidian',.34,3)
    for j in range(3):
        both(clip(6.28+.29*j,-5.85+.72*j,2.91,.44,.17,-.38),
             3.49,3.93,'Titanium' if j!=1 else 'Ion',.115)
    pivots(8.26,-1.27,3.66,1.17)


def rime():
    # Five exposed crystalline sprigs around a segmented hexagonal snow rosette.
    for angle in (30,90,150,210,330):
        def plate(poly,*args):
            slab(turn(poly,angle),*args)
        slab(sweep(5.99,7.71,angle-29,angle+29,8),-2.47,2.72,'Obsidian',.25)
        slab(sweep(6.12,6.73,angle-26,angle+26,8),2.57,3.02,'Ion',.13)
        plate([(6.91,0),(8.3,-1.86),(10.79,-1.31),(13.04,0),(10.79,1.31),(8.3,1.86)],
              -2.28,3.06,'Signal',.27,3)
        for s in (-1,1):
            plate([(7.52,s*.77),(8.33,s*2.39),(11.97,s*3.55),
                   (10.46,s*1.84),(8.66,s*.53)],-1.53,2.12,'Enamel',.21)
            plate([(8.56,s*1.52),(9.13,s*2.16),(10.98,s*2.98),
                   (10.04,s*2.03)],2.01,2.39,'Ion',.084)
        plate([(7.58,0),(8.75,-1.01),(11.76,0),(8.75,1.01)],2.93,3.39,'Titanium',.13)
        plate([(8.01,0),(8.84,-.59),(11.14,0),(8.84,.59)],3.26,3.68,'Ion',.12)
        plate(clip(7.4,0,.71,2.64,.24),2.99,3.46,'Enamel',.14)
    both(clip(4.67,-6.35,1.97,3.17,.43,-.51),-2.73,3.41,'Signal',.27)


def surge():
    # A tilted, asymmetric purple loop with stepped lime pulse traces.
    for a in (10,130,250):
        slab(sweep(5.99,8.22,a-59,a+59,15),-2.17,2.51,'Obsidian',.19)
        slab(sweep(6.14,6.72,a-55,a+55,14),2.41,2.93,'Ion',.12)
    for a in (0,180):
        def plate(poly,*args):
            slab(turn(poly,a),*args)
        edge=[(4.58,6.09),(9.48,-1.63),(6.97,-1.63),(9.71,-6.97),
              (11.37,-6.97),(10.41,-3.12),(13.09,-3.12),(7.44,6.37)]
        plate(edge,-2.59,3.09,'Signal',.31,3)
        plate([(5.96,5.33),(10.73,-2.13),(8.22,-2.13),(10.04,-6.25),
               (10.74,-6.25),(9.41,-2.82),(12.12,-2.82),(7.,5.33)],
              2.97,3.57,'Carbon',.14)
        plate([(6.35,5.02),(11.08,-2.29),(8.61,-2.29),(10.22,-5.91),
               (10.55,-5.91),(9.09,-2.66),(11.84,-2.66),(6.87,5.02)],
              3.51,3.84,'Ion',.067)
        plate(clip(5.79,5.82,3.42,4.01,.65,-.68),-2.98,3.61,'Enamel',.37,3)
        for i in range(-1,2):
            plate(clip(5.79+i*.53,5.82+i*.65,2.21,.45,.17,-.68),
                  3.48,3.88,'Carbon' if i else 'Ion',.1)
    for i in range(3):
        x=-3.91+3.17*i
        z=9.67+.74*i
        slab(clip(x,z,2.58,4.33,.56,-.38),-1.98,2.91,'Signal',.31,3)
        slab(clip(x,z,1.87,3.46,.5,-.38),2.71,3.34,'Titanium',.19)
        slab(clip(x,z,.89,2.51,.29,-.38),3.19,3.61,'Ion',.145)


def swift():
    # Courier wings. Long tapered feathers leave an open V against the sky.
    both(sweep(5.94,7.49,-67,36,13),-1.97,2.36,'Titanium',.24)
    both(sweep(6.11,6.63,-61,32,12),2.22,2.77,'Ion',.13)
    for i in range(3):
        def feather(poly,*args):
            both([(x-i*.81,z-2.68*i) for x,z in poly], *args)
        front=2.58-.32*i
        feather([(6.41,2.36),(8.88,5.62),(14.28,8.22),(12.08,4.93),
                 (9.66,3.47),(8.28,1.21)],-1.86+.28*i,front,'Signal',.26,3)
        feather([(7.01,2.47),(9.03,5.28),(13.39,7.43),(11.74,5.33),
                 (9.38,4.05),(8.09,1.92)],front-.16,front+.37,'Enamel',.17,3)
        feather([(8.53,2.06),(9.72,3.61),(12.01,5.02),(11.01,3.79),
                 (9.8,3.04),(9.,1.71)],front-.4,front+.19,'Ion',.102)
    both([(3.33,-7.84),(6.51,-7.06),(9.54,-1.82),(9.62,3.39),(7.17,4.27),
          (6.15,1.19),(6.29,-1.57)],-2.61,3.33,'Obsidian',.31,3)
    both(clip(6.39,-4.41,2.52,4.81,.71,-.57),3.16,3.66,'Signal',.22)
    for i in range(3):
        x,z=5.77+.61*i,-5.41+.96*i
        both(turn_and_shift([(-1.,.08),(0,.81),(1.,.08),(1.,-.46),(0,.17),(-1.,-.46)],
                            -32,x,z),3.54,3.99,'Ion',.098)
    pivots(7.98,1.54,3.32,1.15)


def turn_and_shift(poly,degrees,x,z):
    return [(x+u,z+v) for u,v in turn(poly,degrees)]


def bastion():
    # Warden parapet. Wide bronze buttresses and twin square amber seals.
    both(sweep(5.95,8.45,-65,56,16),-2.83,3.08,'Titanium',.27)
    both(sweep(6.12,6.65,-56,53,14),2.92,3.43,'Ion',.13)
    both([(4.62,-6.59),(7.41,-8.37),(11.51,-5.46),(11.51,7.31),
          (9.23,9.37),(5.96,9.37),(5.96,-1.91)],-3.24,3.42,'Obsidian',.41,3)
    slab(clip(0,7.37,16.57,2.63,.53),-2.11,2.99,'Carbon',.32)
    slab(clip(0,7.41,14.09,1.46,.33),2.82,3.31,'Signal',.21)
    slab(clip(0,7.41,10.71,.55,.16),3.22,3.61,'Ion',.087)
    slab(clip(0,8.16,3.87,3.72,.58),-2.93,3.64,'Titanium',.31)
    slab(clip(0,8.16,3.13,2.81,.39),3.51,3.93,'Carbon',.16)
    for x in (-.78,.78):
        slab(clip(x,8.16,.89,1.82,.18),3.8,4.18,'Ion',.115)
    both(clip(8.69,5.28,5.38,9.61,.85),-3.48,3.72,'Signal',.38,3)
    both(clip(8.71,8.73,5.93,3.19,.54),-3.82,4.04,'Enamel',.36,3)
    both(clip(8.71,8.65,3.98,1.04,.32),3.92,4.22,'Carbon',.11)
    both(clip(8.71,8.65,3.19,.46,.18),4.13,4.41,'Ion',.08)
    both(clip(8.73,3.68,4.27,5.24,.83),3.58,4.01,'Titanium',.18)
    both(clip(8.73,3.69,3.61,4.64,.66),3.91,4.22,'Obsidian',.14)
    for x in (8.05,9.38):
        both(clip(x,3.68,.86,2.99,.22),4.09,4.49,'Ion',.16)
    both(clip(9.29,-2.67,5.07,5.86,.97,.26),-3.59,3.86,'Signal',.44,3)
    for j in range(3):
        both(clip(9.56-.26*j,-3.63+.98*j,3.71,.53,.18,.26),
             3.66,4.18,'Carbon',.14)


# Separate coating and dynamic Ion values match ArenaView::Palette.
forms=[
    ('Lance',[.59,.29,1.],[.29,.38,1.],lance),
    ('Rime',[.45,.63,.99],[.10,.84,1.],rime),
    ('Surge',[.32,.085,.88],[.45,1.,.038],surge),
    ('Swift',[.22,.39,.47],[.02,.95,.66],swift),
    ('Bastion',[.64,.34,.12],[1.,.68,.12],bastion),
]

def check_fbx():
    # Check the actual Blender binary export, including per-face slot assignments.
    data=(f.out/(f.key+'.fbx')).read_bytes()
    manifest=json.loads((f.out/(f.key[3:]+'.json')).read_text())
    assert data.startswith(b'Kaydara FBX Binary')
    for name in manifest['materials']:
        assert name.encode()+b'\x00\x01Material' in data
    def array(key,fmt):
        j=data.index(key+fmt)+len(key)+1
        count,compressed,size=struct.unpack_from('<III',data,j)
        buf=data[j+12:j+12+size]
        return struct.unpack('<'+str(count)+fmt.decode(),zlib.decompress(buf) if compressed else buf)
    verts=array(b'Vertices',b'd')
    indices=array(b'PolygonVertexIndex',b'i')
    materials=array(b'Materials',b'i')
    assert len(indices)==manifest['triangles']*3 and all(v<0 for v in indices[2::3])
    assert len(materials)==manifest['triangles'] and set(materials)==set(range(6))
    bounds=[max(verts[i::3])-min(verts[i::3]) for i in range(3)]
    assert all(abs(a-b)<.01 for a,b in zip(bounds,manifest['cm']))
    f.say(f'{f.key} FBX validated')


def build(label,color,light,shape):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.world=bpy.data.worlds.new('Night')
    scene.world.use_nodes=True
    scene.unit_settings.system='METRIC'
    scene.unit_settings.scale_length=.01
    bpy.context.preferences.filepaths.save_version=0
    f.key='SM_'+label
    f.vertices.clear()
    f.faces.clear()
    f.indices.clear()
    f.paints['Ion']=(light,.1,.19,3.2)
    f.paints['Signal']=(color,.32,.28,0)
    collar()
    shape()
    # Same +X orientation, pivot and radial clearance as the nine base shells.
    f.vertices[:]=[(y,-x,z) for x,y,z in f.vertices]
    ob=f.assemble()
    inspect(ob)
    f.export(ob)
    check_fbx()
    f.turntable(ob,scene,False)


if __name__=='__main__':
    if not bpy.app.background:
        raise RuntimeError('Use Fixed.ps1 with Blender background mode')
    f.out=f.out/'Fixed'
    f.out.mkdir(exist_ok=True)
    f.log=f.out/'Build.log'
    f.log.write_text('')
    try:
        for row in forms:
            build(*row)
        f.say('FIXED ready')
    except Exception:
        f.say(traceback.format_exc())
        raise
