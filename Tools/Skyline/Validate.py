"""Check world axis and scale conversion on asymmetric meshes against UE's reloaded assets."""
import bpy, os, json
from pathlib import Path
out=Path(os.environ['MA_ATELIER'])
bpy.ops.wm.open_mainfile(filepath=str(out/'ModArena-155.blend'))
bounds=json.loads((out/'imported.json').read_text())
for name,b in bounds.items():
    mesh=bpy.data.objects[name]
    points=[(x,-y,z) for x,y,z in mesh.bound_box]
    expected=[op(pt[i] for pt in points) for op in (min,max) for i in range(3)]
    assert max(abs(a-e) for a,e in zip(b,expected))<1,(name,b,expected)
print('Verified',len(bounds),'world bounds')
