"""Combine the editable .blend sources in one browsable, animated library."""
import bpy, os, json, re
from pathlib import Path
from mathutils import Vector

out=Path(os.environ['MA_ATELIER'])
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
scene=bpy.context.scene
scene.name='ModArena   /   Armory'
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=.01
scene.render.fps=60
scene.frame_end=75
records=json.loads((out/'manifest.json').read_text())['models']
catalog=(Path(__file__).resolve().parents[3]/'Source/ModArena/ArenaCatalog.cpp').read_text()
names=dict(re.findall(r'case EForm::(\w+): Title=TEXT\("([^"]+)"\)',catalog))
materials={};images={}
for i,entry in enumerate(records):
    label=entry['name']
    title=names.get(entry['form'],label).title().replace('Smg','SMG')
    coll=bpy.data.collections.new('%02d   %s   /   %s'%(i+1,title,label))
    scene.collection.children.link(coll)
    coll.asset_mark()
    coll.asset_data.description='ModArena • %s • %s • %s second cycle'%(title,label,entry['duration'])
    offset=Vector(((i%4-1.5)*94,0,(5-i//4)*38))
    coll.instance_offset=offset
    mount=bpy.data.objects.new(label+'  •  Grip',None)
    mount.empty_display_size=1.0
    mount.location=offset
    coll.objects.link(mount)
    with bpy.data.libraries.load(str(out/'Blend'/(label+'.blend')),link=False) as (src,dst):
        dst.objects=src.objects
    for obj in dst.objects:
        coll.objects.link(obj)
        obj.parent=mount
        if obj.animation_data and obj.animation_data.action:
            obj.animation_data.action.name=label+('  /  Magazine' if obj.name.endswith('_Mag') else '  /  Cycle')
        for slot in obj.material_slots:
            mat=slot.material
            key=mat.name.split('.')[0]
            if key in ('Ion','Signal'):key=label+'  /  '+key
            if key not in materials:
                materials[key]=mat
                mat.name=key
                for n in mat.node_tree.nodes:
                    if n.type!='TEX_IMAGE':continue
                    path=Path(n.image.filepath).name
                    if path in images:n.image=images[path]
                    else:images[path]=n.image
            else:slot.material=materials[key]
for mat in list(bpy.data.materials):
    if not mat.users:bpy.data.materials.remove(mat)
for img in list(bpy.data.images):
    if not img.users:bpy.data.images.remove(img)
for marker,t in (('Fire',1),('Release',21),('Withdraw',38),('Seat',66)):
    scene.timeline_markers.new(marker,frame=t)
scene.frame_set(1)
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type!='VIEW_3D':continue
        space=area.spaces.active
        space.clip_end=3000
        space.region_3d.view_distance=457
        space.region_3d.view_location=(15,0,-3)
        space.region_3d.view_rotation=Vector((0,1,-.2)).to_track_quat('-Z','Y')
        space.region_3d.view_perspective='ORTHO'
        space.overlay.show_overlays=False
        space.shading.color_type='MATERIAL'
        space.shading.light='STUDIO'
        space.shading.show_cavity=True
bpy.ops.object.select_all(action='DESELECT')
path=out/'ModArena-Arsenal.blend'
bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)
bpy.ops.wm.open_mainfile(filepath=str(path))
assert len(bpy.context.scene.collection.children)==44
assert len([o for o in bpy.data.objects if o.type=='MESH' and o.animation_data])==51
assert all(image.packed_file for image in bpy.data.images if image.source=='FILE')
print('44 collections, 51 animated meshes, all texture maps packed')

