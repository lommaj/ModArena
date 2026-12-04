"""
QuankFree Arena — Headless Blender Automatic 12-Bone Character Rigger
=====================================================================
Converts ANY static A-pose / T-pose sculpted .glb (from Microsoft TRELLIS.2,
Meshy, Tripo, Rodin, Hunyuan3D, etc.) into a cleanly scaled (1.82m, feet on Y=0),
12-bone skinned character.glb matching QuankFree's `humanoid_combat_base.json`
skeleton hierarchy:

  Pelvis -> Abdomen -> Chest -> Head
                     -> UpperArm_L -> Forearm_L
                     -> UpperArm_R -> Forearm_R
         -> Thigh_L  -> Shin_L
         -> Thigh_R  -> Shin_R

Usage:
  /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
    --python tools/rig_character.py -- <input.glb> <output_character.glb> [--rotate-z 0]
"""

import os
import sys
import math
import bpy
import bmesh
from mathutils import Vector, Matrix


TARGET_HEIGHT = 1.82


def parse_args():
    argv = sys.argv
    if "--" in argv:
        argv = argv[argv.index("--") + 1 :]
    else:
        argv = []
    if len(argv) < 2:
        print("Usage: blender --background --factory-startup --python tools/rig_character.py -- <input.glb> <output.glb> [--rotate-z 0]")
        sys.exit(2)
    input_glb = os.path.abspath(argv[0])
    output_glb = os.path.abspath(argv[1])
    rot_z_deg = 0.0
    for i, a in enumerate(argv[2:]):
        if a == "--rotate-z" and i + 3 < len(argv):
            rot_z_deg = float(argv[i + 3])
    return input_glb, output_glb, rot_z_deg


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def import_and_normalize_mesh(input_glb, rot_z_deg):
    bpy.ops.import_scene.gltf(filepath=input_glb)
    depsgraph = bpy.context.evaluated_depsgraph_get()
    mesh_objs = [o for o in bpy.data.objects if o.type == "MESH"]
    if not mesh_objs:
        raise RuntimeError(f"No MESH objects found inside {input_glb}")

    frozen = []
    for obj in mesh_objs:
        eval_obj = obj.evaluated_get(depsgraph)
        mcopy = bpy.data.meshes.new_from_object(eval_obj, preserve_all_data_layers=True, depsgraph=depsgraph)
        mcopy.transform(obj.matrix_world)
        nobj = bpy.data.objects.new(f"Norm_{obj.name}", mcopy)
        bpy.context.collection.objects.link(nobj)
        frozen.append(nobj)

    # Remove original imported objects (armatures/empties/raw meshes) so scene stays spotless
    for obj in list(bpy.data.objects):
        if obj not in frozen:
            bpy.data.objects.remove(obj, do_unlink=True)

    bpy.ops.object.select_all(action="DESELECT")
    for fo in frozen:
        fo.select_set(True)
    bpy.context.view_layer.objects.active = frozen[0]
    if len(frozen) > 1:
        bpy.ops.object.join()

    char_obj = bpy.context.view_layer.objects.active
    char_obj.name = "CharacterMesh"

    # Optional Z yaw rotation (e.g. --rotate-z 180 if model faces +Y instead of -Y)
    if abs(rot_z_deg) > 0.01:
        char_obj.data.transform(Matrix.Rotation(math.radians(rot_z_deg), 4, "Z"))

    verts = [v.co for v in char_obj.data.vertices]
    min_x = min(v.x for v in verts)
    max_x = max(v.x for v in verts)
    min_y = min(v.y for v in verts)
    max_y = max(v.y for v in verts)
    min_z = min(v.z for v in verts)
    max_z = max(v.z for v in verts)

    raw_h = max(max_z - min_z, 0.001)
    scale_f = TARGET_HEIGHT / raw_h
    cx = (min_x + max_x) * 0.5
    cy = (min_y + max_y) * 0.5

    # Translate feet to Z=0, center X/Y at 0, scale uniformly to 1.82m
    xform = Matrix.Scale(scale_f, 4) @ Matrix.Translation(Vector((-cx, -cy, -min_z)))
    char_obj.data.transform(xform)

    # Weld marching-cubes seams & recalculate consistent outward face normals (fixes see-through faces!)
    bm = bmesh.new()
    bm.from_mesh(char_obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.0005)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    bm.to_mesh(char_obj.data)
    bm.free()
    char_obj.data.validate(clean_customdata=True)
    char_obj.data.update()
    return char_obj


def estimate_arm_endpoints(char_obj):
    """Samples actual mesh extremities in the upper body to fit A-pose or T-pose arms accurately."""
    verts = [v.co for v in char_obj.data.vertices]
    # Find farthest left (-X) and right (+X) wrist tips in upper body (Z: 0.72..1.60)
    upper = [v for v in verts if 0.72 <= v.z <= 1.60]
    if not upper:
        return Vector((-0.52, 0.0, 0.96)), Vector((0.52, 0.0, 0.96))

    leftmost = min(upper, key=lambda v: v.x)
    rightmost = max(upper, key=lambda v: v.x)

    # Pull slightly inward from fingertips to wrist center
    wrist_l = Vector((leftmost.x * 0.90, leftmost.y, leftmost.z))
    wrist_r = Vector((rightmost.x * 0.90, rightmost.y, rightmost.z))
    return wrist_l, wrist_r


def build_quankfree_armature(char_obj):
    wrist_l, wrist_r = estimate_arm_endpoints(char_obj)

    sh_l = Vector((-0.22, 0.0, 1.44))
    sh_r = Vector((0.22, 0.0, 1.44))
    el_l = sh_l.lerp(wrist_l, 0.50)
    el_r = sh_r.lerp(wrist_r, 0.50)

    # Blender Z-up bone definitions (head, tail, parent) matching QuankFree's 12 bones!
    bone_layout = [
        ("Pelvis",     Vector((0.0, 0.0, 0.94)),  Vector((0.0, 0.0, 1.08)),  None),
        ("Abdomen",    Vector((0.0, 0.0, 1.08)),  Vector((0.0, 0.0, 1.24)),  "Pelvis"),
        ("Chest",      Vector((0.0, 0.0, 1.24)),  Vector((0.0, 0.0, 1.54)),  "Abdomen"),
        ("Head",       Vector((0.0, 0.0, 1.54)),  Vector((0.0, 0.0, 1.82)),  "Chest"),
        ("UpperArm_L", sh_l,                      el_l,                       "Chest"),
        ("Forearm_L",  el_l,                      wrist_l,                    "UpperArm_L"),
        ("UpperArm_R", sh_r,                      el_r,                       "Chest"),
        ("Forearm_R",  el_r,                      wrist_r,                    "UpperArm_R"),
        ("Thigh_L",    Vector((-0.11, 0.0, 0.90)), Vector((-0.12, 0.0, 0.46)), "Pelvis"),
        ("Shin_L",     Vector((-0.12, 0.0, 0.46)), Vector((-0.12, 0.0, 0.04)), "Thigh_L"),
        ("Thigh_R",    Vector((0.11, 0.0, 0.90)),  Vector((0.12, 0.0, 0.46)),  "Pelvis"),
        ("Shin_R",     Vector((0.12, 0.0, 0.46)),  Vector((0.12, 0.0, 0.04)),  "Thigh_R"),
    ]

    arm_data = bpy.data.armatures.new("Skeleton3D")
    arm_obj = bpy.data.objects.new("Skeleton3D", arm_data)
    bpy.context.collection.objects.link(arm_obj)

    bpy.ops.object.select_all(action="DESELECT")
    arm_obj.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode="EDIT")

    ebones = {}
    for bname, head, tail, parent_name in bone_layout:
        eb = arm_data.edit_bones.new(bname)
        eb.head = head
        eb.tail = tail
        if parent_name and parent_name in ebones:
            eb.parent = ebones[parent_name]
            eb.use_connect = False
        ebones[bname] = eb

    bpy.ops.object.mode_set(mode="OBJECT")
    return arm_obj, bone_layout


def point_segment_dist(p, a, b):
    ab = b - a
    ab_len2 = ab.length_squared
    if ab_len2 < 1e-8:
        return (p - a).length
    t = max(0.0, min(1.0, (p - a).dot(ab) / ab_len2))
    proj = a + ab * t
    return (p - proj).length


def bind_with_auto_weights_and_fallback(char_obj, arm_obj, bone_layout):
    # Ensure vertex groups exist for all 12 bones
    for bname, _, _, _ in bone_layout:
        if bname not in char_obj.vertex_groups:
            char_obj.vertex_groups.new(name=bname)

    bpy.ops.object.select_all(action="DESELECT")
    char_obj.select_set(True)
    arm_obj.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj

    try:
        bpy.ops.object.parent_set(type="ARMATURE_AUTO")
    except Exception as exc:
        print(f"[RigCharacter] Heat auto-weight warning ({exc}); using smooth distance skinning fallback.")
        bpy.ops.object.parent_set(type="ARMATURE_NAME")

    # Guarantee 100% of vertices have non-zero normalized bone weights (prevents stray frozen verts!)
    fixed_verts = 0
    for v in char_obj.data.vertices:
        total_w = sum(g.weight for g in v.groups)
        if total_w > 0.01:
            continue
        # Smooth inverse-distance weight across the 2 nearest bones
        dists = []
        for bname, head, tail, _ in bone_layout:
            d = point_segment_dist(v.co, head, tail)
            dists.append((d, bname))
        dists.sort(key=lambda x: x[0])
        d0, b0 = dists[0]
        d1, b1 = dists[1]
        if d0 < 0.02 or d1 > d0 * 2.2:
            char_obj.vertex_groups[b0].add([v.index], 1.0, "REPLACE")
        else:
            w0 = 1.0 / (d0 + 0.01)
            w1 = 1.0 / (d1 + 0.01)
            s = w0 + w1
            char_obj.vertex_groups[b0].add([v.index], w0 / s, "REPLACE")
            char_obj.vertex_groups[b1].add([v.index], w1 / s, "REPLACE")
        fixed_verts += 1

    print(f"[RigCharacter] Bound {len(char_obj.data.vertices)} verts to 12-bone Skeleton3D (fallback-weighted {fixed_verts} verts).")


def main():
    input_glb, output_glb, rot_z_deg = parse_args()
    if not os.path.isfile(input_glb):
        raise FileNotFoundError(f"Input .glb not found: {input_glb}")
    os.makedirs(os.path.dirname(output_glb), exist_ok=True)

    clear_scene()
    char_obj = import_and_normalize_mesh(input_glb, rot_z_deg)
    arm_obj, bone_layout = build_quankfree_armature(char_obj)
    bind_with_auto_weights_and_fallback(char_obj, arm_obj, bone_layout)

    bpy.ops.object.select_all(action="DESELECT")
    arm_obj.select_set(True)
    char_obj.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj

    bpy.ops.export_scene.gltf(
        filepath=output_glb,
        export_format="GLB",
        use_selection=True,
        export_skins=True,
        export_apply=False,
        export_yup=True,
    )
    print(f"[RigCharacter] Exported rigged character -> {output_glb}")


if __name__ == "__main__":
    main()
