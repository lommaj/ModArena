"""
QuankFree Arena — Headless Blender Character Dismemberment Auto-Slicer
======================================================================
Slices any static or rigged humanoid .glb character at anatomical joints
(neck, shoulders, elbows, hips, knees, waist) using bmesh.ops.bisect_plane,
caps the open cut loops with subtle organic jaggedness, assigns a dedicated
wet-crimson PBR gore material ONLY to the newly capped faces (leaving all
original skin/clothing/armor UVs completely untouched), aligns each detached
limb's pivot to its bone origin, and exports individual static .glb gibs:

  gib_head.glb, gib_chest.glb, gib_pelvis.glb,
  gib_upperarm_l.glb, gib_forearm_l.glb, gib_upperarm_r.glb, gib_forearm_r.glb,
  gib_thigh_l.glb, gib_shin_l.glb, gib_thigh_r.glb, gib_shin_r.glb

Usage:
  /Applications/Blender.app/Contents/MacOS/Blender --background \
    --python tools/slice_character_gibs.py -- <input.glb> <output_dir> [--jagged 0.006]
"""

import os
import sys
import json
import math
import random
import bpy
import bmesh
from mathutils import Vector, Matrix


def parse_args():
    argv = sys.argv
    if "--" in argv:
        argv = argv[argv.index("--") + 1 :]
    else:
        argv = []
    if len(argv) < 2:
        print("Usage: blender --background --python tools/slice_character_gibs.py -- <input.glb> <output_dir> [--jagged 0.006]")
        sys.exit(2)
    input_glb = os.path.abspath(argv[0])
    output_dir = os.path.abspath(argv[1])
    jagged = 0.006
    for i, a in enumerate(argv[2:]):
        if a == "--jagged" and i + 3 < len(argv):
            jagged = float(argv[i + 3])
    return input_glb, output_dir, jagged


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def create_gore_material():
    mat = bpy.data.materials.new(name="Gore_CutCap")
    if mat.node_tree is None:
        mat.use_nodes = True
    nt = mat.node_tree
    bsdf = None
    for n in nt.nodes:
        if n.type == "BSDF_PRINCIPLED":
            bsdf = n
            break
    if bsdf is None:
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (0.42, 0.018, 0.022, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.20
    if "Metallic" in bsdf.inputs:
        bsdf.inputs["Metallic"].default_value = 0.05
    if "Coat Weight" in bsdf.inputs:
        bsdf.inputs["Coat Weight"].default_value = 0.85
    if "Coat Roughness" in bsdf.inputs:
        bsdf.inputs["Coat Roughness"].default_value = 0.12
    if "Emission Color" in bsdf.inputs:
        bsdf.inputs["Emission Color"].default_value = (0.18, 0.008, 0.01, 1.0)
    if "Emission Strength" in bsdf.inputs:
        bsdf.inputs["Emission Strength"].default_value = 0.35
    return mat


def find_armature_joints():
    """Attempts to read exact joint positions in Blender world Z-up space from an imported Armature."""
    arm = None
    for obj in bpy.data.objects:
        if obj.type == "ARMATURE":
            arm = obj
            break
    if arm is None:
        return {}

    aliases = {
        "pelvis": ["pelvis", "hips", "mixamorig:hips", "root"],
        "chest": ["chest", "spine2", "upperchest", "mixamorig:spine2"],
        "head": ["head", "neck", "mixamorig:head", "mixamorig:neck"],
        "upperarm_l": ["upperarm_l", "leftarm", "upper_arm.l", "mixamorig:leftarm"],
        "forearm_l": ["forearm_l", "leftforearm", "forearm.l", "mixamorig:leftforearm"],
        "upperarm_r": ["upperarm_r", "rightarm", "upper_arm.r", "mixamorig:rightarm"],
        "forearm_r": ["forearm_r", "rightforearm", "forearm.r", "mixamorig:rightforearm"],
        "thigh_l": ["thigh_l", "leftupleg", "thigh.l", "mixamorig:leftupleg"],
        "shin_l": ["shin_l", "leftleg", "shin.l", "mixamorig:leftleg"],
        "thigh_r": ["thigh_r", "rightupleg", "thigh.r", "mixamorig:rightupleg"],
        "shin_r": ["shin_r", "rightleg", "shin.r", "mixamorig:rightleg"],
    }

    joints = {}
    wm = arm.matrix_world
    for bone in arm.data.bones:
        low = bone.name.lower()
        for key, names in aliases.items():
            if key in joints:
                continue
            if any(low == n or low.endswith(n) for n in names):
                joints[key] = wm @ bone.head_local
    return joints


def freeze_combined_mesh():
    """Evaluates modifiers/armatures on all imported meshes and merges them into one clean static world-space mesh."""
    depsgraph = bpy.context.evaluated_depsgraph_get()
    mesh_objs = [o for o in bpy.data.objects if o.type == "MESH"]
    if not mesh_objs:
        raise RuntimeError("No MESH objects found inside input .glb")

    frozen_objs = []
    for obj in mesh_objs:
        eval_obj = obj.evaluated_get(depsgraph)
        mesh_copy = bpy.data.meshes.new_from_object(eval_obj, preserve_all_data_layers=True, depsgraph=depsgraph)
        mesh_copy.transform(obj.matrix_world)
        new_obj = bpy.data.objects.new(f"Frozen_{obj.name}", mesh_copy)
        bpy.context.collection.objects.link(new_obj)
        frozen_objs.append(new_obj)

    bpy.ops.object.select_all(action="DESELECT")
    for fo in frozen_objs:
        fo.select_set(True)
    bpy.context.view_layer.objects.active = frozen_objs[0]
    if len(frozen_objs) > 1:
        bpy.ops.object.join()
    combined = bpy.context.view_layer.objects.active
    combined.name = "CharacterFrozenBase"
    return combined


def compute_joints(mesh_obj, arm_joints):
    """Computes anatomical joint coordinates in Blender world Z-up space (falling back to bbox ratios)."""
    verts = [v.co for v in mesh_obj.data.vertices]
    min_x = min(v.x for v in verts)
    max_x = max(v.x for v in verts)
    min_y = min(v.y for v in verts)
    max_y = max(v.y for v in verts)
    min_z = min(v.z for v in verts)
    max_z = max(v.z for v in verts)

    h = max(max_z - min_z, 0.5)
    cx = (min_x + max_x) * 0.5
    cy = (min_y + max_y) * 0.5
    shoulder_x = max((max_x - min_x) * 0.21, 0.18)
    elbow_x = max((max_x - min_x) * 0.34, 0.32)
    hip_x = max(shoulder_x * 0.50, 0.095)

    fallback = {
        "pelvis": Vector((cx, cy, min_z + h * 0.52)),
        "abdomen": Vector((cx, cy, min_z + h * 0.59)),
        "chest": Vector((cx, cy, min_z + h * 0.69)),
        "head": Vector((cx, cy, min_z + h * 0.845)),
        "upperarm_l": Vector((cx - shoulder_x, cy, min_z + h * 0.785)),
        "forearm_l": Vector((cx - elbow_x, cy, min_z + h * 0.635)),
        "upperarm_r": Vector((cx + shoulder_x, cy, min_z + h * 0.785)),
        "forearm_r": Vector((cx + elbow_x, cy, min_z + h * 0.635)),
        "thigh_l": Vector((cx - hip_x, cy, min_z + h * 0.495)),
        "shin_l": Vector((cx - hip_x, cy, min_z + h * 0.265)),
        "thigh_r": Vector((cx + hip_x, cy, min_z + h * 0.495)),
        "shin_r": Vector((cx + hip_x, cy, min_z + h * 0.265)),
    }

    joints = {}
    for k, v in fallback.items():
        joints[k] = arm_joints[k].copy() if k in arm_joints else v
    return joints, (min_x, max_x, min_z, max_z)


def bisect_and_cap(bm, plane_co, plane_no, gore_mat_idx, jagged, rng):
    """
    Slices bmesh along (plane_co, plane_no), removes geometry on the +plane_no (outer) side,
    fills open cut loops, applies jagged organic tear noise to cut vertices, and assigns
    ONLY the newly created cap faces to gore_mat_idx.
    """
    geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
    if not geom:
        return
    res = bmesh.ops.bisect_plane(
        bm,
        geom=geom,
        dist=0.0002,
        plane_co=plane_co,
        plane_no=plane_no.normalized(),
        use_snap_center=False,
        clear_outer=True,
        clear_inner=False,
    )
    cut_elems = res.get("geom_cut", [])
    cut_edges = [e for e in cut_elems if isinstance(e, bmesh.types.BMEdge) and e.is_valid]
    cut_verts = [v for v in cut_elems if isinstance(v, bmesh.types.BMVert) and v.is_valid]

    # Subtle organic jaggedness along the cut seam
    if jagged > 0.0 and cut_verts:
        nrm = plane_no.normalized()
        for v in cut_verts:
            v.co += nrm * rng.uniform(-jagged, jagged)

    # Fill open boundary cut edges to form a solid cross-section cap
    boundary_cut_edges = [e for e in cut_edges if e.is_boundary]
    if boundary_cut_edges:
        existing_faces = set(bm.faces[:])
        try:
            bmesh.ops.holes_fill(bm, edges=boundary_cut_edges, sides=0)
        except Exception:
            try:
                bmesh.ops.edgeloop_fill(bm, edges=boundary_cut_edges)
            except Exception:
                pass
        new_faces = [f for f in bm.faces[:] if f not in existing_faces and f.is_valid]
        for f in new_faces:
            f.material_index = gore_mat_idx
            # Ensure cap face normal points outward along +plane_no
            if f.normal.dot(plane_no) < 0.0:
                f.normal_flip()
        if new_faces:
            bmesh.ops.triangulate(bm, faces=new_faces)


def slice_segment(source_obj, seg_name, pivot, planes, gore_mat_idx, jagged, seed):
    """Creates a clean sliced mesh object for one limb segment with pivot aligned to `pivot`."""
    rng = random.Random(seed)
    bm = bmesh.new()
    bm.from_mesh(source_obj.data)
    bm.faces.ensure_lookup_table()
    bm.edges.ensure_lookup_table()
    bm.verts.ensure_lookup_table()

    for plane_co, plane_no in planes:
        bisect_and_cap(bm, plane_co, plane_no, gore_mat_idx, jagged, rng)

    if len(bm.faces) == 0:
        bm.free()
        return None

    # Shift vertices so the segment pivot sits cleanly at local (0, 0, 0)
    bmesh.ops.translate(bm, verts=bm.verts[:], vec=-pivot)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])

    mesh = bpy.data.meshes.new(name=f"Mesh_{seg_name}")
    bm.to_mesh(mesh)
    bm.free()

    # Preserve all original character materials + Gore_CutCap slot
    for m in source_obj.data.materials:
        mesh.materials.append(m)

    obj = bpy.data.objects.new(name=seg_name, object_data=mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def build_segment_cut_specs(joints, bbox):
    """
    Defines the bisect planes (plane_co, plane_no pointing toward REMOVED outer side)
    for all 11 QuankFree anatomical segments in Blender Z-up space.
    """
    min_x, max_x, min_z, max_z = bbox
    h = max_z - min_z
    cx = (joints["pelvis"].x + joints["chest"].x) * 0.5
    hip_z = joints["thigh_l"].z
    knee_z = joints["shin_l"].z
    waist_z = (joints["pelvis"].z + joints["chest"].z) * 0.48
    neck_z = joints["head"].z

    sh_l = joints["upperarm_l"]
    sh_r = joints["upperarm_r"]
    el_l = joints["forearm_l"]
    el_r = joints["forearm_r"]

    # Arm vector from shoulder to elbow (supports both A-pose and T-pose!)
    arm_l_dir = (el_l - sh_l)
    arm_l_dir = arm_l_dir.normalized() if arm_l_dir.length > 0.05 else Vector((-0.55, 0.0, -0.83)).normalized()
    arm_r_dir = (el_r - sh_r)
    arm_r_dir = arm_r_dir.normalized() if arm_r_dir.length > 0.05 else Vector((0.55, 0.0, -0.83)).normalized()

    # Keep only the upper side (exclude arms from torso cuts, exclude torso from arm cuts)
    # Note: plane_no points toward what gets REMOVED (clear_outer=True)!
    return {
        "gib_head": (
            joints["head"],
            [(Vector((cx, 0.0, neck_z)), Vector((0.0, 0.0, -1.0)))],
        ),
        "gib_chest": (
            joints["chest"],
            [
                (Vector((cx, 0.0, neck_z)), Vector((0.0, 0.0, 1.0))),
                (Vector((cx, 0.0, waist_z)), Vector((0.0, 0.0, -1.0))),
                (sh_l, Vector((-1.0, 0.0, 0.0))),
                (sh_r, Vector((1.0, 0.0, 0.0))),
            ],
        ),
        "gib_pelvis": (
            joints["pelvis"],
            [
                (Vector((cx, 0.0, waist_z)), Vector((0.0, 0.0, 1.0))),
                (Vector((cx, 0.0, hip_z)), Vector((0.0, 0.0, -1.0))),
            ],
        ),
        "gib_upperarm_l": (
            sh_l,
            [
                (sh_l, Vector((1.0, 0.0, 0.0))),
                (el_l, arm_l_dir),
                (Vector((cx, 0.0, waist_z - h * 0.06)), Vector((0.0, 0.0, -1.0))),
            ],
        ),
        "gib_forearm_l": (
            el_l,
            [
                (el_l, -arm_l_dir),
                (Vector((sh_l.x + 0.02, 0.0, 0.0)), Vector((1.0, 0.0, 0.0))),
            ],
        ),
        "gib_upperarm_r": (
            sh_r,
            [
                (sh_r, Vector((-1.0, 0.0, 0.0))),
                (el_r, arm_r_dir),
                (Vector((cx, 0.0, waist_z - h * 0.06)), Vector((0.0, 0.0, -1.0))),
            ],
        ),
        "gib_forearm_r": (
            el_r,
            [
                (el_r, -arm_r_dir),
                (Vector((sh_r.x - 0.02, 0.0, 0.0)), Vector((-1.0, 0.0, 0.0))),
            ],
        ),
        "gib_thigh_l": (
            joints["thigh_l"],
            [
                (Vector((cx, 0.0, hip_z)), Vector((0.0, 0.0, 1.0))),
                (Vector((cx, 0.0, knee_z)), Vector((0.0, 0.0, -1.0))),
                (Vector((cx, 0.0, 0.0)), Vector((1.0, 0.0, 0.0))),
            ],
        ),
        "gib_shin_l": (
            joints["shin_l"],
            [
                (Vector((cx, 0.0, knee_z)), Vector((0.0, 0.0, 1.0))),
                (Vector((cx, 0.0, 0.0)), Vector((1.0, 0.0, 0.0))),
            ],
        ),
        "gib_thigh_r": (
            joints["thigh_r"],
            [
                (Vector((cx, 0.0, hip_z)), Vector((0.0, 0.0, 1.0))),
                (Vector((cx, 0.0, knee_z)), Vector((0.0, 0.0, -1.0))),
                (Vector((cx, 0.0, 0.0)), Vector((-1.0, 0.0, 0.0))),
            ],
        ),
        "gib_shin_r": (
            joints["shin_r"],
            [
                (Vector((cx, 0.0, knee_z)), Vector((0.0, 0.0, 1.0))),
                (Vector((cx, 0.0, 0.0)), Vector((-1.0, 0.0, 0.0))),
            ],
        ),
    }


def main():
    input_glb, output_dir, jagged = parse_args()
    if not os.path.isfile(input_glb):
        raise FileNotFoundError(f"Input .glb not found: {input_glb}")
    os.makedirs(output_dir, exist_ok=True)

    clear_scene()
    bpy.ops.import_scene.gltf(filepath=input_glb)

    arm_joints = find_armature_joints()
    combined = freeze_combined_mesh()
    gore_mat = create_gore_material()
    combined.data.materials.append(gore_mat)
    gore_mat_idx = len(combined.data.materials) - 1

    joints, bbox = compute_joints(combined, arm_joints)
    cut_specs = build_segment_cut_specs(joints, bbox)

    manifest = {
        "source_glb": os.path.basename(input_glb),
        "jagged_noise": jagged,
        "used_armature_joints": list(arm_joints.keys()),
        "segments": {},
    }

    for idx, (seg_name, (pivot, planes)) in enumerate(cut_specs.items()):
        seg_obj = slice_segment(combined, seg_name, pivot, planes, gore_mat_idx, jagged, seed=1337 + idx)
        if seg_obj is None:
            print(f"[SliceGibs] WARNING: Segment {seg_name} produced 0 faces — skipped.")
            continue

        out_path = os.path.join(output_dir, f"{seg_name}.glb")
        bpy.ops.object.select_all(action="DESELECT")
        seg_obj.select_set(True)
        bpy.context.view_layer.objects.active = seg_obj
        bpy.ops.export_scene.gltf(
            filepath=out_path,
            export_format="GLB",
            use_selection=True,
            export_apply=True,
            export_yup=True,
        )
        tri_count = sum(max(len(p.vertices) - 2, 1) for p in seg_obj.data.polygons)
        manifest["segments"][seg_name] = {
            "file": f"{seg_name}.glb",
            "triangles": tri_count,
            "pivot_blender": [round(pivot.x, 4), round(pivot.y, 4), round(pivot.z, 4)],
        }
        print(f"[SliceGibs] Exported {out_path} ({tri_count} tris)")
        bpy.data.objects.remove(seg_obj, do_unlink=True)

    manifest_path = os.path.join(output_dir, "gibs_manifest.json")
    with open(manifest_path, "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=2)
    print(f"[SliceGibs] Done! Exported {len(manifest['segments'])} sliced gib .glb files -> {output_dir}")


if __name__ == "__main__":
    main()
