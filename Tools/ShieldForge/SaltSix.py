"""Six original Salt tournament collectors. Run via SaltSix.ps1, without a live scene."""
import sys
sys.dont_write_bytecode = True
import json
import traceback
from hashlib import sha256
from math import cos, sin, radians, tau
from pathlib import Path
import bpy
from mathutils.bvhtree import BVHTree
sys.path.insert(0, str(Path(__file__).resolve().parent))
import Forge as f
from Forge import clip, disk, slab
from Salt import both, inspect, saddle, sweep, turn
from Circuit import export, jewel, loft, tracks


def skip():
    # A low six-pocket flywheel. The tilted rim inserts all lean into the spin.
    for i in range(6):
        a = 60*i+2
        tracks(a-29, a+29, 1.50)
        slab(sweep(7.24,9.78,a-35,a+21,10),-1.88,1.98,'Signal',.23)
        slab(sweep(8.88,9.84,a-33,a-5,6),-2.16,2.28,'Titanium',.145)
        slab(sweep(9.12,9.56,a-30,a-8,6),2.14,2.52,'Ion',.094)
        fin = [(6.79,-2.33),(8.52,-.7),(10.28,3.06),(8.36,2.32),(6.83,.44)]
        slab(turn(fin,a),-2.55,2.92,'Signal',.21,3)
        slab(turn([(7.29,-1.65),(8.18,-.49),(9.64,2.53),(8.52,2.11)],a),
             2.79,3.28,'Enamel',.13)
        x,z = turn([(7.58,-.29)],a)[0]
        jewel(x,z,.93,3.56,10)
        # The outboard rim ticks remain readable from the far side.
        for j in range(3):
            slab(turn(clip(8.47,-1.64,.93,.33,.105,.42),a-j*5.4),
                 -2.33,2.49,'Ion' if j==0 else 'Obsidian',.076,1)


def reach():
    # Paired cut-quartz resonators with a single split U, no top bridge.
    for a in (-62,145):
        tracks(a,a+97,1.45)
    both([(3.36,-7.47),(6.08,-6.54),(9.12,-2.18),(8.55,2.91),
          (6.09,2.04),(6.04,-1.56),(4.01,-5.44)],-2.11,2.45,'Signal',.31)
    both(clip(7.79,-1.56,3.93,4.6,.81),-2.52,2.81,'Obsidian',.23)
    both(clip(7.79,.83,3.68,.82,.32),-2.39,2.53,'Titanium',.17)
    for i in range(3):
        both(clip(7.8,-.38-.82*i,2.78-i*.43,.49,.18),2.7,3.08,'Ion',.10)
    for side in (-1,1):
        x=side*7.51
        rings=[]
        for z,r,phase in ((.49,1.23,0),(1.72,1.69,0),(2.11,1.52,.11),
                          (9.98,1.48,.38),(11.65,1.19,.55),(13.81,.46,.71)):
            rings.append([(x+r*cos(a*tau/8+phase),1.29*r*sin(a*tau/8+phase),z) for a in range(8)])
        loft(rings,lambda j,i: 'Ion' if i in (1,5) or j==4 else
             'Titanium' if j==1 else 'Enamel' if i==6 else 'Signal')
        for j in range(2):
            slab(clip(x,2.48+j*.78,3.27,.47,.21),-2.02,2.2,
                 'Enamel' if j else 'Obsidian',.12)
        for j in range(3):
            slab(clip(x+side*1.54,5.16+j*1.03,.49,1.31,.16,-side*.28),
                 -.82,.97,'Ion' if j==1 else 'Titanium',.098)
    both(clip(6.66,-4.64,2.82,1.24,.4,.82),-2.31,2.8,'Enamel',.18)


def fold():
    # Thirteen scalloped copper leaves on a fan of independent articulated pins.
    # Each leaf has an angled ridge with a luminous underside and a silver fold.
    for i in range(-6,7):
        a = 90+i*14.6
        length = 12.35+.25*abs(i)-.86*(i%2)
        step = .36*(i%2)
        def panel(points,lo,hi,paint,bevel):
            slab(turn(points,a),lo+step,hi+step,paint,bevel)
        panel([(6.93,-.8),(length-1.54,-1.6),(length,-.84),(length,.34),
               (length-1.48,1.57),(6.93,.77)],-1.29,1.56,'Signal',.135)
        panel([(7.16,-.62),(length-1.46,-1.49),(length-.81,-1.04),
               (length-1.15,-.49),(7.32,-.19)],1.38,1.93,'Titanium',.087)
        panel([(8.17,.07),(length-.47,-.15),(length-1.64,.84),(8.64,.57)],
              1.47,1.81,'Ion',.075)
        panel(clip(length-1.83,.02,.67,2.05,.18,-.23),-1.48,-1.18,'Ion',.075)
        if i%2==0:
            panel(clip(length-.64,-.21,.73,1.31,.24),-1.57,1.89,'Enamel',.12)
    for a in (0,90):
        tracks(a-1,a+91,1.86)
    for side in (-1,1):
        tracks(174 if side<0 else -62,242 if side<0 else 6,2.13)
        x=side*8.47
        slab(clip(x,-1.38,4.48,6.25,1.64,-side*.32),-2.41,2.68,'Signal',.32)
        slab(disk(x,-1.38,2.43,16),-2.86,3.13,'Obsidian',.23)
        jewel(x,-1.38,1.87,3.66,12)
        for i in (-1,0,1):
            slab(clip(x+i*.71,-1.38,.37,1.32-.32*abs(i),.12,.19),3.53,3.94,'Ion',.09)


def bell(x,z,scale,tilt):
    # Turned bell profile includes a rolled rim, inner wall, recessed cap and bead.
    profile=[(.4,1.98),(.64,-1.06),(1.76,-2.25),(2.34,-2.36),(2.58,-2.1),
             (2.55,-1.8),(2.21,-1.66),(1.89,-.84),(1.58,.98),(1.16,1.62),
             (.76,1.82),(.73,2.27),(.56,2.49)]
    coats=['Carbon','Titanium','Ion','Titanium','Ion','Obsidian','Signal',
           'Signal','Signal','Enamel','Titanium','Ion','Titanium']
    rings=[]
    for r,h in profile:
        ring=[]
        for i in range(20):
            a=i*tau/20
            u,v=turn([(r*cos(a),h)],tilt)[0]
            ring.append((x+scale*u,scale*r*sin(a),z+scale*v))
        rings.append(ring)
    loft(rings,lambda j,i:'Ion' if j==7 and i%5==0 else coats[j])
    u,v=turn([(0,-2.40)],tilt)[0]
    jewel(x+scale*u,z+scale*v,.69*scale,.81*scale,10)


def chime():
    # Five bells hang from a bent mint rail. Distinct offset heights read in profile.
    for a in (-60,30,120,210):
        tracks(a+1,a+89,1.27)
    both([(4.92,5.34),(5.81,7.23),(9.34,8.29),(11.97,7.19),
          (12.47,6.32),(10.97,5.86),(8.42,6.73)],-1.32,1.69,'Titanium',.19)
    for sign in (-1,1):
        bell(sign*10.73,3.71,1.21,sign*13)
        bell(sign*9.16,-2.69,.96,-sign*9)
        jewel(sign*6.31,5.86,1.47,2.33,10)
        jewel(sign*9.44,6.83,.76,1.61,8)
    bell(0,10.25,1.28,0)
    # Pearl dots above each bow and a ceramic twin cradle below it.
    both(clip(6.88,-4.65,2.1,4.54,.67,-.79),-2.71,2.83,'Signal',.21)
    both(clip(6.88,-4.65,1.36,3.68,.61,-.79),2.67,3.11,'Enamel',.173)
    both(clip(6.88,-4.65,.47,2.34,.22,-.79),3.03,3.29,'Ion',.105)


def knot():
    # Three tubular strands woven around one oval in 3D. Use closed topology
    # instead of caps where the first and final segment of each strand meet.
    steps,sides=144,12
    for strand in range(3):
        start=len(f.vertices)
        for i in range(steps):
            a=i*tau/steps
            phase=5*a+strand*tau/3
            for j in range(sides):
                b=j*tau/sides+phase
                r=1.51*cos(phase)+1.11*cos(b)
                f.vertices.append(((10.14+r)*cos(a),1.51*sin(phase)+1.11*sin(b),
                                   (8.61+r)*sin(a)))
        for i in range(steps):
            for j in range(sides):
                def idx(a,b):
                    return start+(a%steps)*sides+(b%sides)
                p,q,r,s=idx(i,j),idx(i+1,j),idx(i+1,j+1),idx(i,j+1)
                coat='Ion' if j in (0,1,6) else 'Obsidian' if j==5 else 'Signal'
                f.faces.extend([[p,r,q],[p,s,r]])
                f.indices.extend([list(f.paints).index(coat)]*2)
    # Silver cinches with four faceted studs at the widest point.
    both(clip(10.22,0,5.62,2.49,.81),-2.79,2.98,'Titanium',.27)
    both(clip(10.22,0,5.13,1.78,.47),-2.99,3.19,'Obsidian',.19)
    both(clip(10.22,0,4.35,.51,.18),-3.18,3.36,'Ion',.096)
    for z in (-1.49,1.49):
        for x in (-10.12,10.12):
            jewel(x,z,.92,3.29,8)


def veil():
    # Faceted gold veil over a hexagonal prism cage. Three tapered drops at each corner.
    for i in range(6):
        a=i*60
        for start,stop,r,metal in ((-1.48,1.57,6.16,'Signal'),(1.44,1.89,6.32,'Ion')):
            slab(turn([(r,-3.73),(r+1.31,-4.36),(r+1.31,4.36),(r,3.73)],a),
                 start,stop,metal,.112)
    for i in range(-2,3):
        z=10.02-1.01*abs(i)
        jewel(i*3.44,z,1.67,3.36,6,2.31-.33*abs(i),90-i*11)
    for sign in (-1,1):
        for i in range(3):
            x=sign*(8.05+2.28*i)
            z=2.47-.39*i
            length=6.87-1.29*i
            facet=[(-1.1,2.63),(-.27,length),(.18,length),(.91,2.04),
                   (.86,-1.22),(.14,-length),(-.21,-length),(-.97,-2.56)]
            def jewel_strip(points,lo,hi,metal,bevel):
                slab([(x+sign*u,z+v) for u,v in points],lo,hi,metal,bevel)
            depth=2.29-i*.39
            jewel_strip(facet,-depth,depth,'Signal',.128)
            jewel_strip([(-.48,.42),(-.15,length-.97),(.27,1.35),(.21,-1.64),
                         (-.09,-length+1.04)],depth-.11,depth+.38,'Ion',.087)
            jewel(x,z+1.07,1.05,depth+.69,6)
            jewel(x,z-length-.19,.78,1.23,6,1.34,90)
        slab(clip(sign*6.26,-5.37,2.23,4.04,.68,-sign*.65),-2.64,2.71,'Enamel',.22)
        jewel(sign*6.26,-5.37,1.28,3.21,6)


forms=[
    ('Skip', [.32,.048,.75], [.59,.13,1.], skip),
    ('Reach',[.10,.46,.77], [.40,.88,1.], reach),
    ('Fold', [.71,.18,.054],[1.,.32,.085],fold),
    ('Chime',[.036,.53,.30],[.10,1.,.62],chime),
    ('Knot', [.63,.017,.049],[1.,.024,.086],knot),
    ('Veil', [.90,.49,.024],[1.,.78,.095],veil),
]


def project(ob):
    # Exclude the common grip. Confirm the core opening, reverse side color cues
    # and silhouette at a reduced size independent of Unreal lighting or renderer.
    tree=BVHTree.FromPolygons(f.vertices,f.faces,all_triangles=True)
    masks=[]
    for side in (-1,1):
        mask=set()
        light=paint=0
        for y in range(-44,45):
            for z in range(-18,44):
                _,_,i,_=tree.ray_cast((side*11,y/3,z/3),(-side,0,0))
                if i is None: continue
                mask.add((y,z))
                mat=ob.data.materials[ob.data.polygons[i].material_index].name
                light+=mat=='Ion'
                paint+=mat=='Signal'
        f.say(f'{f.key} face {side} area={len(mask)} Ion={light} Signal={paint}')
        assert light>28 and paint+light>len(mask)*.16
        masks.append(mask)
    assert masks[0]==masks[1]
    return masks[0]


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
    f.paints['Signal']=(tint,.59 if name=='Fold' else .32,.28,0)
    saddle()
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


if __name__=='__main__':
    if not bpy.app.background: raise RuntimeError('Run SaltSix.ps1 in Blender background mode')
    f.out=f.out/'SaltSix'
    f.out.mkdir(exist_ok=True)
    f.log=f.out/'Build.log'
    f.log.write_text('')
    try:
        masks={row[0]:build(*row) for row in forms}
        score,x,y=max((len(a&b)/len(a|b),x,y)
                      for x,a in masks.items() for y,b in masks.items() if x<y)
        f.say(f'Maximum silhouette overlap {score:.3f} ({x}, {y})')
        assert score<.85
        hashes={path.name:sha256(path.read_bytes()).hexdigest() for name in masks for path in
                (f.out/(name+'.json'),f.out/('SM_'+name+'.fbx'))}
        (f.out/'Source.json').write_text(json.dumps(hashes,indent=2))
        f.say('SALTSIX ready')
    except Exception:
        f.say(traceback.format_exc())
        raise
