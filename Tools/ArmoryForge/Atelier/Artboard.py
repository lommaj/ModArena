import bpy,json,os,math
from pathlib import Path
from mathutils import Vector,Matrix
out=Path(os.environ['MA_ATELIER'])
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.render.engine='CYCLES'
pr=bpy.context.preferences.addons['cycles'].preferences
pr.compute_device_type='OPTIX'
pr.get_devices()
for d in pr.devices:d.use=d.type=='OPTIX'
sc.cycles.device='GPU'
sc.cycles.samples=6
sc.cycles.max_bounces=3
sc.cycles.use_denoising=True
sc.world=bpy.data.worlds.new('fill')
sc.world.color=(.52,.55,.61)
w=56
for i,rec in enumerate(json.loads((out/'manifest.json').read_text())['models']):
    name=rec['name']
    with bpy.data.libraries.load(str(out/'Blend'/(name+'.blend')),link=False) as (fr,to):to.objects=fr.objects
    verts=[]
    for o in to.objects:
        sc.collection.objects.link(o)
        o.animation_data_clear()
        verts.extend([o.location+Vector(v) for v in o.bound_box])
    l,r=min(p.x for p in verts),max(p.x for p in verts)
    t,b=max(p.z for p in verts),min(p.z for p in verts)
    scale=min((w-4)/(r-l),16/(t-b))
    for o in to.objects:
        off=Vector(((i%4-1.5)*w,0,(5-i//4)*20))
        rot=Matrix.Rotation(.2,3,'X')@Matrix.Rotation(-.15,3,'Z')
        o.location=off+rot@((o.location-Vector(((l+r)*.5,0,(t+b)*.5)))*scale)
        o.scale*=scale
        o.rotation_euler=rot.to_euler()
bpy.ops.object.camera_add(location=(0,-400,0),rotation=(math.pi/2,0,0))
sc.camera=bpy.context.object
sc.camera.data.type='ORTHO'
sc.camera.data.ortho_scale=w*4
for loc,size,power,tint in [((-40,-135,175),140,1300000,(1,.93,.82)),((130,-130,-40),100,500000,(.58,.72,1)),((-60,105,100),160,1700000,(.84,.92,1))]:
    bpy.ops.object.light_add(type='AREA',location=loc)
    o=bpy.context.object
    o.rotation_euler=(-Vector(loc)).to_track_quat('-Z','Y').to_euler()
    o.data.shape='RECTANGLE';o.data.size=size;o.data.size_y=46;o.data.color=tint;o.data.energy=power
sc.render.resolution_x=1740
sc.render.resolution_y=1740
sc.render.resolution_percentage=100
sc.view_settings.view_transform='AgX'
sc.view_settings.look='AgX - Medium High Contrast'
sc.render.filepath=str(out/'Artboard.png')
bpy.ops.render.render(write_still=True)

