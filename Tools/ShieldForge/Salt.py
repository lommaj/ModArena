"""Original Salt Run collector shells. Run with Salt.ps1 in a fresh Blender process."""
import sys
sys.dont_write_bytecode = True
from math import cos, sin, radians
from pathlib import Path
import traceback

sys.path.insert(0, str(Path(__file__).resolve().parent))
import Forge as f
from Forge import bpy, clip, disk, mirror, slab, Vector

def turn(poly, degrees):
    a, b = cos(radians(degrees)), sin(radians(degrees))
    return [(x*a-y*b, x*b+y*a) for x,y in poly]

def sweep(inner, outer, start, end, steps=10):
    angles = [radians(start+(end-start)*i/steps) for i in range(steps+1)]
    return [(r*cos(a),r*sin(a)) for r,seq in ((inner,angles),(outer,reversed(angles))) for a in seq]

def both(poly, *args):
    for p in (poly,mirror(poly)):
        slab(p,*args)

def saddle():
    # Compression collar. Two white cheek guards flank a recessed salt crystal badge.
    slab(clip(0,-12.7,6.15,10.3,1.4),-3.26,3.35,'Carbon',.48,3)
    for i in range(5):
        slab(clip(0,-17.34+i*.91,6.64,.77,.29),-3.56,3.83,'Obsidian',.24)
    slab(clip(0,-12.61,6.71,.63,.26),-3.67,3.9,'Titanium',.17)
    slab(clip(0,-12.07,6.56,.45,.17),-3.52,3.78,'Ion',.12)
    slab(clip(0,-10,7.42,3.76,.66),-3.84,4.04,'Obsidian',.36)
    both([(1.35,-11.54),(3.23,-11.54),(5.85,-7.6),(4.37,-6.41),(2.7,-7.12)],
         -3.25,4.19,'Enamel',.27)
    for i in range(3):
        both(clip(2.85+.39*i,-10.6+.61*i,1.09,.33,.09,-.55),4.08,4.34,'Carbon',.065,1)
    slab(clip(0,-9.98,3.27,3.27,.42,.7854),3.95,4.31,'Titanium',.12)
    slab(clip(0,-9.98,2.81,2.81,.31,.7854),4.25,4.46,'Signal',.09)
    slab(clip(0,-9.98,1.94,1.94,.18,.7854),4.4,4.58,'Obsidian',.078)
    slab(clip(0,-9.98,1.21,1.21,.12,.7854),4.52,4.73,'Ion',.085)
    slab(sweep(5.96,8.44,192,348,20),-2.58,2.17,'Carbon',.27)
    slab(sweep(6.16,7.67,199,341,18),-2.84,2.68,'Titanium',.18)
    slab(sweep(6.42,6.94,202,338,18),2.52,2.91,'Ion',.12)

def spark():
    # Segmented amber lantern. Eight separate trapezoidal windows surround the core.
    for i in range(8):
        angle = i*45
        def panel(p,*args):
            slab(turn(p,angle),*args)
        slab(sweep(5.91,8.03,angle-22,angle+22,7),-2.16,2.39,'Obsidian',.19)
        slab(sweep(6.07,6.62,angle-19,angle+19,6),2.31,2.74,'Ion',.12)
        if i==6:
            continue
        outer = 11.31 if i%2==0 else 9.42
        panel([(6.72,-2.66),(8.21,-3.29),(outer,-1.91),(outer,1.91),
               (8.21,3.29),(6.72,2.66)],-2.79,3.04,'Signal',.36,3)
        panel(clip(7.72,0,1.67,4.67,.48),2.91,3.4,'Titanium',.19)
        panel(clip(7.74,0,1.23,4.16,.4),3.32,3.61,'Carbon',.11)
        for n in range(-1,2):
            panel(clip(7.74,1.18*n,.59,.84,.12),3.55,3.83,'Ion',.092,1)
        if i%2==0:
            panel(clip(10.18,0,1.91,5.21,.68),-3.07,3.28,'Enamel',.3,3)
            panel(clip(10.21,0,.82,3.88,.28),3.17,3.59,'Carbon',.17)
            panel(clip(10.21,0,.38,3.29,.16),3.51,3.74,'Ion',.08)
            for s in (-1,1):
                panel(clip(10.23,s*2.3,1,.68,.21),-2.42,2.45,'Titanium',.14)
        else:
            panel(clip(9.01,0,.62,3.41,.26),2.92,3.27,'Enamel',.13)

def wave():
    # Two banks of curling ceramic breakers, separated by narrow blue spillways.
    both(sweep(5.94,8.67,-65,61,16),-2.67,2.88,'Obsidian',.33)
    both(sweep(6.08,6.67,-57,58,13),2.79,3.19,'Ion',.14)
    both(sweep(7.08,7.72,12,70,9),-1.28,1.43,'Titanium',.14)
    for i in range(3):
        # The lower crests fan out to form a broad, low silhouette.
        def crest(p,*args):
            both([(x+i*.74,z-i*3.34) for x,z in p],*args)
        depth=2.32-.57*i
        crest([(6.19,2.67),(7.84,5.67),(10.32,6.91),(12.68,6.81),
               (11.48,5.61),(11.07,4.44),(12.36,2.72),(10.03,3.31),
               (8.59,2.69),(7.98,1.31)],-2.59+i*.38,depth,'Signal',.28,3)
        crest([(6.87,2.72),(8.26,5.34),(10.22,6.38),(11.72,6.38),
               (10.72,4.83),(9.08,4.04),(7.82,2.37)],depth-.14,depth+.44,'Enamel',.18,3)
        crest([(7.63,2.27),(9.12,3.78),(10.58,4.42),(11.39,3.36),
               (10,3.73),(8.46,2.91),(7.98,1.99)],depth-.09,depth+.21,'Ion',.082)
    both(clip(7.29,-2.29,2.91,6.95,.96,-.41),-3.01,3.52,'Titanium',.33)
    both(clip(7.29,-2.29,2.36,6.28,.79,-.41),3.36,3.91,'Signal',.22)
    both(clip(7.29,-2.29,1.64,5.61,.62,-.41),3.8,4.15,'Carbon',.13)
    for i in range(-2,3):
        both(clip(7.29+.394*i,-2.29+.9*i,1.12-.1*abs(i),.53,.16,-.41),
             4.04,4.32,'Ion',.11)
    both(sweep(8.83,9.49,-53,-31,5),-1.35,1.54,'Enamel',.15)

def salt_prism():
    # Three floating pink beryl stations surround a triangular aperture.
    for angle in (90,210,330):
        def panel(p,*args):
            slab(turn(p,angle),*args)
        slab(sweep(5.98,7.27,angle-59,angle+59,15),-1.33,1.87,'Obsidian',.22)
        slab(sweep(6.15,6.59,angle-55,angle+55,13),1.74,2.08,'Ion',.103)
        # Three lightly bowed bridge spans, each linking successive corner stones.
        slab(turn([(6.79,-7.26),(7.34,-8.78),(8.31,-7.6),(7.83,-.12),
                   (8.31,7.6),(7.34,8.78),(6.79,7.26),(6.56,.14)],angle+60),
             -1.68,1.23,'Titanium',.2)
        slab(turn([(7.37,-6.28),(7.88,-6.84),(7.52,-.12),(7.88,6.84),
                   (7.37,6.28),(6.98,.13)],angle+60),1.13,1.53,'Ion',.1)
        outline=[(6.27,0),(8.08,-3.41),(10.14,-3.94),(12.35,-1.23),(12.35,1.23),
                 (10.14,3.94),(8.08,3.41)]
        panel(outline,-2.62,2.93,'Signal',.33,3)
        for sign in (1,-1):
            panel([(7.27,sign*1.12),(8.14,sign*3.58),(10.15,sign*4.38),
                   (11.49,sign*2.72),(9.29,sign*2.53)],-2.86,3.36,'Enamel',.24,3)
            panel(clip(9.38,sign*3.27,1.61,.39,.12,sign*.36),3.23,3.58,'Carbon',.1)
        for size,lo,hi,mat in ((1.,2.78,3.59,'Obsidian'),(.82,3.49,3.84,'Titanium'),
                               (.69,3.71,4.07,'Ion'),(.41,3.96,4.29,'Signal')):
            panel([(9.67+size*x,size*z) for x,z in [(-2.81,0),(-.16,-2.23),(2.59,0),(-.16,2.23)]],
                  lo,hi,mat,.115)
        panel(disk(9.58,0,.37,6),4.21,4.45,'Ion',.066)

# Match ArenaView::Palette, with separate enamel and emission parameters.
forms=[
    ('Spark',[1.,.63,.052],[1.,.27,.025],spark),
    ('Wave',[.055,.36,.79],[.015,.56,1.],wave),
    ('SaltPrism',[.92,.22,.59],[1.,.07,.45],salt_prism),
]

def inspect(ob):
    mesh=ob.data
    assert len(mesh.materials)==6 and {m.name for m in mesh.materials}==set(f.paints)
    assert {p.material_index for p in mesh.polygons}==set(range(6))
    assert all(len(p.vertices)==3 and p.area>1e-8 for p in mesh.polygons)
    assert ob.location.length<1e-6 and mesh.uv_layers.active
    w,h,d=ob.dimensions
    assert 7<w<11 and 19<h<29 and 23<d<32, tuple(ob.dimensions)
    # Closest point per projected edge. Also reject any triangle spanning the pivot.
    aperture=100.
    coords=[Vector(v.co[1:]) for v in mesh.vertices]
    for face in mesh.polygons:
        a,b,c=[coords[i] for i in face.vertices]
        signs=[a.cross(b),b.cross(c),c.cross(a)]
        assert min(signs)<=0<=max(signs), "Covered aperture"
    for edge in mesh.edges:
        a,b=(coords[i] for i in edge.vertices)
        delta=b-a
        weight=min(1.,max(0.,-a.dot(delta)/max(1.e-10,delta.length_squared)))
        aperture=min(aperture,(a+weight*delta).length)
    assert aperture>=5.4, aperture
    f.say(f'{ob.name} verified UV0, 6 slots, aperture radius {aperture:.3f} cm')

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
    saddle()
    shape()
    # Same pivot and +X axis as the base housings. High relief faces the camera.
    f.vertices[:]=[(y,-x,z) for x,y,z in f.vertices]
    ob=f.assemble()
    inspect(ob)
    f.export(ob)
    f.turntable(ob,scene,False)

if __name__=='__main__':
    if not bpy.app.background:
        raise RuntimeError('Use Salt.ps1 with Blender background mode')
    f.out=f.out/'Salt'
    f.out.mkdir(exist_ok=True)
    f.log=f.out/'Build.log'
    f.log.write_text('')
    try:
        for row in forms:
            build(*row)
        f.say('SALT ready')
    except Exception:
        f.say(traceback.format_exc())
        raise
