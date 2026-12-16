"""Read-only validation of each armor and collector mesh in an isolated Blender process."""
import bpy
from pathlib import Path
import json
from mathutils import Vector
if not bpy.app.background:
    raise RuntimeError('Use Blender background mode')
folder=Path(__file__).resolve().parents[2]/'Saved'/'ShieldForge'
report=folder/'MeshCheck.log'
report.write_text('')
for kind in ('Aegis','Pulse','Tide','Nova'):
    meta=json.loads((folder/(kind+'.json')).read_text())
    bpy.ops.wm.open_mainfile(filepath=str(folder/(kind+'.blend')))
    ob=bpy.data.objects[meta['name']]
    assert len(ob.data.polygons)==meta['triangles']
    assert set(m.name for m in ob.data.materials)==set(meta['materials'])
    assert (folder/(meta['name']+'.fbx')).stat().st_size>20000
    seen=set()
    for p in ob.data.polygons:
        assert p.area>0 and len(p.vertices)==3
        seen.add(p.material_index)
    assert seen==set(range(len(meta['materials'])))
    clearance=0
    if kind!='Aegis':
        clearance=1000
        for edge in ob.data.edges:
            a,b=(Vector(ob.data.vertices[i].co[1:]) for i in edge.vertices)
            v=b-a
            t=min(1.,max(0.,-a.dot(v)/max(1e-10,v.length_squared)))
            clearance=min(clearance,(a+t*v).length)
        assert clearance>=5.40, (kind,clearance)
    with report.open('a') as f:
        print(kind,meta['triangles'],'triangles',len(seen),'materials','min radial aperture',round(clearance,3),'cm',file=f)
with report.open('a') as f:print('AEGIS ready',file=f)
