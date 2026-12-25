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
if 'SM_SC_2Fort' in bounds:
    from math import hypot
    assert {'SM_SC_FortSteam','SM_SC_FortFan','SM_SC_FortCanal'}.issubset(bounds)
    fan=bpy.data.meshes['SM_SC_FortFan']
    assert sum(o.data==fan for o in bpy.data.objects)==4
    # The four moving rotors must clear the stationary ring and safety grille.
    assert max(hypot(v.co.y,v.co.z) for v in fan.vertices)<114
    assert max(abs(v.co.x) for v in fan.vertices)<20
    m=bpy.data.meshes['SM_SC_FortCanal']
    assert all(f.normal.z>0 and f.use_smooth for f in m.polygons)
    assert min(v.co.y for v in m.vertices)==-1612 and max(v.co.y for v in m.vertices)==1612
    joints={}
    for v in m.vertices:
        x,y,z=v.co
        t=min(1,max(0,(abs(x)-2300)/200))
        assert abs(z-(214-211*t*t*(3-2*t)))<2.3,(x,y,z)
        if abs(x)==1540 and 600<=abs(y)<=1160:
            joints.setdefault((x,y),[]).append(z)
    assert len(joints)==116 and all(len(z)==2 and max(z)-min(z)<.01 for z in joints.values())
    for idx,c in enumerate(m.uv_layers.active.data):
        x,y,_=m.vertices[m.loops[idx].vertex_index].co
        assert abs(c.uv.x*835-x)<.01 and abs(c.uv.y*835-y)<.01,idx
    print('Verified four fan sockets, six water boundaries, four spill joins and continuous UVs')
if 'SM_SC_FacingWorlds' in bounds:
    from math import hypot
    # Each belt rolls about X. Project each triangle onto its own radial
    # axis to conservatively bound the entire triangle, including its edges.
    for name in ('SM_SC_FaceDust','SM_SC_FaceBelt'):
        assert name in bounds,name
        mesh=bpy.data.meshes[name]
        radius=float('inf')
        for f in mesh.polygons:
            _,y,z=f.center
            d=hypot(y,z)
            assert d>0,(name,f.index)
            for i in f.vertices:
                p=mesh.vertices[i].co
                radius=min(radius,(p.y*y+p.z*z)/d)
        assert 5100<radius<float('inf'),(name,radius)
        print(name,'swept clearance radius in cm',round(radius,1))
    mesh=bpy.data.meshes['SM_SC_FacingWorlds']
    # The two sloped lanes rise to a 680 cm plateau. Decorative chips
    # must stay below the surveyed surface and face up at the top rim.
    def surface(x):return max(0,min(680,(2800-abs(x))*680/2540))
    crust=mesh.materials.find('Crust')
    talus=mesh.materials.find('Talus')
    assert min(crust,talus)>=0
    lip_faces=0
    for face in mesh.polygons:
        if face.material_index not in (crust,talus):continue
        for i in face.vertices:
            v=mesh.vertices[i].co
            assert v.z<=surface(v.x)+.05,(face.index,tuple(v))
        if face.material_index==crust and face.center.z<surface(face.center.x)-1:
            assert face.normal.z>0,face.index
            lip_faces+=1
    assert lip_faces
    print('Verified shelf clearance and',lip_faces,'upward facing lip triangles')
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
