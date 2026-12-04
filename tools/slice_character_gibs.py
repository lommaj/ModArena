"""
QuankFree Arena — Headless Blender Character Dismemberment Auto-Slicer
======================================================================
Slices any static or rigged humanoid .glb character at anatomical joints
(neck, shoulders, elbows, hips, knees, waist) using bone-group isolation +
bmesh.ops.bisect_plane, caps every open cut loop with clean fan-triangulated
wet-crimson PBR gore cross-sections (zero holes_fill corruption, leaving all
original skin/clothing/armor UVs untouched), aligns each detached limb's pivot
to its bone origin, and exports individual static .glb gibs:

  gib_head.glb, gib_chest.glb, gib_pelvis.glb,
  gib_upperarm_l.glb, gib_forearm_l.glb, gib_upperarm_r.glb, gib_forearm_r.glb,
  gib_thigh_l.glb, gib_shin_l.glb, gib_thigh_r.glb, gib_shin_r.glb

Usage:
  /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
    --python tools/slice_character_gibs.py -- <input.glb> <output_dir> [--jagged 0.004]
"""

import os
import sys
import json
import random
from collections import deque
import bpy
import bmesh
from mathutils import Vector


def parse_args():
    argv = sys.argv
    if "--" in argv:
        argv = argv[argv.index("--") + 1 :]
    else:
        argv = []
    if len(argv) < 2:
        print("Usage: blender --background --factory-startup --python tools/slice_character_gibs.py -- <input.glb> <output_dir> [--jagged 0.004]")
        sys.exit(2)
    input_glb = os.path.abspath(argv[0])
    output_dir = os.path.abspath(argv[1])
    jagged = 0.004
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
    bsdf.inputs["Base Color"].default_value = (0.36, 0.015, 0.018, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.22
    if "Metallic" in bsdf.inputs:
        bsdf.inputs["Metallic"].default_value = 0.04
    if "Coat Weight" in bsdf.inputs:
        bsdf.inputs["Coat Weight"].default_value = 0.80
    if "Coat Roughness" in bsdf.inputs:
        bsdf.inputs["Coat Roughness"].default_value = 0.14
    if "Emission Color" in bsdf.inputs:
        bsdf.inputs["Emission Color"].default_value = (0.12, 0.006, 0.008, 1.0)
    if "Emission Strength" in bsdf.inputs:
        bsdf.inputs["Emission Strength"].default_value = 0.18
    return mat


def find_armature_joints():
    """Reads exact joint head positions in Blender world Z-up space from an imported Armature."""
    arm = None
    for obj in bpy.data.objects:
        if obj.type == "ARMATURE":
            arm = obj
            break
    if arm is None:
        return {}

    aliases = {
        "pelvis": ["pelvis", "hips", "mixamorig:hips", "root"],
        "abdomen": ["abdomen", "spine", "spine1", "mixamorig:spine"],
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
    """Evaluates modifiers/armatures while preserving vertex groups so we can isolate limbs cleanly."""
    depsgraph = bpy.context.evaluated_depsgraph_get()
    mesh_objs = [o for o in bpy.data.objects if o.type == "MESH"]
    if not mesh_objs:
        raise RuntimeError("No MESH objects found inside input .glb")

    frozen_objs = []
    for obj in mesh_objs:
        eval_obj = obj.evaluated_get(depsgraph)
        mesh_copy = bpy.data.meshes.new_from_object(eval_obj, preserve_all_data_layers=True, depsgraph=depsgraph)
        mesh_copy.transform(obj.matrix_world)
        mesh_copy.validate(clean_customdata=True)
        new_obj = bpy.data.objects.new(f"Frozen_{obj.name}", mesh_copy)
        # Copy vertex group names (weights are preserved in mesh_copy's deform layer!)
        for vg in obj.vertex_groups:
            new_obj.vertex_groups.new(name=vg.name)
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


def extract_boundary_loops(cut_edges):
    """Walks boundary edges produced by bisect_plane into clean ordered vertex loops."""
    adj = {}
    valid_edges = [e for e in cut_edges if e.is_valid and e.is_boundary]
    for e in valid_edges:
        v0, v1 = e.verts[0], e.verts[1]
        adj.setdefault(v0, []).append((v1, e))
        adj.setdefault(v1, []).append((v0, e))

    visited_edges = set()
    loops = []

    for start_edge in valid_edges:
        if start_edge in visited_edges:
            continue
        loop = [start_edge.verts[0]]
        cur = start_edge.verts[1]
        visited_edges.add(start_edge)
        closed = False

        while True:
            if cur == loop[0]:
                closed = True
                break
            loop.append(cur)
            nxt = None
            nxt_edge = None
            for nb, e in adj.get(cur, []):
                if e not in visited_edges:
                    nxt = nb
                    nxt_edge = e
                    break
            if nxt is None:
                break
            visited_edges.add(nxt_edge)
            cur = nxt

        if len(loop) >= 3 and (closed or (loop[0].co - loop[-1].co).length < 0.03):
            loops.append(loop)

    return loops


def bisect_and_cap(bm, plane_co, plane_no, gore_mat_idx, jagged, rng):
    """
    Slices bmesh along (plane_co, plane_no), removes geometry on the +plane_no (outer) side,
    and caps each cut loop with an explicit fan of valid triangles assigned to gore_mat_idx.
    Never calls bmesh.ops.holes_fill (which can corrupt vertices on non-manifold AI meshes).
    """
    nrm = plane_no.normalized()
    geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
    if not geom:
        return
    res = bmesh.ops.bisect_plane(
        bm,
        geom=geom,
        dist=0.0003,
        plane_co=plane_co,
        plane_no=nrm,
        use_snap_center=False,
        clear_outer=True,
        clear_inner=False,
    )
    cut_elems = res.get("geom_cut", [])
    cut_edges = [e for e in cut_elems if isinstance(e, bmesh.types.BMEdge) and e.is_valid]
    cut_verts = [v for v in cut_elems if isinstance(v, bmesh.types.BMVert) and v.is_valid]

    # Subtle organic jaggedness along the cut seam
    if jagged > 0.0 and cut_verts:
        for v in cut_verts:
            v.co += nrm * rng.uniform(-jagged, jagged)

    # Cap every closed boundary cut loop with a clean fan of valid gore triangles
    loops = extract_boundary_loops(cut_edges)
    for loop in loops:
        # Guard against degenerate tiny loops or absurdly huge loops
        coords = [v.co for v in loop if v.is_valid]
        if len(coords) < 3:
            continue
        centroid = sum(coords, Vector((0.0, 0.0, 0.0))) / float(len(coords))
        max_r = max((c - centroid).length for c in coords)
        if max_r < 0.004 or max_r > 0.32:
            continue

        # Slight rounded flesh bulge in the center of the stump
        center_v = bm.verts.new(centroid + nrm * 0.005)
        n = len(loop)
        for i in range(n):
            v0 = loop[i]
            v1 = loop[(i + 1) % n]
            if not (v0.is_valid and v1.is_valid) or v0 == v1:
                continue
            try:
                f = bm.faces.new((v0, v1, center_v))
                f.material_index = gore_mat_idx
                f.normal_update()
                if f.normal.dot(nrm) < 0.0:
                    f.normal_flip()
            except ValueError:
                pass


def keep_largest_island(bm, target_point):
    """Keeps the connected face island with the most faces (breaking ties by closeness to target_point)."""
    bm.faces.ensure_lookup_table()
    if len(bm.faces) == 0:
        return

    visited = set()
    islands = []
    for f in bm.faces:
        if f in visited:
            continue
        island = []
        q = deque([f])
        visited.add(f)
        while q:
            cur = q.popleft()
            island.append(cur)
            for e in cur.edges:
                for lf in e.link_faces:
                    if lf not in visited:
                        visited.add(lf)
                        q.append(lf)
        islands.append(island)

    if len(islands) <= 1:
        return

    # Pick the island that is both substantial and close to target_point
    def score_island(faces):
        center = sum((f.calc_center_median() for f in faces), Vector((0, 0, 0))) / float(len(faces))
        dist = (center - target_point).length
        return len(faces) / (1.0 + dist * 4.0)

    best = max(islands, key=score_island)
    best_set = set(best)
    drop_faces = [f for f in bm.faces if f not in best_set]
    if drop_faces:
        bmesh.ops.delete(bm, geom=drop_faces, context="FACES")
    orphan_verts = [v for v in bm.verts if len(v.link_faces) == 0]
    if orphan_verts:
        bmesh.ops.delete(bm, geom=orphan_verts, context="VERTS")


def compute_dominant_bone_per_vertex(mesh_obj):
    """Returns a list mapping vertex index -> lowercase dominant bone group name (or '' if unrigged)."""
    if not mesh_obj.vertex_groups:
        return None
    vg_names = {vg.index: vg.name.lower() for vg in mesh_obj.vertex_groups}
    dom = []
    for v in mesh_obj.data.vertices:
        best_name = ""
        best_w = -1.0
        for g in v.groups:
            if g.weight > best_w:
                best_w = g.weight
                best_name = vg_names.get(g.group, "")
        dom.append(best_name)
    return dom


def slice_segment(source_obj, dom_bones, seg_name, pivot, allowed_bones, planes, gore_mat_idx, jagged, seed):
    """Creates a clean, anatomically isolated, gore-capped mesh object for one limb segment."""
    rng = random.Random(seed)
    bm = bmesh.new()
    bm.from_mesh(source_obj.data)
    bm.verts.ensure_lookup_table()
    bm.edges.ensure_lookup_table()
    bm.faces.ensure_lookup_table()

    # Step 1: Isolate ONLY the target limb & its immediate neighbor bones (prevents arms in pelvis / hands in thighs!)
    if dom_bones is not None and allowed_bones:
        allowed_set = set(allowed_bones)
        drop_faces = []
        for f in bm.faces:
            if not any(dom_bones[v.index] in allowed_set for v in f.verts):
                drop_faces.append(f)
        if drop_faces:
            bmesh.ops.delete(bm, geom=drop_faces, context="FACES")
        orphan_verts = [v for v in bm.verts if len(v.link_faces) == 0]
        if orphan_verts:
            bmesh.ops.delete(bm, geom=orphan_verts, context="VERTS")

    # Weld tiny marching-cubes micro-seams before bisecting
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.0005)

    # Step 2: Clean joint bisects + explicit fan-triangulated gore cross-section caps
    for plane_co, plane_no in planes:
        bisect_and_cap(bm, plane_co, plane_no, gore_mat_idx, jagged, rng)

    # Step 3: Remove any stray disconnected fragments
    keep_largest_island(bm, pivot)

    if len(bm.faces) == 0:
        bm.free()
        return None

    # Shift vertices so the segment pivot sits cleanly at local (0, 0, 0)
    bmesh.ops.translate(bm, verts=bm.verts[:], vec=-pivot)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])

    mesh = bpy.data.meshes.new(name=f"Mesh_{seg_name}")
    bm.to_mesh(mesh)
    bm.free()
    mesh.validate(clean_customdata=True)

    # Preserve all original character materials + Gore_CutCap slot
    for m in source_obj.data.materials:
        mesh.materials.append(m)

    obj = bpy.data.objects.new(name=seg_name, object_data=mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def build_segment_cut_specs(joints, bbox):
    """
    Defines (pivot, allowed_bones, bisect_planes) for all 11 QuankFree anatomical segments
    in Blender Z-up space. plane_no points toward what gets REMOVED (clear_outer=True).
    """
    min_x, max_x, min_z, max_z = bbox
    cx = (joints["pelvis"].x + joints["chest"].x) * 0.5
    hip_z = joints["thigh_l"].z
    knee_z = joints["shin_l"].z
    waist_z = (joints["pelvis"].z + joints["chest"].z) * 0.49
    neck_z = joints["head"].z

    sh_l = joints["upperarm_l"]
    sh_r = joints["upperarm_r"]
    el_l = joints["forearm_l"]
    el_r = joints["forearm_r"]

    arm_l_dir = (el_l - sh_l)
    arm_l_dir = arm_l_dir.normalized() if arm_l_dir.length > 0.05 else Vector((-0.55, 0.0, -0.83)).normalized()
    arm_r_dir = (el_r - sh_r)
    arm_r_dir = arm_r_dir.normalized() if arm_r_dir.length > 0.05 else Vector((0.55, 0.0, -0.83)).normalized()

    return {
        "gib_head": (
            joints["head"],
            ["head", "chest"],
            [(Vector((cx, 0.0, neck_z)), Vector((0.0, 0.0, -1.0)))],
        ),
        "gib_chest": (
            joints["chest"],
            ["chest", "abdomen", "head", "upperarm_l", "upperarm_r"],
            [
                (Vector((cx, 0.0, neck_z)), Vector((0.0, 0.0, 1.0))),
                (Vector((cx, 0.0, waist_z)), Vector((0.0, 0.0, -1.0))),
                (sh_l, Vector((-1.0, 0.0, 0.0))),
                (sh_r, Vector((1.0, 0.0, 0.0))),
            ],
        ),
        "gib_pelvis": (
            joints["pelvis"],
            ["pelvis", "abdomen", "chest", "thigh_l", "thigh_r"],
            [
                (Vector((cx, 0.0, waist_z)), Vector((0.0, 0.0, 1.0))),
                (Vector((cx, 0.0, hip_z)), Vector((0.0, 0.0, -1.0))),
            ],
        ),
        "gib_upperarm_l": (
            sh_l,
            ["upperarm_l", "chest", "forearm_l"],
            [
                (sh_l, Vector((1.0, 0.0, 0.0))),
                (el_l, arm_l_dir),
            ],
        ),
        "gib_forearm_l": (
            el_l,
            ["forearm_l", "upperarm_l"],
            [
                (el_l, -arm_l_dir),
            ],
        ),
        "gib_upperarm_r": (
            sh_r,
            ["upperarm_r", "chest", "forearm_r"],
            [
                (sh_r, Vector((-1.0, 0.0, 0.0))),
                (el_r, arm_r_dir),
            ],
        ),
        "gib_forearm_r": (
            el_r,
            ["forearm_r", "upperarm_r"],
            [
                (el_r, -arm_r_dir),
            ],
        ),
        "gib_thigh_l": (
            joints["thigh_l"],
            ["thigh_l", "pelvis", "shin_l"],
            [
                (Vector((cx, 0.0, hip_z)), Vector((0.0, 0.0, 1.0))),
                (Vector((cx, 0.0, knee_z)), Vector((0.0, 0.0, -1.0))),
                (Vector((cx, 0.0, 0.0)), Vector((1.0, 0.0, 0.0))),
            ],
        ),
        "gib_shin_l": (
            joints["shin_l"],
            ["shin_l", "thigh_l"],
            [
                (Vector((cx, 0.0, knee_z)), Vector((0.0, 0.0, 1.0))),
                (Vector((cx, 0.0, 0.0)), Vector((1.0, 0.0, 0.0))),
            ],
        ),
        "gib_thigh_r": (
            joints["thigh_r"],
            ["thigh_r", "pelvis", "shin_r"],
            [
                (Vector((cx, 0.0, hip_z)), Vector((0.0, 0.0, 1.0))),
                (Vector((cx, 0.0, knee_z)), Vector((0.0, 0.0, -1.0))),
                (Vector((cx, 0.0, 0.0)), Vector((-1.0, 0.0, 0.0))),
            ],
        ),
        "gib_shin_r": (
            joints["shin_r"],
            ["shin_r", "thigh_r"],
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
    dom_bones = compute_dominant_bone_per_vertex(combined)
    gore_mat = create_gore_material()
    combined.data.materials.append(gore_mat)
    gore_mat_idx = len(combined.data.materials) - 1

    joints, bbox = compute_joints(combined, arm_joints)
    cut_specs = build_segment_cut_specs(joints, bbox)

    manifest = {
        "source_glb": os.path.basename(input_glb),
        "jagged_noise": jagged,
        "used_armature_joints": list(arm_joints.keys()),
        "bone_isolated": dom_bones is not None,
        "segments": {},
    }

    for idx, (seg_name, (pivot, allowed_bones, planes)) in enumerate(cut_specs.items()):
        seg_obj = slice_segment(
            combined, dom_bones, seg_name, pivot, allowed_bones, planes, gore_mat_idx, jagged, seed=1337 + idx
        )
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
