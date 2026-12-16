"""Four original Relay class collectors. Run via RelayFour.ps1 in a new Blender process."""
import sys
sys.dont_write_bytecode = True
import json
import traceback
from hashlib import sha256
from math import cos, sin, tau
from pathlib import Path
import bpy
from mathutils.bvhtree import BVHTree
sys.path.insert(0, str(Path(__file__).resolve().parent))
import Forge as f
from Forge import clip, disk, slab
from Fixed import collar, pivots, swift, bastion
from Salt import both, inspect, sweep, turn
from Circuit import export, jewel, loft, tracks
from SaltSix import project


def mender():
    # White porcelain arms carry two resonators on each side. The inner pair
    # cradles the orbit while the outer pair rises above the glowing jade tips.
    for a in (-63,145):
        tracks(a,a+98,1.43)
    both([(3.73,-6.89),(6.11,-6.92),(10.98,-2.51),(11.47,2.51),(9.22,3.54),
          (6.03,2.63),(6.07,-1.43),(5.33,-3.63)],-2.21,2.41,'Signal',.31,3)
    both([(5.31,-5.97),(7.51,-5.44),(10.93,-2.59),(11.35,.45),
          (10.34,1.87),(8.17,.12),(7.34,-2.76)],-2.63,2.94,'Enamel',.37,3)
    for i in range(2):
        x=6.83+3.79*i
        h=8.83+3.49*i
        # Mirror-cut handles with a wide sound slot between the ceramic leaves.
        both(clip(x,h*.5,2.45,h,.93),-1.82,2.07,'Enamel',.29,3)
        both(clip(x,h*.53,1.37,h*.72,.56),1.92,2.34,'Obsidian',.15)
        both(clip(x,h*.55,.64,h*.55,.31),2.25,2.56,'Ion',.14)
        both(clip(x,h*.53,1.13,h*.68,.52),-2.12,-1.74,'Signal',.145)
        both(clip(x,h*.52,.57,h*.47,.26),-2.34,-2,'Ion',.12)
        both(clip(x,h-1.36,2.86,.69,.31),-2.08,2.56,'Titanium',.16)
        for s in (-1,1):
            jewel(s*x,h,1.41,2.57,12,1.16,90)
    # A pair of leaf-shaped pulse indicators nest between the lower stems.
    both([(7.68,1.74),(7.86,3.35),(9.23,5.25),(9.07,3.11)],
         -1.44,1.63,'Ion',.15)
    both(clip(7.16,-4.57,.66,3.48,.31,.85),2.77,3.23,'Signal',.14)
    pivots(9.01,-1.73,2.91,1.23)


def anchor():
    # Broad brass drum with high-relief segmented hoops, a shadow gap around
    # the light guide, and recessed tuning pins on the eight raised ribs.
    for a in (0,90,180,270):
        tracks(a-44,a+44,2.02,'Titanium')
    for i in range(8):
        a=i*45
        def panel(points,*args):
            slab(turn(points,a),*args)
        slab(sweep(7.64,11.53,a-22.45,a+22.45,5),-3.14,3.31,'Signal',.19,1)
        for side in (-1,1):
            slab(sweep(8.41,9.22,a-21.5,a+21.5,5),3.07,3.53,'Obsidian',.12,1,side)
            slab(sweep(8.56,9.01,a-20.8,a+20.8,5),3.44,3.72,'Ion',.088,1,side)
        slab(sweep(10.8,11.86,a-22.36,a+22.36,6),-3.56,3.78,'Obsidian',.195,1)
        panel(clip(10.36,0,4.19,2.41,.62),-3.73,3.85,'Signal',.23)
        panel(clip(10.36,0,2.95,1.57,.55),3.73,4.12,'Titanium',.15,1)
        panel(disk(10.36,0,.53,8),4.02,4.33,'Carbon',.075,1)
        panel(disk(10.36,0,.31,6),4.26,4.47,'Ion',.065,1)
    # Shoulder pads are slightly swept below the drum, creating a shield shape.
    both([(9.95,6.84),(12.17,6.84),(14.18,3.87),(14.18,-1.95),
          (10.04,-7.47),(5.28,-9.47),(8.74,-5.14),(11.29,.52)],
         -3.13,3.19,'Titanium',.39,3)
    both([(11.26,6.13),(13.68,3.59),(13.55,-1.48),(11.52,-4.42),
          (12.24,-.21),(12.12,3.77)],-3.44,3.59,'Signal',.24)
    for i in range(3):
        both(clip(12.91,2.51-i*1.18,1.44,.64,.24),-3.67,3.83,
             'Enamel' if i==1 else 'Ion',.14)


def kite():
    # Twin delta sails. Each four-sided panel is folded over a distinct ridge.
    # The narrow split tail continues below the lower arms in a separate plane.
    for a in (-62,140):
        tracks(a,a+102,1.27)
    for side in (-1,1):
        outline=[(6.11,2.76),(9.41,12.83),(14.31,4.18),(7.35,-3.11)]
        pivot=(9.71,4.93)
        rings=[]
        # Keep each sail closed. Shallow chamfers transition into a fabric ridge.
        for k,depth in ((.18,-2.61),(.94,-1.21),(1.,-.87),(1.,.78),(.95,1.08),(.21,3.18)):
            rings.append([(side*(pivot[0]+k*(x-pivot[0])),-depth,pivot[1]+k*(z-pivot[1]))
                          for x,z in (outline if side<0 else reversed(outline))])
        loft(rings,lambda j,i: 'Ion' if j in (0,4) and i in (0,2) else
             'Signal' if j in (0,4) else 'Obsidian' if j==2 else 'Titanium')
        jewel(side*9.71,4.93,1.08,3.67,4,1.33,81)
    both([(6.23,2.33),(9.36,12.13),(9.52,9.41),(7.28,.91)],
         -1.04,1.44,'Enamel',.139)
    both([(7.23,-.99),(13.48,2.96),(12.16,-1.31),(8.07,-6.82),(8.69,-3.37)],
         -1.32,1.66,'Signal',.22)
    both([(9.07,-1.12),(12.75,2.04),(11.29,-1.36),(8.74,-4.81)],
         1.48,1.96,'Obsidian',.11)
    both([(9.68,-1.35),(12.25,1.35),(10.84,-1.67),(9.34,-3.53)],
         1.89,2.17,'Ion',.071)
    both(clip(6.14,-4.58,2.6,5.64,.91,-.64),-2.31,2.49,'Signal',.27)
    both(clip(6.14,-4.58,1.68,4.73,.71,-.64),2.37,2.86,'Enamel',.18)
    both(clip(6.14,-4.58,.84,3.26,.38,-.64),2.72,3.09,'Ion',.135)
    pivots(7.56,-1.47,2.54,1.11)


def weaver():
    # Rectangular open loom. Four light filaments on each side wind alternately
    # toward and away from the camera. They never cross the animated aperture.
    for side in (-1,1):
        for k in range(4):
            rings=[]
            for j in range(43):
                t=j/42
                phase=1.25*tau*t+k*tau/4
                x=side*(8.66+1.57*sin(phase))
                depth=1.21*cos(phase)
                radius=.25 if k%2 else .38
                rings.append([(x+radius*cos(i*tau/8),depth+radius*sin(i*tau/8),
                               -5.15+14.16*t) for i in range(8)])
            loft(rings,lambda j,i: 'Ion' if k%2 else 'Signal' if i%4 else 'Titanium')
    both(clip(11.54,1.68,1.38,16.21,.58),-1.18,1.28,'Titanium',.26)
    both(clip(11.54,1.68,.84,13.37,.37),-1.39,1.56,'Signal',.14)
    for z in (-5.37,8.88):
        both(clip(9.04,z,7.12,3.36,.96),-2.89,3.04,'Obsidian',.33)
        both(clip(9.04,z,6.32,2.59,.76),-3.16,3.41,'Signal',.205)
        both(clip(9.04,z,3.92,1.66,.48),-3.38,3.61,'Enamel',.16)
        both(clip(9.04,z,2.95,.64,.25),-3.56,3.85,'Ion',.12)
        for dx in (-2.31,2.31):
            both(clip(9.04+dx,z,.56,3.74,.21),-2.69,3.19,'Titanium',.14)
    both(clip(5.73,-6.24,5.62,2.61,.54,.62),-1.92,2.41,'Signal',.26)
    # Taut upper warp with a floating diamond shuttle and five ivory teeth.
    for z in (7.35,9.33):
        slab(clip(0,z,14.47,.76,.29),-1.08,1.16,'Titanium',.14)
    for x in (-4.44,-2.22,0,2.22,4.44):
        slab(clip(x,9.47,1.13,4.76,.45),-.61,.71,'Enamel',.14)
        slab(clip(x,11.08,.65,1.34,.26),-.84,.92,'Ion',.076)
    jewel(0,9.39,2.68,3.61,4,1.31,90)


forms=[
    ('Mender',[.12,.63,.44],[.16,1.,.66],mender),
    ('Anchor',[.68,.35,.071],[1.,.54,.09],anchor),
    ('Kite',[.53,.65,.76],[.52,.83,1.],kite),
    ('Weaver',[.33,.068,.64],[.72,.22,1.],weaver),
]


def build(name,tint,light,draw):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.unit_settings.system='METRIC'
    scene.unit_settings.scale_length=.01
    bpy.context.preferences.filepaths.save_version=0
    f.key='SM_'+name
    f.vertices.clear()
    f.faces.clear()
    f.indices.clear()
    f.paints['Ion']=(light,.10,.19,3.2)
    f.paints['Signal']=(tint,.67 if name in ('Anchor','Kite') else .32,.28,0)
    collar()
    grip=tuple(f.vertices)
    draw()
    assert tuple(f.vertices[:len(grip)])==grip
    f.vertices[:]=[(y,-x,z) for x,y,z in f.vertices]
    ob=f.assemble()
    inspect(ob)
    mesh=f.bmesh.new()
    mesh.from_mesh(ob.data)
    assert all(e.is_manifold and e.is_contiguous for e in mesh.edges)
    mesh.free()
    mask=project(ob)
    export(ob)
    bpy.ops.wm.save_as_mainfile(filepath=str(f.out/(name+'.blend')))
    return mask


def reference(draw):
    # Sample the existing courier and warden in memory at the same camera
    # position. No changes to their original exports, paints or source files.
    f.vertices.clear()
    f.faces.clear()
    f.indices.clear()
    collar()
    draw()
    tree=BVHTree.FromPolygons([(y,-x,z) for x,y,z in f.vertices],f.faces,all_triangles=True)
    return {(y,z) for y in range(-44,45) for z in range(-18,44)
            if tree.ray_cast((-11,y/3,z/3),(1,0,0))[2] is not None}


if __name__=='__main__':
    if not bpy.app.background: raise RuntimeError('Use RelayFour.ps1 in Blender background mode')
    f.out=f.out/'RelayFour'
    f.out.mkdir(exist_ok=True)
    f.log=f.out/'Build.log'
    f.log.write_text('')
    try:
        masks={row[0]:build(*row) for row in forms}
        hashes={path.name:sha256(path.read_bytes()).hexdigest() for name in masks for path in
                (f.out/(name+'.json'),f.out/('SM_'+name+'.fbx'))}
        masks.update(Swift=reference(swift),Bastion=reference(bastion))
        score,x,y=max((len(a&b)/len(a|b),x,y)
                      for x,a in masks.items() for y,b in masks.items() if x<y)
        f.say(f'Maximum silhouette overlap across six roles {score:.3f} ({x}, {y})')
        assert score<.85
        (f.out/'Source.json').write_text(json.dumps(hashes,indent=2))
        f.say('RELAYFOUR ready')
    except Exception:
        f.say(traceback.format_exc())
        raise
