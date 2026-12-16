"""Original animated-core housings for base slots 3 through 8. All units cm."""
import sys, traceback
from pathlib import Path
from math import cos, sin, radians
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import Forge as f
from Forge import bpy, slab, clip, disk, mirror
f.out=f.out/'Collectors'
f.out.mkdir(exist_ok=True)
f.log=f.out/'Build.log'
f.log.write_text('')

def pair(p,*args):
    for q in (p,mirror(p)): slab(q,*args)

def radius(r,deg):return (r*cos(radians(deg)),r*sin(radians(deg)))
def arc(a,b,t,u,n=8):
    return [radius(r,t+(u-t)*j/n) for r,N in ((a,range(n+1)),(b,reversed(range(n+1)))) for j in N]
def polar(outline,angle):
    a,b=radius(1,angle)
    return [(x*a-y*b,x*b+y*a) for x,y in outline]

def bezel(x,z,d,r=1):
    for n,m,p,q,t in ((10,1,-.08,.11,'Carbon'),(8,.76,.09,.22,'Titanium'),(6,.39,.21,.29,'Ion')):
        slab(disk(x,z,m*r,n),d+p,d+q,t,.037,1)

def cuff():
    slab(clip(0,-12.77,6.26,10.3,1.6),-2.89,3.43,'Carbon',.55)
    for i in range(5):
        slab(clip(0,-17.46+.94*i,6.77,.82,.26),-3,4.04,'Obsidian',.26)
    slab(clip(0,-12.47,6.98,.92,.24),-3.23,4.41,'Titanium',.2)
    slab(clip(0,-11.77,7.11,.59,.16),-3.33,4.38,'Ion',.12)
    slab(clip(0,-10.13,7.3,2.82,.41),-3.28,4.27,'Obsidian',.41)
    slab(clip(0,-10.16,5.68,1.8,.4),4.09,4.61,'Signal',.25)
    for i in range(-2,3):
        slab(clip(i*.93,-10.18,.44,1.04,.10,.21),4.48,4.74,'Carbon',.07,1)
    slab(arc(5.93,9.24,182,358,21),-2.66,2.58,'Obsidian',.37)
    slab(arc(6.1,7.21,185,355,20),-2.82,2.86,'Titanium',.16)
    slab(arc(6.36,6.76,186,354,20),2.73,3.03,'Ion',.105,1)
    slab(arc(7.32,8.93,189,351,20),-2.87,2.91,'Signal',.20)
    slab(clip(0,-8,5.76,2.27,.55),2.35,4.29,'Enamel',.27)
    slab(clip(0,-8,4.82,1.45,.47),4.16,4.58,'Carbon',.15)
    for i in range(-3,4):
        slab(clip(i*.56,-8,.32,1.02-.12*abs(i),.07),4.5,4.73,'Ion' if i!=3 else 'Titanium',.052,1)

def flux():
    # Compact concentric races and three separately suspended satellites.
    for a in (0,120,240):
        slab(arc(5.89,7.43,a-56,a+59,14),-1.92,2.62,'Obsidian',.21)
        slab(arc(6.06,6.45,a-56,a+55,14),2.44,2.85,'Ion',.11)
        slab(arc(6.63,8.12,a-43,a+16),-2.31,3.56,'Enamel',.28)
        slab(arc(7.15,7.69,a-40,a+13),3.43,3.83,'Signal',.12)
        slab(arc(8.55,9.06,a-57,a+39,12),-.4,.41,'Titanium',.11)
        x,z=radius(9.06,a+35)
        slab(disk(x,z,1.75,12),-1.53,1.81,'Signal',.35,3)
        bezel(x,z,1.84,1.25)

def comet():
    # Trailing lacquer streamers at the sides and exposed spherical nodes.
    pair(arc(5.85,8.91,-62,37,12),-2.5,2.53,'Obsidian',.34)
    pair(arc(6.04,6.54,-46,36,12),2.47,2.91,'Ion',.1)
    for j in range(3):
        offset=j*1.69
        wing=[(6.57+offset,-3.8-j),(6.67+offset,3.98-j),(7.6+offset,8.43-j*1.45),
              (8.61+offset,8.93-j*1.45),(8.45+offset,-4.1-j),(8+offset,-5.43-j)]
        pair(wing,-2.35+j*.35,1.89-j*.58,'Enamel' if j==1 else 'Signal',.32,3)
        pair(clip(7.95+offset,5.78-1.45*j,.47,3.42,.17,-.12),1.78-j*.58,2.13-j*.58,'Ion',.084)
    for side in (1,-1):
        x,z=side*9.41,-1.29
        for rad,lo,hi,t in [(3.42,.49,2.79,'Carbon'),(3.02,2.56,3.36,'Titanium'),(2.71,3.25,3.73,'Enamel'),(2.2,3.62,3.94,'Carbon'),(1.84,3.82,4.34,'Ion'),(1.21,4.16,4.71,'Signal')]:
            slab(disk(x,z,rad,18),lo,hi,t,.14)
        bezel(side*5.62,-5.75,2.94,.69)

def vortex():
    # Four folded scoops following a single swirling direction.
    for angle in (12,102,192,282):
        slab(arc(5.91,8.06,angle-48,angle+48,13),-2.07,2.34,'Obsidian',.22)
        slab(arc(6.02,6.42,angle-43,angle+40,11),2.18,2.66,'Ion',.12)
        vane=[(7.07,-2.23),(7.61,2.35),(5.72,5.76),(1.83,8.46),(6.88,8.04),(10.23,4.59),(11.17,.83),(9.88,-2.05)]
        slab(polar(vane,angle),-1.65,3.56,'Signal',.34,3)
        slab(polar([(8.16,-.12),(7.98,2.87),(5.45,6.99),(8.02,5.77),(10.07,1.84),(9.84,.17)],angle),3.45,3.95,'Enamel',.14)
        slab(polar([(8.8,.93),(8.18,3.25),(7.17,5.12),(8.2,4.1),(9.44,1.08)],angle),3.81,4.11,'Ion',.11)
        x,z=radius(8.69,angle-8)
        bezel(x,z,3.53,.63)

def arc_light():
    # Offset stepped fork with exposed neon paths and ribbed insulation.
    pair(arc(5.93,8.5,-65,28,12),-2.98,2.89,'Carbon',.31)
    p=[(5.78,-5.32),(8.47,-.62),(6.33,-.44),(7.78,8.28),(11.43,9.51),(9.74,2.81),(12.41,2.84),(9.14,-5.38)]
    pair(p,-2.39,2.94,'Titanium',.3)
    pair([(6.58,-5.39),(9.35,.48),(7.32,.52),(8.34,7.68),(10.23,8.31),(8.75,1.93),(11.37,1.97),(8.55,-5.43)],2.73,3.46,'Signal',.23)
    pair([(7.74,-4.49),(9.92,.86),(7.78,.86),(8.75,7.12),(9.42,7.45),(8.32,1.53),(10.75,1.52),(8.43,-4.37)],3.3,3.73,'Ion',.089)
    pair(clip(6.18,-5.47,3.74,5.48,.62,-.72),-2.75,3.93,'Enamel',.4)
    for i in range(4):
        pair(clip(5.21+i*.56,-6.65+i*.65,2.76,.45,.16,-.71),3.61,4.18,'Carbon',.14)
    pair(clip(6.74,3.62,1.04,1.99,.26,.33),-1.94,2.77,'Ion',.27)

def prism():
    # A single chamfered diamond split into four independent silver struts.
    for angle in (0,90,180,270):
        plate=[(9.92,0),(1.09,8.81),(1.44,10.92),(3.26,10.65),(11.66,2.31),(11.23,.92)]
        slab(polar(plate,angle),-1.3,2.61,'Enamel',.21)
        slab(polar([(2.24,8.66),(9.78,1.04),(10.33,1.54),(2.54,9.45)],angle),2.54,2.93,'Signal',.13)
        slab(polar([(8.69,-.11),(1.36,7.22),(1.59,7.93),(9.39,.11)],angle),-.37,.54,'Ion',.15)
        slab(polar([(7.72,-.83),(9.27,-3.14),(11.93,-.97),(9.84,1.87)],angle),-2.75,3.45,'Obsidian',.33)
        slab(polar([(8.58,-.69),(9.52,-2.18),(11.05,-.77),(9.81,.89)],angle),3.37,3.77,'Ion',.12)
        slab(polar([(9.12,-.58),(9.52,-1.48),(10.35,-.77),(9.77,.14)],angle),3.7,4.01,'Titanium',.08)

def eclipse():
    # Black and gold corona. Alternating ray lengths leave the center open.
    for a in (0,120,240):
        for inside,outside,lo,hi,t,d in [(5.88,8.61,-2.41,2.43,'Carbon',.25),
                                        (6.04,6.71,2.35,2.99,'Ion',.16),
                                        (6.97,7.93,2.32,3.47,'Obsidian',.19),
                                        (8.12,8.65,1.91,3.09,'Signal',.12)]:
            slab(arc(inside,outside,a-59.2,a+59.2,15),lo,hi,t,d)
    for j in range(15):
        angle=90+j*24
        if 230<=angle<=310: continue
        r=12.46 if j%2==0 else 10.77
        slab(polar([(8.28,-1.35),(r,0),(8.28,1.35)],angle),-.92,1.52,'Signal',.24)
        slab(polar([(8.63,-.54),(r-.72,0),(8.63,.54)],angle),1.4,1.81,'Ion',.12)
        x,z=radius(7.52,angle)
        bezel(x,z,3.42,.51)

palette=[
    ('Flux',[.21,.59,.022],[.54,1,.05],flux),
    ('Comet',[.79,.019,.075],[1,.06,.29],comet),
    ('Vortex',[.25,.02,.63],[.52,.11,1],vortex),
    ('Arc',[.044,.34,.66],[.02,.90,1],arc_light),
    ('Prism',[.32,.21,.76],[.82,.69,1],prism),
    ('Eclipse',[.91,.38,.028],[1,.76,.08],eclipse),
]

def build(label,color,light,fn):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.world=bpy.data.worlds.new('Night')
    scene.world.use_nodes=True
    scene.unit_settings.system=f.enum(scene.unit_settings,'system','METRIC')
    scene.unit_settings.scale_length=.01
    bpy.context.preferences.filepaths.save_version=0
    f.key='SM_'+label
    f.vertices.clear(); f.faces.clear(); f.indices.clear()
    f.paints['Ion']=(light,.1,.19,3.2)
    f.paints['Signal']=(color,.32,.28,0)
    cuff()
    fn()
    f.vertices[:]=[(y,-x,z) for x,y,z in f.vertices]
    ob=f.assemble()
    aperture=100.
    for e in ob.data.edges:
        a,b=(Vector(ob.data.vertices[i].co[1:]) for i in e.vertices)
        v=b-a
        w=min(1.,max(0.,-a.dot(v)/max(1.e-9,v.length_squared)))
        aperture=min(aperture,(a+w*v).length)
    f.say(f'{label} radial clearance {aperture:.3f}')
    assert aperture>5.38 and ob.dimensions.x<11 and ob.dimensions.y<29
    f.export(ob)
    f.turntable(ob,scene,False)

if __name__=='__main__':
    try:
        if not bpy.app.background:raise RuntimeError('Use a Blender background process')
        for row in palette:build(*row)
        f.say('COLLECTORS ready')
    except Exception:
        f.say(traceback.format_exc())
        raise
