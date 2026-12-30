"""Fit the dressed roster's two forearms to the HandForge cuff joint.

Run headless with bpy + numpy, or from Blender background after "--".
Example: python Tools/HandForge/RosterSleeves.py --work C:/MA-Work --out C:/MA-Work/Grip104Sleeve
Append --only Q3_Ranger for a pair. --verify-only checks already saved blends.
Each file is a static, centimetre-unit sleeve with the character's UV0.
Bind every vertex to cuff in the glove rig, retaining the -2.60 cm brace.
"""
import argparse
import json
from pathlib import Path
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'ArmoryForge' / 'Atelier'))
from CharacterArms158 import NAMES, digest, ease, source_for, surface, untangle

START, STOP = -11.6, -2.8


def glove_frame(side):
    # Glove.py lowers the entire saddle by 1.19 cm, then reflects Y for Blender.
    sign = 1 if side == 'R' else -1
    wrist = Vector((-7.79, -5.96*sign, -16.48))
    axis = Vector((.868, .277*sign, .41)).normalized()
    across = Vector((0, 0, 1)).cross(axis).normalized()
    return wrist, Matrix((axis, across, axis.cross(across))).transposed()


def slice_at(mesh, x, **options):
    bmesh.ops.bisect_plane(mesh, geom=[*mesh.verts, *mesh.edges, *mesh.faces],
                           plane_co=(x, 0, 0), plane_no=(1, 0, 0), **options)


# Sections in the original skeleton frame (elbow side, wrist side).
# Avoid the projecting thumb and exposed armor folds at a cut. The Trooper
# has a split plate near the hand. Stop behind the split on both sides.
CUTS = {
    'Variant_Cryo': ((-17.104,-4.390), (-17.200,-4.603)),
    'Q3_Ranger': ((-17.084,-3.100), (-16.584,-2.611)),
    'Q3_Visor': ((-17.200,-4.720), (-17.132,-4.372)),
    'CS_CT': ((-16.608,-2.200), (-16.852,-2.878)),
    'CS_T': ((-16.492,-1.702), (-16.400,-1.870)),
    'Q3F_Trooper': ((-16.992,-8.510), (-16.976,-7.770)),
    'UT_Commando': ((-18.098,-1.663), (-18.210,-1.810)),
    'UT_Xan': ((-19.668,-3.049), (-19.312,-2.536)),
}


def crop(path, name, side):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    src, = (o for o in bpy.context.scene.objects if o.type == 'MESH')
    rig = src.find_armature()
    assert src.data.uv_layers.active and len(src.data.polygons) == 35000

    def joint(key):
        return (rig.matrix_world @ rig.data.bones[key+'_'+side.lower()].head_local)*100.

    wrist = joint('hand')
    axis = (wrist-joint('lowerarm')).normalized()
    up = joint('index_01')-joint('pinky_01')
    up = (up-axis*up.dot(axis)).normalized()
    frame = Matrix((axis, up.cross(axis), up))
    mesh = bmesh.new()
    mesh.from_mesh(src.data)
    for v in mesh.verts:
        v.co = frame @ ((src.matrix_world @ v.co)*100.-wrist)
    bmesh.ops.remove_doubles(mesh, verts=list(mesh.verts), dist=.0001)
    # Keep the wrist trim and a short section of the actual sleeve. Bisect
    # through source triangles so the per-corner UVs interpolate across cuts.
    a, b = CUTS[name][int(side == 'L')]
    slice_at(mesh, a, clear_inner=True)
    slice_at(mesh, b, clear_outer=True)
    seed = min(mesh.verts, key=lambda v: (v.co.x-.5*(a+b))**2 + v.co.yz.length_squared)
    keep, todo = {seed}, [seed]
    while todo:
        v = todo.pop()
        for e in v.link_edges:
            u = e.other_vert(v)
            if u not in keep:
                keep.add(u)
                todo.append(u)
    bmesh.ops.delete(mesh, geom=[v for v in mesh.verts if v not in keep], context='VERTS')
    mesh.verts.index_update()
    assert all(min(abs(v.co.x-a), abs(v.co.x-b)) < .001 for v in mesh.verts if v.is_boundary)
    return mesh, [float(a), float(b)]


def fit(mesh, side):
    vertices = np.array([v.co[:] for v in mesh.verts])
    x = vertices[:, 0]
    a, b = vertices[np.array([[v.index for v in e.verts] for e in mesh.edges]).T]
    stations = np.linspace(x.min()+.001, x.max()-.001, 17)
    bounds = []
    for level in stations:
        cross = (a[:,0] < level) != (b[:,0] < level)
        p, q = a[cross], b[cross]
        loop = p[:,1:] + (q-p)[:,1:] * ((level-p[:,0])/(q-p)[:,0])[:,None]
        bounds.append(np.r_[loop.min(0), loop.max(0)])
    # Remove skeleton offset without flattening the folds and wrist armor.
    def fair(col):
        return np.convolve(np.pad(col, (2,2), mode='edge'), [.08,.24,.36,.24,.08], 'valid')
    low, high = np.split(np.stack([np.interp(x, stations, fair(col))
                                   for col in np.array(bounds).T], axis=1), 2, axis=1)
    rel = (vertices[:,1:]-.5*(high+low))/(.5*(high-low))
    t = np.interp(x, (x.min(), x.max()), (START, STOP))
    for v, point in zip(mesh.verts, np.column_stack([t, rel])):
        v.co = point
    # Isolate the overlap behind the retained rubber brace. Its back face
    # begins at -2.905. Only the hidden lip rolls in towards the wrist.
    seam = max(np.linspace(-2.96, -2.914, 80), key=lambda u: min(abs(t-u)))
    slice_at(mesh, seam)
    bmesh.ops.triangulate(mesh, faces=[f for f in mesh.faces if len(f.verts) != 3])
    for v in mesh.verts:
        t, y, z = v.co
        r = np.hypot(y,z)
        weight = max(ease((-t-10.05)/1.55), ease((t+4.35)/(seam+4.35)))
        a = np.interp(t, (START,-8.,-4.,seam), (4.42,4.08,3.58,3.34))
        b = np.interp(t, (START,-8.,-4.,seam), (4.92,4.66,4.09,3.91))
        radius = min(r, 1.) + .085*np.tanh(max(r-1., 0.)/.085)
        scale = ((1.-weight)*radius + weight)/r
        if t > STOP-.001:
            scale *= .86
        v.co = (t, y*scale*a, z*scale*b)
    mesh.verts.index_update()
    for face in mesh.faces:
        face.smooth = True
        face.material_index = 0
    untangle(mesh)
    wrist, frame = glove_frame(side)
    for v in mesh.verts:
        v.co = wrist + frame @ v.co
    mesh.normal_update()


def create(args, name, side, path):
    mesh, crop_cm = crop(source_for(args.work, name), name, side)
    fit(mesh, side)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    bpy.context.preferences.filepaths.save_version = 0
    data = bpy.data.meshes.new('Sleeve')
    mesh.to_mesh(data)
    mesh.free()
    data.update()
    data.uv_layers.active.name = 'UV0'
    obj = bpy.data.objects.new('Sleeve', data)
    scene.collection.objects.link(obj)
    data.materials.append(surface(argparse.Namespace(out=args.work/'PlayerArms99'), name))
    obj['source_crop_cm'] = crop_cm
    bpy.ops.wm.save_as_mainfile(filepath=str(path))


def check(path, name, side):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    obj, = bpy.context.scene.objects
    assert obj.name == 'Sleeve' and obj.type == 'MESH' and obj.matrix_world == Matrix.Identity(4)
    assert not obj.vertex_groups and not obj.modifiers and not obj.parent
    data = obj.data
    assert not data.validate() and len(data.uv_layers) == 1 and data.uv_layers[0].name == 'UV0'
    assert len(data.materials) == 1 and data.materials[0].name == 'M_SK_'+name
    uv = np.array([u.uv[:] for u in data.uv_layers[0].data])
    assert np.isfinite(uv).all() and uv.min() >= -.001 and uv.max() <= 1.001
    mesh = bmesh.new()
    mesh.from_mesh(data)
    wrist, frame = glove_frame(side)
    for v in mesh.verts:
        v.co = frame.transposed() @ (v.co-wrist)
    mesh.normal_update()
    assert all(e.is_boundary or e.is_manifold and e.is_contiguous for e in mesh.edges)
    assert all(len(f.verts) == 3 for f in mesh.faces)
    rings = []
    for x in (START, STOP):
        rim = {e for e in mesh.edges if e.is_boundary and all(abs(v.co.x-x)<.001 for v in e.verts)}
        rings.append(len(rim))
        assert len(rim) >= 12
        todo = [next(iter(rim))]
        while todo:
            edge = todo.pop()
            if edge in rim:
                rim.remove(edge)
                for v in edge.verts:
                    adj = [e for e in v.link_edges if e.is_boundary]
                    assert len(adj)==2
                    todo.extend(adj)
        assert not rim
    assert sum(rings) == sum(e.is_boundary for e in mesh.edges)
    faces = list(mesh.faces)
    tree = BVHTree.FromBMesh(mesh)
    crossed = [(i,k) for i,k in tree.overlap(tree) if i < k and
               not set(faces[i].verts).intersection(faces[k].verts)]
    area = min(f.calc_area() for f in faces)
    facing = sum(f.calc_center_median().yz.dot(f.normal.yz)*f.calc_area() for f in faces)
    print(path.stem, len(faces), rings, 'cross',len(crossed),'area',area,'facing',facing,flush=True)
    assert not crossed and area > .00005 and facing > 0
    mesh.free()
    return dict(triangles=len(faces), boundary=rings, source_crop_cm=list(obj['source_crop_cm']),
                min_area_cm2=area, sha256=digest(path))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--work', type=Path, default=Path('C:/MA-Work'))
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--only', choices=NAMES)
    parser.add_argument('--verify-only', action='store_true')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else sys.argv[1:])
    assert bpy.app.background
    args.out.mkdir(parents=True, exist_ok=True)
    records = {}
    for name in ([args.only] if args.only else NAMES):
        for side in 'RL':
            path = args.out/(name+'_'+side+'.blend')
            if not args.verify_only:
                create(args, name, side, path)
            records[path.stem] = check(path, name, side)
    report = 'sleeves'+('_'+args.only if args.only else '')+'.json'
    (args.out/report).write_text(json.dumps(records, indent=2), encoding='utf8')


if __name__ == '__main__':
    main()
