"""Optional studio reel. Four independently articulated models per cut."""
import bpy,json,os,math
from pathlib import Path
from mathutils import Vector,Matrix
from math import sin,cos,pi
out=Path(os.environ['MA_ATELIER'])
(out/'Studio').mkdir(exist_ok=True)
records=json.loads((out/'manifest.json').read_text())['models']
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.render.engine='CYCLES'
pr=bpy.context.preferences.addons['cycles'].preferences
pr.compute_device_type='OPTIX'
pr.get_devices()
for d in pr.devices:d.use=d.type=='OPTIX'
sc.cycles.device='GPU'
sc.cycles.samples=5
sc.cycles.max_bounces=3
sc.cycles.use_denoising=True
sc.render.use_persistent_data=True
sc.world=bpy.data.worlds.new('Studio')
sc.world.color=(.49,.55,.65)
bpy.ops.object.camera_add(location=(0,-300,0),rotation=(pi/2,0,0))
sc.camera=bpy.context.object
sc.camera.data.type='ORTHO'
sc.camera.data.ortho_scale=128
bpy.ops.mesh.primitive_plane_add(size=320,location=(0,16,0),rotation=(pi/2,0,0))
wall=bpy.context.object
mat=bpy.data.materials.new('Slate')
mat.diffuse_color=(.013,.019,.028,1)
mat.roughness=1
mat.use_nodes=True
surface=mat.node_tree.nodes.get('Principled BSDF').inputs
surface['Base Color'].default_value=(.008,.014,.022,1)
surface['Roughness'].default_value=.95
surface['Specular IOR Level'].default_value=.05
wall.data.materials.append(mat)
for loc,size,power,tint,dim in [((-25,-48,83),85,226000,(1,.96,.85),28),((27,-61,-32),84,81000,(.58,.75,1),10),((-81,11,15),38,149000,(.48,.74,1),6),((73,6,33),64,129000,(1,.68,.39),12)]:
    bpy.ops.object.light_add(type='AREA',location=loc)
    light=bpy.context.object
    light.rotation_euler=(-Vector(loc)).to_track_quat('-Z','Y').to_euler()
    light.data.shape='RECTANGLE';light.data.size=size;light.data.size_y=dim;light.data.color=tint;light.data.energy=power
sc.render.resolution_x=1280
sc.render.resolution_y=720
sc.render.resolution_percentage=100
sc.render.image_settings.file_format='PNG'
sc.render.image_settings.compression=4
sc.view_settings.view_transform='AgX'
sc.view_settings.look='AgX - Medium High Contrast'
sc.render.fps=24
frames=int(os.getenv('MA_SHOT_FRAMES',36))
for cut in range(11):
    shot=[]
    for slot in range(4):
        item=records[4*cut+slot]
        with bpy.data.libraries.load(str(out/'Blend'/(item['name']+'.blend')),link=False) as (fr,to):to.objects=fr.objects
        verts=[];led=None
        for obj in to.objects:
            sc.collection.objects.link(obj)
            obj.animation_data_clear()
            verts.extend([obj.location+Vector(v) for v in obj.bound_box])
            for surface in obj.data.materials:
                if surface.name.startswith('Ion'):led=surface.node_tree.nodes.get('Principled BSDF').inputs['Emission Strength']
        l,r=min(p.x for p in verts),max(p.x for p in verts)
        b,t=min(p.z for p in verts),max(p.z for p in verts)
        scale=min(55/(r-l),23/(t-b))
        center=Vector(((r+l)/2,0,(t+b)/2))
        anchor=Vector((-32+64*(slot%2),0,16.5-36*(slot//2)))
        shot.append((item,scale,center,anchor,led,[(o,o.location.copy()) for o in to.objects]))
    for frame in range(frames):
        tick=frame/(frames-1)
        for j,(item,scale,center,anchor,led,objs) in enumerate(shot):
            # Rotate rigid pieces around their Blender pivots under the studio lights.
            phase=max(0.,(tick-.095-.06*(j%2))*1.45)
            axis=item['axis']
            period=max(item['duration']*1.27,.36)
            k=phase/period
            if period<.59:k=min(2.,k)
            else:k=min(1.,k)
            prog=k%1.
            blow=min(1.,prog*4.)*max(0.,min(1.,1.36-prog*1.36))**1.3 if k>0 else 0.
            led.default_value=2.8+8.6*blow
            rot=Matrix.Rotation(.22+.12*sin(tick*pi),3,'X')@Matrix.Rotation(.065*blow,3,'Y')@Matrix.Rotation(-.42+.76*tick,3,'Z')
            for o,rest in objs:
                local=rest.copy()
                turn=Matrix.Identity(3)
                if o.name.endswith('_Action'):
                    if axis in (1,2,3):
                        amount=math.floor(k)+prog*(2-prog)
                        turn=Matrix.Rotation(math.radians(item['travel']*amount),3,'XYZ'[axis-1])
                    else:local[2 if axis==4 else 0]-=item['travel']*blow
                o.location=anchor+rot@((local-center)*scale)+Vector((-1.11*blow,0,0))
                o.rotation_euler=(rot@turn).to_euler()
                o.scale=Vector((scale,)*3)
        sc.render.filepath=str(out/'Studio'/('S%04d.png'%(cut*frames+frame)))
        if not Path(sc.render.filepath).exists():bpy.ops.render.render(write_still=True)
    for *_,objs in shot:
        for o,_ in objs:bpy.data.objects.remove(o,do_unlink=True)
    print('Completed',cut+1,flush=True)

