"""Check world axis and scale conversion on asymmetric meshes against UE's reloaded assets."""
import bpy, os, json
from pathlib import Path
out=Path(os.environ['MA_ATELIER'])
bpy.ops.wm.open_mainfile(filepath=str(out/'ModArena-155.blend'))
bounds=json.loads((out/'imported.json').read_text())
for name,b in bounds.items():
    if name.startswith('SM_SC_Loose'):
        points=[(v.co.x,-v.co.y,v.co.z) for v in bpy.data.meshes[name].vertices]
    else:
        points=[(x,-y,z) for x,y,z in bpy.data.objects[name].bound_box]
    expected=[op(pt[i] for pt in points) for op in (min,max) for i in range(3)]
    assert max(abs(a-e) for a,e in zip(b,expected))<1,(name,b,expected)
print('Verified',len(bounds),'world bounds')
if 'SM_SC_Riad' in bounds:
    # TGA bytes in BGRA order, column points north, row points east.
    survey=(out/'T_Riad_Street.tga').read_bytes()
    assert len(survey)==18+4*2048**2
    def pixel(u,v):return 18+4*(2048*2*u+2048-2*v)
    for u,v,z in [(875,184,355),(875,137,492),(758,537,215),(872,430,215),
                  (188,235,220),(870,92,495),(500,930,435),(461,270,-50),(461,518,147.5)]:
        h=survey[pixel(u,v)+2]/255*650-100
        assert abs(h-z)<3,(u,v,h,z)
    assert survey[pixel(847,430)+1]<survey[pixel(872,430)+1]
    print('Verified street height and wall margin')
    for label in json.loads(Path(__file__).with_name('Riad.json').read_text()):
        graph=bpy.data.materials[label].node_tree
        bsdf=graph.nodes.get('Principled BSDF')
        for pin in ('Normal','Roughness','Base Color'):
            assert bsdf.inputs[pin].is_linked,(label,pin)
        images={Path(n.image.name).stem:n.image for n in graph.nodes if n.type=='TEX_IMAGE' and n.image.name.startswith('T_Riad_')}
        for channel in ('Diffuse','arm','nor_dx','Displacement'):
            tex=images['T_Riad_'+label+'_'+channel]
            assert tex.packed_file and tex.size[0]==(1024 if channel=='arm' else 2048),(label,channel)
            assert (tex.colorspace_settings.name=='Non-Color')==(channel!='Diffuse'),(label,channel)
    print('Verified packed scans on eight Blender materials')
    for name in ('Flax','Sienna','Limewash','BluePine','Packing','Kilim','Wool'):
        graph=bpy.data.materials[name].node_tree
        images=[n.image for n in graph.nodes if n.type=='TEX_IMAGE']
        assert len(images)==2 and all(i.packed_file for i in images),name
        if name=='Wool':
            assert all(tuple(i.size)==(4096,4096) for i in images),name
        assert {i.colorspace_settings.name for i in images}=={'sRGB','Non-Color'},name
    assert bpy.data.images['T_SC_Carriage.tga'].packed_file
    print('Verified seven paired finishes and cart wear map')
    import numpy as np
    for key in ('SM_SC_Riad','SM_SC_DustII','SM_SC_LooseRoll'):
        m=bpy.data.meshes[key]
        slot=m.materials.find('Wool')
        assert slot>=0,key
        uv=m.uv_layers.active.data
        panels=set()
        for face in m.polygons:
            if face.material_index!=slot:continue
            coords=np.array([uv[i].uv[:] for i in face.loop_indices])
            panel=np.floor(coords*2)
            assert (panel==panel[0]).all(),(key,face.index)
            local=coords*2-panel
            assert local.min()>.03 and local.max()<.97,(key,face.index)
            panels.add(tuple(panel[0]))
        assert panels and (key!='SM_SC_Riad' or len(panels)==4),(key,panels)
        print('Wool atlas checked',key,len(panels),'designs')
