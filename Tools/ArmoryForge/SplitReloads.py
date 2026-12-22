"""Blender 4.5 bpy. Run from the FBX staging directory after ExportReloads.py."""
import bpy
import bmesh
from mathutils import Vector
from pathlib import Path

# cm in the original weapon frame. Z plane, X selection window, feed center,
# travel per vertical cm (X), exposed height, half width, half thickness.
cuts = {
    'Wave': (-3.4, 13, 29, 19.8, .48, 2.7, 2.34, .78),
    'Skip': (-6.7, 8, 17, 11.1, .36, 3.0, 1.35, .79),
    'Reach': (-7.54, 14, 23, 18.42, 0, 3.7, 2.2, .85),
    'Chime': (-5.72, 7, 16, 11.4, 0, 3.6, 2.12, .82),
    'SaltPrism': (-7.55, 12, 22, 16.42, 0, 3.5, 2.17, .76),
    'Spark': (-13.12, -8, 4, -1.8, -.24, 8.3, 2.23, 1.08),
    'Veil': (-11.82, -9, 1, -4.14, -.27, 7.5, 2.15, .88)
}
root = Path.cwd()
bpy.ops.wm.read_factory_settings(use_empty=True)
steel = bpy.data.materials.new("Carbon")
edge = bpy.data.materials.new("Titanium")

def case(obj, cfg):
    z, _, _, x, slope, height, w, d = cfg
    # Taper into the hidden well. Raised lips and a shallow seam at the top.
    verts, faces, bands = [], [], []
    for j, (h, taper) in enumerate([(-.32,.94),(.16,1.),(.24,.97),(height-.42,.96),
                                     (height-.33,1.),(height-.19,1.),(height-.08,.9)]):
        for a,b in [(-w+.25,-d),(w-.25,-d),(w,-d+.21),(w,d-.21),
                    (w-.25,d),(-w+.25,d),(-w,d-.21),(-w,-d+.21)]:
            verts.append(((x-h*slope+a*taper)*.01,b*taper*.01,(h+z)*.01))
        if j:
            for i in range(8):
                a=(j-1)*8+i
                b=(j-1)*8+(i+1)%8
                faces.append((a,b,b+8,a+8))
                bands.append(j==5)
    faces.extend([tuple(reversed(range(8))),tuple(range(48,56))])
    bm=bmesh.new()
    bm.from_mesh(obj.data)
    points=[bm.verts.new(v) for v in verts]
    for ids, bright in zip(faces,bands+[False,False]):
        f=bm.faces.new([points[i] for i in ids])
        f.material_index=len(obj.data.materials)-(1 if bright else 2)
    bm.to_mesh(obj.data)
    bm.free()

for name, cfg in cuts.items():
    z, lo, hi = cfg[:3]
    bpy.ops.object.select_all(action="DESELECT")
    bpy.ops.import_scene.fbx(filepath=str(root/(name+".fbx")), use_image_search=False)
    source, = bpy.context.selected_objects
    source.data.transform(source.matrix_world)
    source.matrix_world.identity()
    source.data.materials.append(steel)
    source.data.materials.append(edge)
    for mag in (False, True):
        key="SM_"+name+("_Mag" if mag else "_Open")
        obj=bpy.data.objects.new(key,source.data.copy())
        bpy.context.collection.objects.link(obj)
        bm=bmesh.new()
        bm.from_mesh(obj.data)
        bm.normal_update()
        # Restrict the cut to the magazine neck. Do not slice the adjacent grip.
        selected=[f for f in bm.faces if lo < f.calc_center_median().x*100 < hi]
        geo=set(selected)
        for f in selected:
            geo.update(f.edges)
            geo.update(f.verts)
        result=bmesh.ops.bisect_plane(bm,geom=list(geo),dist=0.000001,plane_co=(0,0,z*.01),plane_no=(0,0,1))
        def below(f):
            p=f.calc_center_median()*100
            return lo < p.x < hi and p.z < z
        bmesh.ops.delete(bm,geom=[f for f in bm.faces if below(f)!=mag],context='FACES')
        rim=[e for e in result['geom_cut'] if isinstance(e,bmesh.types.BMEdge) and e.is_valid and e.is_boundary]
        assert len(rim)>5,(name,len(rim))
        caps=bmesh.ops.holes_fill(bm,edges=rim,sides=0)['faces']
        assert caps and not any(e.is_boundary for e in rim),(name,len(caps),len(rim))
        for face in caps:
            face.material_index=len(obj.data.materials)-2
            face.smooth=False
        bm.normal_update()
        print(key,'rim',len(rim),'caps',len(caps),'faces',len(bm.faces),flush=True)
        bm.to_mesh(obj.data)
        bm.free()
        if mag:
            case(obj,cfg)
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active=obj
        bpy.ops.export_scene.fbx(filepath=str(root/(key+'.fbx')),use_selection=True,object_types={'MESH'},
            axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
            mesh_smooth_type='FACE',use_triangles=True,add_leaf_bones=False,bake_anim=False,path_mode='STRIP')
    bpy.data.objects.remove(source,do_unlink=True)
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Reloads.blend'))
