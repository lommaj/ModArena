"""Extract the dressed roster's right limbs, preserving the source UV0.

blender -b --factory-startup --python-exit-code 1 -P CharacterArms158.py --
    --work C:/MA-Work --out C:/MA-Work/PlayerArms99 --lance C:/MA-Work/Lance98C --render

--review-only reopens the saved .blends without rewriting FBX or arms.json.
Use a separate --out for --only studies so a staged manifest stays valid.

Inputs are the existing roster skinning workfiles and exported roster textures.
No modeling of substitute sleeves or fingers. The exported pieces belong to the
characters. Only the clearance test and the optional review scene use the gun.
"""
import argparse
import hashlib
import json
from math import radians, tan
from pathlib import Path
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import HeroWeapons157 as forge

NAMES = ('Variant_Cryo', 'Q3_Ranger', 'Q3_Visor', 'CS_CT', 'CS_T',
         'Q3F_Trooper', 'UT_Commando', 'UT_Xan')


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def ease(x):
    u = np.clip(x, 0., 1.)
    return u*u*(3.-2.*u)


def source_for(work, name):
    # Same input selection as the shipped shoulder-weight pass in Cast8.
    path = (work / 'Review1221/Shoulder' if name == 'Q3_Ranger' else work / 'Cast8/Adjusted') / ('SK_'+name+'.blend')
    if not path.exists():
        raise FileNotFoundError(path)
    return path


def crop(path):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    src, = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    rig = src.find_armature()
    assert src.data.uv_layers.active and len(src.data.polygons) == 35000

    def joint(key):
        return (rig.matrix_world @ rig.data.bones[key+'_r'].head_local)*100.

    wrist = joint('hand')
    axis = (wrist-joint('lowerarm')).normalized()
    up = joint('index_01')-joint('pinky_01')
    up = (up-axis*up.dot(axis)).normalized()
    frame = Matrix((axis, up.cross(axis), up))
    # Geometric section in rest space. Clipping by a list of painted bones
    # alone leaves gaps on mixed-weight elbow triangles.
    mesh = bmesh.new()
    mesh.from_mesh(src.data)
    for v in mesh.verts:
        v.co = frame @ ((src.matrix_world @ v.co)*100.-wrist)
    bmesh.ops.remove_doubles(mesh, verts=list(mesh.verts), dist=.0001)
    proximal = [v.co.x for v in mesh.verts if -32 < v.co.x < -27 and v.co.yz.length < 25]
    cut = max(np.linspace(-30.8, -28.8, 201), key=lambda t: min(abs(t-x) for x in proximal))
    bmesh.ops.bisect_plane(mesh, geom=[*mesh.verts, *mesh.edges, *mesh.faces],
                           plane_co=(cut, 0, 0), plane_no=(1, 0, 0), clear_inner=True)
    # Stop before the thumb. Keep the wrist cut well inside the rigid case.
    wrist_x = [v.co.x for v in mesh.verts if -6. < v.co.x < -3.]
    distal = max(np.linspace(-5.5, -3.4, 211), key=lambda t: min(abs(t-x) for x in wrist_x))
    bmesh.ops.bisect_plane(mesh, geom=[*mesh.verts, *mesh.edges, *mesh.faces],
                           plane_co=(distal, 0, 0), plane_no=(1, 0, 0), clear_outer=True)
    seed = min(mesh.verts, key=lambda v: v.co.length_squared)
    keep, pending = {seed}, [seed]
    while pending:
        v = pending.pop()
        for edge in v.link_edges:
            other = edge.other_vert(v)
            if other not in keep:
                keep.add(other)
                pending.append(other)
    bmesh.ops.delete(mesh, geom=[v for v in mesh.verts if v not in keep], context='VERTS')
    bmesh.ops.triangulate(mesh, faces=list(mesh.faces))
    mesh.verts.index_update()
    mesh.verts.ensure_lookup_table()
    rim = [e for e in mesh.edges if e.is_boundary]
    assert len(rim) >= 12 and all(min(abs(v.co.x-cut),abs(v.co.x-distal)) < .001 for e in rim for v in e.verts)
    assert all(e.is_manifold or e.is_boundary for e in mesh.edges)
    print(path.name, 'rim edges', len(rim), 'cut', cut, 'faces', len(mesh.faces), flush=True)
    return mesh


def dock(mesh):
    # Centre the actual cross sections on the straight bore. The mannequin's
    # bone may be off-centre by several cm inside the authored armour.
    points = np.array([tuple(v.co) for v in mesh.verts])
    t, yz = points[:, 0], points[:, 1:]
    edges = np.array([[v.index for v in e.verts] for e in mesh.edges])
    a, b = points[edges.T]
    levels = np.linspace(t.min()+.03, t.max()-.03, 17)
    centres, radii = [], []
    for level in levels:
        cross = (a[:,0] < level) != (b[:,0] < level)
        p, q = a[cross], b[cross]
        loop = p[:,1:] + (q-p)[:,1:] * ((level-p[:,0])/(q-p)[:,0])[:,None]
        mid = (loop.min(axis=0)+loop.max(axis=0))*.5
        centres.append(mid)
        radii.append(np.linalg.norm(loop-mid, axis=1).max())
    def smooth(arr):
        return np.convolve(np.pad(arr, (2,2), mode='edge'), [.08,.24,.36,.24,.08], 'valid')
    center = np.stack([np.interp(t,levels,smooth(col)) for col in np.array(centres).T],axis=1)
    radius = np.interp(t,levels,smooth(radii))
    # The elbow is outside the viewport. Keep the continuous cut ring at -42.
    x = np.interp(t, [t.min(), t.max()], [-42., .25])
    yz = (yz-center) * ((5.82+.32*ease((-x-19.)/8.)) / radius)[:,None]
    limit = 5.73+.64*ease((-x-20.)/6.)
    length = np.linalg.norm(yz,axis=1)
    clearance = limit - .85
    yz *= ((np.minimum(clearance,length) + .85*np.tanh(np.maximum(0.,length-clearance)/.85))/np.maximum(.01,length))[:,None]

    for v, p in zip(mesh.verts, np.column_stack([x, yz])):
        v.co = p
    # Turn the cloth edge inward entirely behind the front lip. Slice a
    # second ring from the same UV surface so no triangles on the exposed
    # portion can be distorted by this hidden return.
    inside = x[x>-1.2]
    tuck = max(np.linspace(-.85, -.18, 68), key=lambda t: np.min(abs(inside-t)))
    bmesh.ops.bisect_plane(mesh, geom=[*mesh.verts, *mesh.edges, *mesh.faces],
                           plane_co=(tuck, 0, 0), plane_no=(1, 0, 0))
    bmesh.ops.triangulate(mesh, faces=[f for f in mesh.faces if len(f.verts) != 3])
    for v in mesh.verts:
        if v.co.x>.249:
            v.co.y *= .28
            v.co.z *= .28
    mesh.verts.index_update()
    for face in mesh.faces:
        face.smooth = True
        face.material_index = 0
    mesh.normal_update()


def untangle(mesh):
    """Fair only intersecting triangle fans, leaving UVs and the cut plane intact."""
    mesh.faces.ensure_lookup_table()
    frozen = {v for v in mesh.verts if v.is_boundary}
    touched = set()
    for iteration in range(24):
        tree = BVHTree.FromBMesh(mesh)
        crossed = [(a,b) for a,b in tree.overlap(tree) if a < b and
                   not set(mesh.faces[a].verts).intersection(mesh.faces[b].verts)]
        if not crossed:
            break
        points = {v for pair in crossed for face in pair for v in mesh.faces[face].verts}
        if iteration>=6:
            points |= {e.other_vert(v) for v in points for e in v.link_edges}
        touched.update(points)
        bmesh.ops.smooth_vert(mesh, verts=list(points-frozen),factor=.35,
                              use_axis_x=True, use_axis_y=True, use_axis_z=True)
    mesh.normal_update()
    print('faired',len(touched),'remaining',len(crossed))


def surface(args, name):
    # The game importer assigns the *existing* character material by this slot.
    # These source maps are for the neutral Blender study only.
    mat = bpy.data.materials.new('M_SK_'+name)
    mat.use_nodes = True
    tree = mat.node_tree
    bsdf = next(n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED')
    link = tree.links.new
    def image(key, y):
        tex = tree.nodes.new('ShaderNodeTexImage')
        tex.location = (-1040, y)
        tex.image = bpy.data.images.load(str(args.out/'Textures'/('T_SK_'+name+'_'+key+'.tga')))
        tex.image.colorspace_settings.name = 'sRGB' if key == 'BaseColor' else 'Non-Color'
        return tex.outputs['Color']
    base = tree.nodes.new('ShaderNodeMixRGB')
    base.blend_type = 'MULTIPLY'
    base.location = (-470,600)
    base.inputs[0].default_value = .15
    link(image('BaseColor',800),base.inputs[1])
    link(image('Cavity',450),base.inputs[2])
    link(base.outputs[0],bsdf.inputs['Base Color'])
    for key, y in [('Roughness',50), ('Metallic',-300)]:
        link(image(key,y),bsdf.inputs[key])
    # Unreal normal map (DirectX green) to Blender tangent space.
    split = tree.nodes.new('ShaderNodeSeparateColor')
    split.location = (-680,-650)
    invert = tree.nodes.new('ShaderNodeMath')
    invert.location = (-480,-710)
    invert.operation = 'SUBTRACT'
    invert.inputs[0].default_value = 1.
    combine = tree.nodes.new('ShaderNodeCombineColor')
    combine.location = (-275,-650)
    normal = tree.nodes.new('ShaderNodeNormalMap')
    normal.location = (-80,-600)
    link(image('Normal',-650),split.inputs[0])
    link(split.outputs[0],combine.inputs[0])
    link(split.outputs[1],invert.inputs[1])
    link(invert.outputs[0],combine.inputs[1])
    link(split.outputs[2],combine.inputs[2])
    link(combine.outputs[0],normal.inputs['Color'])
    link(normal.outputs[0],bsdf.inputs['Normal'])
    return mat


def create_arm(args, name):
    path = source_for(args.work, name)
    mesh = crop(path)
    dock(mesh)
    untangle(mesh)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = .01
    bpy.context.preferences.filepaths.save_version=0
    key = 'SM_Arm_'+name
    data = bpy.data.meshes.new(key)
    mesh.to_mesh(data)
    mesh.free()
    data.update()
    assert len(data.uv_layers) == 1
    arm = bpy.data.objects.new(key, data)
    bpy.context.collection.objects.link(arm)
    mat = surface(args,name)
    data.materials.append(mat)
    return arm


def load_body(args):
    with bpy.data.libraries.load(str(args.lance/'LanceBaked.blend')) as (src,dst):
        dst.objects=['SM_LanceSleeve','SM_LanceSleeve_Action']
    for obj in dst.objects:
        bpy.context.collection.objects.link(obj)
    return dst.objects


def geometry(obj):
    return [obj.matrix_world@v.co for v in obj.data.vertices], [tuple(f.vertices) for f in obj.data.polygons]


def boundaries(obj):
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    rim = [e for e in mesh.edges if e.is_boundary]
    assert all(e.is_boundary or e.is_manifold for e in mesh.edges)
    assert all(min(abs(v.co.x+42.), abs(v.co.x-.25))<.001 for e in rim for v in e.verts)
    rings = []
    for x in (-42., .25):
        edges = [e for e in rim if abs(e.verts[0].co.x-x)<.001]
        assert len(edges)>=12 and all(abs(e.verts[1].co.x-x)<.001 for e in edges)
        seen, pending = set(), [edges[0]]
        while pending:
            edge = pending.pop()
            if edge in seen:
                continue
            seen.add(edge)
            for v in edge.verts:
                next_edges = [e for e in v.link_edges if e.is_boundary]
                assert len(next_edges)==2
                pending.extend(next_edges)
        assert len(seen)==len(edges)
        rings.append(len(edges))
    mesh.free()
    return rings


def export_checked(args, name, arm):
    key = arm.name
    path = args.out / (key+'.fbx')
    orig_uv = np.array([uv.uv for uv in arm.data.uv_layers[0].data])
    ntri = len(arm.data.polygons)
    bpy.ops.wm.save_as_mainfile(filepath=str(args.out/(key+'.blend')))
    sha = forge.export_fbx([arm],path)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system='METRIC'
    bpy.context.scene.unit_settings.scale_length=.01
    bpy.ops.import_scene.fbx(filepath=str(path), use_custom_normals=True, use_anim=False)
    arm, = bpy.context.scene.objects
    slot, = arm.data.materials
    assert slot.name == 'M_SK_'+name and len(arm.data.uv_layers)==1
    uv = np.array([p.uv for p in arm.data.uv_layers[0].data])
    assert np.allclose(orig_uv, uv, atol=.000002) and uv.min()>=-.001 and uv.max()<=1.001
    rings = boundaries(arm)
    points, faces = geometry(arm)
    p = np.array(points) * [1.,-1.,1.]
    assert len(faces)==ntri and np.isfinite(p).all()
    tree = BVHTree.FromPolygons(points, faces, all_triangles=True)
    crossings = [(a,b) for a,b in tree.overlap(tree) if a<b and not set(faces[a]).intersection(faces[b])]
    area = min(f.area for f in arm.data.polygons)
    assert not crossings and area>.0000505, (key, len(crossings), area)
    body,action = load_body(args)
    fixture = BVHTree.FromPolygons(*geometry(body))
    hits = tree.overlap(fixture)
    assert not hits, (key,len(hits))
    # Even the most rearward travel of the axial shuttle is forward of this arm.
    gap = min(v.x for v in geometry(action)[0]) - 1.4 - p[:,0].max()
    assert gap>0
    # Check two oblique studio views and three additional angles. The
    # matching stable 16:9 camera is checked separately in the render pass.
    tests = []
    for f in faces:
        edge = [points[i] for i in f if points[i].x>.249]
        if len(edge)==2:
            tests.extend(edge[0].lerp(edge[1],u) for u in (0.,.25,.5,.75))
    assert len(tests)==4*rings[1]
    hidden = {}
    for eye in [(-59,34,16),(-91,58,26),(-62,25,15),(-70,43,22),(-82,29,-4)]:
        visible = 0
        for pt in tests:
            delta = pt-Vector(eye)
            if all(not geo.ray_cast(eye,delta.normalized(),delta.length-.005)[0] for geo in (fixture,tree)):
                visible += 1
        hidden[str(eye)] = visible
    print(key, sha[:12], 'checked', ntri, rings, 'visible end', hidden, flush=True)
    assert not any(hidden.values()), (key,hidden)
    return dict(triangles=ntri, bounds=[p.min(0).tolist(),p.max(0).tolist()],
                slot=slot.name, sha256=sha, passed=True, end_rings=rings, min_area_cm2=area,
                receiver_crossings=len(hits), self_crossings=len(crossings),
                forward_ring_visible_samples=hidden, forward_ring_samples=len(tests), axial_clearance_cm=gap,
                source_sha256=digest(source_for(args.work,name)))


def play_camera():
    # ArenaView stable 16:9 + Sleeve Framing. Local +Y in Blender is UE -Y.
    rot = (Matrix.Rotation(radians(12.5),3,'Z') @ Matrix.Rotation(radians(-8.4),3,'Y') @
           Matrix.Rotation(radians(25.),3,'X'))
    return rot.transposed() @ Vector((-76.,16.05,12.98))/.87, rot[0], rot[2]


def render(args,arm,body,action,source):
    sc = bpy.context.scene
    forge.configure_cycles(sc,samples=5,use_gpu=True)
    sc.cycles.use_denoising=True
    sc.world=bpy.data.worlds.new('Studio')
    sc.world.color=(.16,.19,.24)
    for xyz,size,energy in [((11,48,58),49,94000),((26,-38,40),31,118000),
                            ((-54,8,19),27,42000),((9,30,-43),32,17000)]:
        bpy.ops.object.light_add(type='AREA',location=xyz)
        light=bpy.context.object
        light.data.size=size
        light.data.energy=energy*.59
        light.rotation_euler=(Vector((10,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam=sc.camera=bpy.context.object
    cam.data.clip_start=.1
    sc.render.resolution_x,sc.render.resolution_y=1280,720
    sc.render.resolution_percentage=100
    for key,eye,target,lens in [('play',None,None,None),
                                 ('source',(-17,61,13),(-17,-4.,1.2),54),
                                 ('right',(-18,67,16),(-20,0,0),47),
                                 ('side',(-1,110,4),(-1,0,0),41),
                                 ('equipped',(-59,34,16),(13,0,0),48)]:
        body.hide_render=action.hide_render=key in ('source','right')
        source.hide_render=key!='source'
        arm.hide_render=key=='source'
        if key=='play':
            eye,forward,up=play_camera()
            cam.location=eye
            cam.rotation_euler=Matrix((forward.cross(up), up, -forward)).transposed().to_euler()
            cam.data.sensor_fit='HORIZONTAL'
            cam.data.sensor_width=36.
            cam.data.lens=18./tan(radians(53./2.))
        else:
            forge.point_camera(cam,eye,target,lens)
        sc.render.filepath=str(args.out/'review'/arm.name/(key+'.png'))
        bpy.ops.render.render(write_still=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--work', type=Path, default=Path('C:/MA-Work'))
    parser.add_argument('--out', type=Path, default=Path('C:/MA-Work/PlayerArms99'))
    parser.add_argument('--lance', type=Path, default=Path('C:/MA-Work/Lance98C'))
    parser.add_argument('--only', choices=NAMES)
    parser.add_argument('--render', action='store_true')
    parser.add_argument('--review-only', action='store_true')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:])
    args.out.mkdir(parents=True, exist_ok=True)
    names = [args.only] if args.only else NAMES
    if not args.review_only:
        receipt = {}
        for name in names:
            key = 'SM_Arm_'+name
            receipt[key] = export_checked(args,name,create_arm(args,name))
        dest = 'arms.json' if not args.only else 'study.json'
        (args.out/dest).write_text(json.dumps(receipt,indent=2),encoding='utf-8')
    if args.render or args.review_only:
        visibility = {}
        for name in names:
            key = 'SM_Arm_'+name
            original = crop(source_for(args.work,name))
            bpy.ops.wm.open_mainfile(filepath=str(args.out/(key+'.blend')))
            arm = bpy.data.objects[key]
            data = bpy.data.meshes.new('Original')
            original.to_mesh(data)
            original.free()
            data.materials.append(arm.data.materials[0])
            src = bpy.data.objects.new('Original',data)
            bpy.context.collection.objects.link(src)
            body, action = load_body(args)
            trees = [BVHTree.FromPolygons(*geometry(o)) for o in (arm,body)]
            eye, _, _ = play_camera()
            tests = []
            for e in arm.data.edges:
                a,b = (arm.data.vertices[i].co for i in e.vertices)
                if min(a.x,b.x)>.249:
                    tests.extend(a.lerp(b,t) for t in (0.,.25,.5,.75))
            # Additional sight lines from the exact stable camera.
            visible = sum(all(g.ray_cast(eye,(v-eye).normalized(),(v-eye).length-.005)[0] is None
                              for g in trees) for v in tests)
            visibility[key] = dict(eye=list(eye),samples=len(tests),visible=visible)
            print(key, visibility[key], flush=True)
            assert tests and not visible
            render(args,arm,body,action,src)
        (args.out/('stable_'+(args.only or 'all')+'.json')).write_text(
            json.dumps(visibility,indent=2),encoding='utf-8')


if __name__ == '__main__':
    main()
