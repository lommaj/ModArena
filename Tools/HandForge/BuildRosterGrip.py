"""Join dressed actor forearms to the articulated grip. Run in offline background Blender.

BuildRosterGrip.py -- --out C:/MA-Work/Grip104Build --sleeves C:/MA-Work/Grip104Sleeve --tiles <Field tiles folder>
Each .blend retains its editable rig, independent finger flex action and original
garment UVs. The FBX exports the bind only. Unreal animates it from live input.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys

import bmesh
import bpy
from mathutils import Vector as V
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import Glove as g
import NativeHand
import ContactSkin

NAMES = ('Variant_Cryo', 'Q3_Ranger', 'Q3_Visor', 'CS_CT', 'CS_T',
         'Q3F_Trooper', 'UT_Commando', 'UT_Xan')


def surface(mat, style, tiles):
    name = mat.name
    tile,tint,rough,variation,spec,metal=style[name]
    mat.use_nodes=True
    nt=mat.node_tree
    node=nt.nodes.new
    link=nt.links.new
    b=nt.nodes.get('Principled BSDF')
    for key,val in [('Metallic',metal),('Specular IOR Level',spec*.5)]: b.inputs[key].default_value=val
    def tex(kind):
        t=node('ShaderNodeTexImage')
        t.image=bpy.data.images.load(str(tiles/f'T_Grip158_{tile}_{kind}.png'),check_existing=True)
        t.image.colorspace_settings.name='Non-Color'
        return t.outputs[0]
    split=node('ShaderNodeSeparateColor')
    link(tex('Grain'),split.inputs[0])
    gain=node('ShaderNodeVectorMath')
    gain.operation='SCALE'
    gain.inputs[0].default_value=tuple(2*x for x in tint)
    link(split.outputs[0],gain.inputs['Scale'])
    link(gain.outputs[0],b.inputs['Base Color'])
    r=node('ShaderNodeMath')
    r.operation='MULTIPLY_ADD'
    link(split.outputs[1],r.inputs[0])
    r.inputs[1].default_value=variation
    r.inputs[2].default_value=rough-.5*variation
    link(r.outputs[0],b.inputs['Roughness'])
    channels=node('ShaderNodeSeparateColor')
    link(tex('Normal'),channels.inputs[0])
    g=node('ShaderNodeMath')
    g.operation='SUBTRACT'
    g.inputs[0].default_value=1
    link(channels.outputs[1],g.inputs[1])
    merge=node('ShaderNodeCombineColor')
    for i in range(3): link(g.outputs[0] if i==1 else channels.outputs[i],merge.inputs[i])
    norm=node('ShaderNodeNormalMap')
    link(merge.outputs[0],norm.inputs['Color'])
    link(norm.outputs[0],b.inputs['Normal'])
    if name=='Signal':
        b.inputs['Emission Color'].default_value=(.04,.66,.80,1)
        b.inputs['Emission Strength'].default_value=.85
    return mat


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def glove(sign, side, key, contact):
    ob = g.mesh_object(sign, key)
    flex = g.rig(ob, sign, side)
    # Independent, closed parts in the original grip. Keep the two distal
    # seals, palm and phalanges. Move the working team meter onto the seal.
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bm.faces.ensure_lookup_table()
    wrist = V((-7.79, -sign*5.96, -16.48))
    axis = V((.868, sign*.277, .41)).normalized()
    up = V((0, 0, 1))
    top = (up-axis*up.dot(axis)).normalized()
    cross = top.cross(axis)
    origin = wrist - 4.52*axis + 4.36*top
    discard = set()
    if contact:
        layer = bm.loops.layers.uv.active
        for i, coords in contact.items():
            face = bm.faces[i]
            face.material_index = 8
            for loop in face.loops:
                loop[layer].uv = coords[loop.vert.index]
        # Retain the proximal guards. The cap and rubber ribs formerly
        # covered even the bare fingertips of the two fingerless outfits.
        for label, a, b, _ in g.labels:
            if label in ContactSkin.PARTS or a < min(contact):
                continue
            bone = max(g.weights[g.faces[a][0]], key=g.weights[g.faces[a][0]].get)
            if label in ('ridge','joint fold','thumb fold') or bone.endswith(('_02','_03')):
                discard.update(v for i in range(a,b) for v in bm.faces[i].verts)
    for label, a, b, _ in g.labels:
        if label == 'palm':
            palm = [tuple(bm.faces[i].verts[j].index for j in range(3)) for i in range(a, b)]
            if not contact:
                break
            continue
        if label in ('tendon', 'lamella', 'tip', 'trail'):
            discard.update(v for i in range(a,b) for v in bm.faces[i].verts)
            continue
        if label == 'palm welt':
            break
        verts = {v for i in range(a, b) for v in bm.faces[i].verts}
        if label in ('lock', 'lock bezel', 'readout', 'meter'):
            for v in verts:
                p = v.co - origin
                v.co = (wrist + axis*(-2.63 + .32*p.dot(axis))
                        + cross*(.63*p.dot(cross)) + top*(3.95 + .53*p.dot(top)))
        elif label == 'brace' and np.mean([(v.co-wrist).dot(axis) for v in verts]) > -2.9:
            continue
        elif label == 'sleeve':
            # The inner knit stays on the hand side only. The rear section
            # must never emerge through the actual character's sleeve.
            for v in verts:
                d = (v.co-wrist).dot(axis)
                if d < -2.4:
                    r = v.co-wrist-axis*d
                    v.co = wrist + axis*(-2.4+.045*(d+2.4)) + r*(.49+.043*(d+11.6))
        else:
            discard.update(verts)
    # Preserve palm indices after removing the sleeve extras and generic splines.
    bm.verts.ensure_lookup_table()
    skin = [[bm.verts[i] for i in tri] for tri in palm]
    bmesh.ops.delete(bm, geom=list(discard), context='VERTS')
    bm.verts.index_update()
    palm = [[v.index for v in tri] for tri in skin]
    bm.to_mesh(ob.data)
    bm.free()
    ob.data.update()
    # A thinner thread pitch on the glove. Keep UV0 of the source arm intact.
    uv = ob.data.uv_layers.active
    for poly in ob.data.polygons:
        if poly.material_index == ob.data.materials.find('Woven'):
            for i in poly.loop_indices:
                uv.data[i].uv *= 2.65
    return ob, flex, palm


def join(ob, path, contact):
    with bpy.data.libraries.load(str(path)) as (_, dst):
        dst.objects = ['Sleeve']
    sleeve, = dst.objects
    assert sleeve is not None and len(sleeve.data.materials) == 1
    bpy.context.scene.collection.objects.link(sleeve)
    sleeve.data.materials[0].name = 'Outfit'
    sleeve.data.uv_layers.active.name = 'UV0'
    # The extracted surface may still carry the character's deform layer
    # even though the temporary object has no named body groups.
    sleeve.vertex_groups.clear()
    bm = bmesh.new()
    bm.from_mesh(sleeve.data)
    layer = bm.verts.layers.deform.active
    if layer is not None:
        for v in bm.verts:
            v[layer].clear()
    bm.to_mesh(sleeve.data)
    bm.free()
    sleeve.vertex_groups.new(name='cuff').add(list(range(len(sleeve.data.vertices))), 1., 'REPLACE')
    if contact:
        ob.data.materials.append(sleeve.data.materials[0])
        skin = sleeve.data.materials[0].copy()
        skin.name = 'Hand'
        ob.data.materials.append(skin)
        assert ob.data.materials[8].name == 'Hand'
        assert sum(f.material_index==8 for f in ob.data.polygons)==len(contact)
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    sleeve.select_set(True)
    bpy.context.view_layer.objects.active = ob
    count = len(sleeve.data.polygons)
    bpy.ops.object.join()
    assert len(ob.data.uv_layers) == 1 and ob.data.materials[7].name == 'Outfit'
    assert sum(f.material_index == 7 for f in ob.data.polygons) == count
    assert not ob.data.validate(verbose=True)
    return count


def audit(ob):
    m = ob.data
    assert len(m.materials) in (8,9) and len(m.uv_layers) == 1
    assert all(len(p.vertices) == 3 and p.area > 1.e-8 for p in m.polygons)
    assert all(abs(sum(g.weight for g in v.groups)-1.) < .001 for v in m.vertices)
    rigid = {ob.vertex_groups[k].index for k in ('cuff','hand')}
    outfit = m.materials.find('Outfit')
    assert outfit != -1
    for f in m.polygons:
        if f.material_index == outfit:
            groups = [w.group for i in f.vertices for w in m.vertices[i].groups
                      if w.group in rigid and w.weight == 1.]
            assert len(groups)==3 and len(set(groups))==1
    m.calc_tangents()
    for poly in m.polygons:
        for i in poly.loop_indices:
            corner = m.loops[i]
            if corner.tangent.length <= .9 or corner.normal.length <= .9:
                raise ValueError((ob.name, poly.index, poly.area, corner.normal[:], corner.tangent[:],
                                  [m.uv_layers.active.data[j].uv[:] for j in poly.loop_indices]))
    m.free_tangents()
    # Compare each face corner in exported order, allowing split normals,
    # UV seams and the FBX importer's polygon/loop ordering.
    uv = m.uv_layers.active
    corners = np.asarray([(*m.vertices[l.vertex_index].co, *uv.data[l.index].uv) for l in m.loops])
    assert np.isfinite(corners).all()
    return corners, [m.materials[p.material_index].name for p in m.polygons]


def animate(ob):
    rig = ob.find_armature()
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, 40
    for i, finger in enumerate(('index', 'middle', 'ring', 'pinky', 'thumb')):
        bone = rig.pose.bones[finger+'_02']
        for frame, angle in [(1, 0), (2+6*i, 0), (5+6*i, .09), (8+6*i, 0), (40, 0)]:
            bone.rotation_euler.z = angle
            bone.keyframe_insert('rotation_euler', frame=frame)
    scene.frame_set(1)


def build(args, name, side):
    sample = NativeHand.sample(args.native,name,side) if args.native else None
    contact = None
    if sample:
        actor_maps = args.actor_textures or args.native/'PlayerArms99'/'Textures'
        actor = next(o for o in bpy.context.scene.objects if o.type=='MESH')
        contact = ContactSkin.transfer(g, actor, name, side, actor_maps/f'T_SK_{name}_BaseColor.tga')
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    key = 'SK_'+name+'_'+side
    sign = 1 if side == 'R' else -1
    source = args.sleeves/(name+'_'+side+'.blend')
    ob, flex, palm = glove(sign, side, key, contact)
    garment = join(ob, source, contact)
    dorsal = NativeHand.attach(ob,sample,palm,sign) if sample else 0
    original, slots = audit(ob)
    ob.parent.select_set(True)
    g.save_fbx(key, True)
    path = args.out/(key+'.fbx')
    points, faces = g.fbx(path)
    assert len(faces) == len(slots) and len(points) == len(ob.data.vertices)
    # Match the tiled Field kit used in the calibrated PT103 pose study.
    for mat in ob.data.materials:
        if mat.name not in ('Outfit','Hand'):
            surface(mat, styles['Field'], args.tiles)
    animate(ob)
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(args.out/(key+'.blend')))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    bpy.ops.import_scene.fbx(filepath=str(path), use_custom_normals=True)
    ob, = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    check, imported = audit(ob)
    assert slots == imported
    assert np.max(np.abs(original-check)) < .0001, np.max(np.abs(original-check))
    rig = ob.find_armature()
    assert set(g.links) == set(rig.data.bones.keys())
    assert max((rig.matrix_world@rig.data.bones[k].head_local-g.mirrored(a, -sign)).length
               for k, (_, a, b) in g.links.items()) < .001
    report = dict(triangles=len(faces), garment=garment, sections={s:slots.count(s) for s in sorted(set(slots))}, flex=flex, slots=sorted(set(slots)),
                  bounds=[np.min(points, axis=0).tolist(), np.max(points, axis=0).tolist()],
                  sha256=digest(path), sleeve=digest(source), passed=True)
    if sample:
        report.update(dorsal=dorsal, actor=digest(sample[2]), contact=len(contact))
        assert report['sections']['Hand']==len(contact) and len(report['sections'])==9
        assert report['sections']['Outfit']==dorsal+garment
    print(key, report, flush=True)
    return key, report


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--sleeves', type=Path, default=Path('C:/MA-Work/Grip104Sleeve'))
    parser.add_argument('--tiles', type=Path, required=True)
    parser.add_argument('--only', choices=NAMES)
    parser.add_argument('--native', type=Path, help='Root containing the dressed character workfiles')
    parser.add_argument('--actor-textures', type=Path, help='Original actor TGA folder, defaults to <native>/PlayerArms99/Textures')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:])
    args.out.mkdir(exist_ok=True, parents=True)
    g.out, g.log = args.out, args.out/'rig.log'
    import ast
    source = Path(__file__).with_name('StageGripSurfaces.py')
    styles = ast.literal_eval(next(n.value for n in ast.parse(source.read_text()).body
                                   if isinstance(n, ast.Assign) and getattr(n.targets[0], 'id', None) == 'styles'))
    g.body()
    import traceback
    try:
        manifest = dict(build(args, n, s) for n in NAMES if not args.only or n == args.only for s in 'RL')
    except Exception:
        g.say(traceback.format_exc())
        raise
    (args.out/'grips.json').write_text(json.dumps(manifest, indent=2))
