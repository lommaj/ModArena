"""Three original collector bodies. The runtime provides a separate animated ring and crystal."""
from pathlib import Path
import sys,traceback
sys.path.insert(0,str(Path(__file__).resolve().parent))
import Forge as f
from Forge import bpy,slab,clip,disk,mirror,outline,sin,cos,radians
f.log=f.out/'Gear.log'
f.log.write_text('')
def arc(inner,outer,start,end):
    n=max(3,round(abs(end-start)/8))
    return [(r*cos(radians(start+(end-start)*i/n)),r*sin(radians(start+(end-start)*i/n))) for r,ix in ((inner,range(n+1)),(outer,reversed(range(n+1)))) for i in ix]
def pair(p,*args):
    for shape in (p,mirror(p)): slab(shape,*args)
def bolt(x,z,d,s=.58):
    pair(disk(x,z,s,10),d-.09,d+.14,'Obsidian',.055,1)
    pair(disk(x,z,s*.68,6),d+.081,d+.17,'Titanium',.034,1)
    pair(disk(x,z,s*.35,6),d+.132,d+.21,'Carbon',.022,1)
def gear(label,tint,glow):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.world=bpy.data.worlds.new('Night')
    scene.world.use_nodes=True
    scene.unit_settings.system=f.enum(scene.unit_settings,'system','METRIC')
    scene.unit_settings.scale_length=.01
    bpy.context.preferences.filepaths.save_version=0
    f.key='SM_'+label
    f.vertices.clear();f.faces.clear();f.indices.clear()
    f.paints['Ion']=(glow,.10,.19,3.2)
    f.paints['Signal']=(tint,.32,.28,0)
    # Shared faceted cuff, armature and floating receiver.
    slab(clip(0,-12.66,6.21,10.27,1.28),-2.6,3.57,'Carbon',.64,3)
    for i in range(5):
        slab(clip(0,-17.46+i*.91,6.91,.84,.26),-3,4.02,'Obsidian',.29)
    slab(clip(0,-12.18,6.94,1.44,.44),-3.3,4.32,'Titanium',.36)
    slab(clip(0,-11.51,7.21,.49,.2),-3.48,4.47,'Ion',.11)
    slab(clip(0,-10.03,7.48,2.70,.58),-3.45,4.44,'Obsidian',.36)
    slab(clip(0,-9.85,5.62,1.86,.41),4.29,4.84,'Signal',.21)
    for i in range(-2,3):
        slab(clip(i*.96,-9.79,.49,1.1,.14,.26),4.68,5.03,'Carbon',.076,1)
    slab(arc(5.94,9.18,187,353),-2.56,2.5,'Obsidian',.31)
    slab(arc(6.03,7.22,183,357),-2.87,2.84,'Titanium',.14)
    slab(arc(6.17,6.61,184,356),2.74,3.03,'Ion',.11,1)
    slab(arc(7.24,8.89,190,350),-2.84,2.77,'Signal',.27)
    slab(clip(0,-7.99,5.72,2.45,.55),2.62,4.24,'Enamel',.33)
    slab(clip(0,-7.99,4.79,1.57,.48),4.1,4.45,'Carbon',.15)
    for i in range(-3,4):
        slab(clip(i*.56,-7.99,.32,1.05-.14*abs(i),.07),4.39,4.6,'Ion' if i!=3 else 'Titanium',.059,1)
    if label=='Pulse':
        # Twin swept ceramic tines and clipped helical shoulder stripes.
        pair(arc(5.9,8.44,-64,24),-2.94,2.91,'Carbon',.28)
        pair([(3.05,-7.05),(7.02,-3.77),(7.33,3.76),(10.28,6.73),(10.28,-.37),(8.63,-6.14),(4.12,-8.82)],-2.4,3.64,'Enamel',.33,3)
        pair([(7.92,1.73),(7.62,4.95),(10.67,7.83),(10.47,4.69)],-2.1,3.97,'Signal',.16)
        pair(clip(8.70,-.81,1.85,4.78,.55,-.18),3.55,3.89,'Obsidian',.145)
        for i in range(4):
            pair(clip(8.49+i*.132,-1.91+i*.77,1.03,.37,.105,.32),3.77,4.1,'Ion',.066,1)
        pair(arc(5.76,6.17,-48,20),1.03,3.11,'Ion',.094)
        bolt(7,-5.42,3.64,.77)
        bolt(4.82,-7.21,3.64,.45)
    elif label=='Tide':
        # Broad lateral scoops with nested blue vanes and ceramic axial caps.
        pair([(4.04,-8.28),(6.41,-2.63),(6.34,1.61),(9.75,4.93),(13.37,2.14),(12.81,-3.81),(8.62,-7.62)],-2.87,2.83,'Obsidian',.61,3)
        pair([(5.09,-6.33),(6.64,-4.21),(12.36,-1.93),(13.83,-2.14),(12.68,-6.17),(7.17,-8.65)],-1.87,3.48,'Signal',.31,3)
        pair(clip(9.82,-5.67,5.39,1.22,.39,.42),3.3,3.75,'Carbon',.14)
        for i in range(6):
            pair(clip(7.98+i*.72,-6.48+i*.32,.29,.80,.11,-.47),3.6,3.97,'Ion',.08,1)
        for k in range(3):
            pair(clip(10.14+k*.49,3.4-k*1.05,6.65,.88,.34,-.52),-3.17,3.37,'Enamel' if k!=1 else 'Signal',.19)
        for radius,a,b,material in [(3.16,2.77,3.87,'Titanium'),(2.73,3.75,4.12,'Carbon'),(2.39,4.02,4.33,'Ion'),(1.97,4.2,4.52,'Obsidian'),(1.57,4.41,4.92,'Enamel'),(.65,4.77,5.23,'Ion')]:
            pair(disk(9.35,-.46,radius,20),a,b,material,.12,2)
        bolt(5.35,-7.11,3,.54)
    else:
        # Six-spur star crown with heat sink rakes and layered chevron shields.
        pair(arc(5.91,8.28,-64,53),-2.9,2.92,'Obsidian',.19)
        pair(arc(6.18,6.68,-41,53),2.86,3.38,'Ion',.13)
        for i in range(3):
            u,v=7.66+i*.98,9.27-3.77*i
            pair([(u-2.36,v-4.48),(u-.1,v+.19),(u+1.24,v-1.99),(u-.57,v-5.99)],-1.95,3.32,'Signal' if i!=1 else 'Titanium',.27)
            pair(clip(u-.35,v-2.84,.53,2.69,.21,-.43),3.19,3.62,'Ion',.117)
        pair([(3.24,-8.19),(7.01,-3.02),(8.08,2.22),(9.59,-.76),(8.16,-6.13),(5.92,-9.21)],-2.89,3.79,'Enamel',.32,3)
        pair(clip(6.78,-5.44,2.11,5.92,.78,-.58),3.71,4.03,'Obsidian',.14)
        for i in range(5):
            pair(clip(5.83+.48*i,-6.86+.74*i,1.23,.42,.13,-.27),3.97,4.31,'Signal' if i%2 else 'Titanium',.087,1)
        bolt(8.15,-1.71,3.8,.52)
    # Rotate the studio design so the camera looks along Unreal +X.
    f.vertices[:]=[(y,-x,z) for x,y,z in f.vertices]
    ob=f.assemble()
    f.export(ob)
    f.turntable(ob,scene,False)
try:
    if not bpy.app.background:raise RuntimeError("Run isolated")
    gear("Pulse",[1,.255,.043],[.022,1,.74])
    gear("Tide",[.07,.82,.94],[.035,.44,1])
    gear("Nova",[.96,.12,.023],[1,.44,.05])
    f.say('AEGIS ready')
except Exception:
    f.say(traceback.format_exc())
    raise
