"""UE 5.9 commandlet for StageRosterGrip.ps1. Isolated build and reload only.

grips.json is keyed by SK_<roster>_<R|L>. Each record includes passed,
sha256 of the FBX, triangles and bounds [minXYZ,maxXYZ] in UE centimetres.
For a transplanted hand back, garment counts the cuff triangles and dorsal
counts the hand triangles. Their sum must equal the Outfit section.
When present, contact counts the articulated Hand section at slot 8.
Hand shares the character material with Outfit but has its own skin weights.
"""
import hashlib
import json
import math
import os
from pathlib import Path
import re

import unreal as u


ROOT = Path('C:/MA-Work/Grip104Stage')
GRIP = '/Game/Rigs/Grip/'
DEST = GRIP + 'Roster158'
NAMES = ('Q3_Ranger', 'Q3_Visor', 'UT_Commando', 'UT_Xan',
         'CS_CT', 'CS_T', 'Q3F_Trooper', 'Variant_Cryo')
SLOTS = ('Woven', 'Rubber', 'Leather', 'Ceramic', 'Binding', 'Titanium', 'Signal')
LIB = u.EditorAssetLibrary
EDITOR = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem) or u.get_default_object(u.SkeletalMeshEditorSubsystem)


def check(ok, message):
    if not ok:
        raise RuntimeError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest().upper()


def load(path, cls):
    obj = LIB.load_asset(path)
    check(isinstance(obj, cls) and obj.get_path_name() == path + '.' + path.split('/')[-1], 'Missing or redirected ' + path)
    return obj


def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def contact_count(label, row):
    sections = row.get('sections', {})
    check(isinstance(sections, dict), label + ' invalid sections')
    count = row.get('contact', 0)
    if 'contact' in row or 'Hand' in sections:
        check('dorsal' in row and type(count) is int and count > 0 and
              type(sections.get('Hand')) is int and count == sections['Hand'],
              label + ' invalid Hand manifest')
    return count


def configure():
    project = Path(u.Paths.convert_relative_path_to_full(u.Paths.get_project_file_path())).resolve()
    stage = project.parent
    check(project.name == 'RosterGrip.uproject' and stage.parent == ROOT and
          re.fullmatch(r'Ready-[a-f0-9]{32}', stage.name), 'Not a fresh roster grip scratch project')
    for path in (stage / 'Content' / 'Rigs/Grip/Roster158', stage / 'Inputs'):
        check(path.resolve() == path, 'Redirected path ' + str(path))
    phase = os.environ['MA_ROSTER_GRIP']
    check(phase in ('Build', 'Verify'), 'Unknown stage')
    src = read(stage / 'Source.json')
    check(Path(src['stage']) == stage and src['project'] == digest(project) and
          src['python'] == digest(Path(__file__).resolve()), 'Wrong project or importer')
    labels = src['labels']
    people = {x[:-2] for x in labels}
    check(len(people) in (1, len(NAMES)) and people <= {'SK_' + n for n in NAMES} and
          sorted(labels) == sorted(name + '_' + side for name in people for side in 'RL'), 'Expected complete roster pairs')
    for folder, listing in [('Content', src['dependencies']), ('Inputs', src['inputs'])]:
        for rel, value in listing.items():
            path = stage / folder / rel
            check(path.resolve().is_relative_to(stage / folder) and digest(path) == value, 'Modified dependency ' + rel)
    data = read(stage / 'Inputs/grips.json')
    check(len({'dorsal' in data[label] for label in labels}) == 1, 'Mixed cuff-only and dorsal grip inputs')
    check(len({bool(contact_count(label, data[label])) for label in labels}) == 1,
          'Mixed eight- and nine-slot grip inputs')
    for label in labels:
        row = data[label]
        check(row['passed'] is True and row['sha256'].upper() == src['inputs'][label + '.fbx'], 'Unverified ' + label)
    if phase == 'Build':
        check(not (stage / 'Content/Rigs/Grip/Roster158').exists(), 'Refusing to replace any packages')
    return stage, phase, labels, data


def bind_pose(model, side):
    # Ask the mesh, not just its USkeleton, for the actual local bind pose.
    view = u.SkeletalMeshComponent()
    view.set_skeletal_mesh_asset(model)
    check(view.get_num_bones() == 19 and str(view.get_bone_name(0)) == 'WristRig_' + side,
          model.get_name() + ' not an original 19-bone HandForge rig')
    pose = {}
    for i in range(view.get_num_bones()):
        bone = view.get_bone_name(i)
        transform = view.get_ref_pose_transform(i)
        basis = []
        for p in ((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)):
            v = transform.transform_location(u.Vector(*p))
            basis.extend((v.x, v.y, v.z))
        pose[str(bone)] = (str(view.get_parent_bone(bone)), basis)
    return pose


def ingest(stage, label, paints, dorsal):
    path = DEST + '/' + label
    check(not LIB.does_asset_exist(path) and not LIB.does_asset_exist(path + '_Skeleton'), 'Expected empty destination')
    ui = u.FbxImportUI()
    for key, value in dict(import_as_skeletal=True, import_mesh=True, import_materials=False,
                           import_textures=False, import_animations=False, create_physics_asset=False,
                           automated_import_should_detect_type=False,
                           mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH).items():
        ui.set_editor_property(key, value)
    ui.skeletal_mesh_import_data.set_editor_property('normal_import_method', u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task = u.AssetImportTask()
    task.filename = str(stage / 'Inputs' / (label + '.fbx'))
    task.destination_path = DEST
    task.destination_name = label
    task.factory = u.FbxFactory()
    task.automated = True
    task.replace_existing = False
    task.options = ui
    task.save = False
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    model, = [obj for obj in task.get_objects() if isinstance(obj, u.SkeletalMesh)]
    skeleton = model.get_editor_property('skeleton')
    check(model.get_path_name() == path + '.' + label and skeleton and
          skeleton.get_path_name() == path + '_Skeleton.' + label + '_Skeleton', 'Unexpected output ' + label)
    slots = model.get_editor_property('materials')
    for i, slot in enumerate(slots):
        key = str(slot.get_editor_property('imported_material_slot_name'))
        slot.set_editor_property('material_interface', paints[key])
        slots[i] = slot
    model.set_editor_property('materials', slots)
    if dorsal:
        # Half precision collapses narrow triangles at the actor's UV seams.
        # Keep all other LOD0 import settings, including the authored normals.
        settings = EDITOR.get_lod_build_settings(model, 0)
        settings.set_editor_property('bUseFullPrecisionUVs', True)
        EDITOR.set_lod_build_settings(model, 0, settings)
    check(LIB.save_loaded_asset(skeleton, False) and LIB.save_loaded_asset(model, False), 'Save failed ' + label)


def outfit_counts(label, row, total):
    # Legacy forearms have a cuff-only Outfit. New backs share the slot,
    # never the bone. Require an explicit positive split for the new layout.
    cuff = row.get('garment', total)
    hand = row.get('dorsal', 0)
    check(type(cuff) is int and cuff > 0 and type(hand) is int and cuff + hand == total,
          label + ' outfit triangle mismatch')
    if 'dorsal' in row:
        check(hand > 0 and isinstance(row.get('sections'), dict) and row['sections'].get('Outfit') == total and
              'garment' in row,
              label + ' incomplete dorsal manifest')
    return {'cuff': cuff, 'hand': hand}


def inspect_contact(label, geometry, pose, faces, expected):
    # Only the actual Hand faces count. Finger guards on the other materials
    # would otherwise allow a rigid palm to pass the mesh-wide bone check.
    check(len(faces) == expected, f'{label} Hand faces {len(faces)} vs {expected}')
    bones = tuple(pose)
    required = set(bones) - {'root', 'WristRig_' + label[-1]}
    active = set()
    vertices = {}
    for face in faces:
        tri, valid = geometry.get_triangle_indices(face)
        check(valid, f'{label} missing Hand face {face}')
        for vertex in (tri.x, tri.y, tri.z):
            if vertex in vertices:
                continue
            weights, valid = geometry.get_vertex_bone_weights(vertex)[-2:]
            check(valid and 1 <= len(weights) <= 2 and
                  all(0 <= w.bone_index < len(bones) and 0 < w.weight <= 1 for w in weights) and
                  abs(sum(w.weight for w in weights) - 1.) < .0001,
                  f'{label} invalid Hand weights at vertex {vertex}')
            joint = {bones[w.bone_index] for w in weights}
            # Glove.py blends only adjacent joints on a single chain.
            check(joint <= required and len(joint) == len(weights) and
                  (len(joint) == 1 or any(pose[b][0] in joint for b in joint)),
                  f'{label} invalid Hand joint combination at vertex {vertex}')
            vertices[vertex] = len(joint)
            active.update(joint)
    check(active == required, f'{label} missing Hand influences {sorted(required - active)}')
    return dict(contact=len(faces), contact_weighted=sorted(active),
                contact_blended=sum(n > 1 for n in vertices.values()))


def inspect_outfit(label, geometry, pose, expected, contact):
    # Read weights on the same dynamic mesh as the triangles. Its split
    # vertices need not share indices with the source SkinWeightModifier.
    bones = tuple(pose)
    owners = {}
    counts = {'cuff': 0, 'hand': 0}
    contact_faces = []
    for face in range(geometry.get_triangle_count()):
        slot, valid = geometry.get_triangle_material_id(face)
        check(valid, f'{label} missing material on face {face}')
        if slot == 8:
            contact_faces.append(face)
        if slot != 7:
            continue
        tri, valid = geometry.get_triangle_indices(face)
        check(valid, f'{label} missing Outfit face {face}')
        owner = None
        for vertex in (tri.x, tri.y, tri.z):
            if vertex not in owners:
                weights, valid = geometry.get_vertex_bone_weights(vertex)[-2:]
                check(valid and len(weights) == 1 and abs(weights[0].weight - 1.) < .0001 and
                      0 <= weights[0].bone_index < len(bones), f'{label} nonrigid Outfit vertex {vertex}')
                owners[vertex] = bones[weights[0].bone_index]
            bone = owners[vertex]
            check(bone in counts and (owner is None or owner == bone),
                  f'{label} unexpected or mixed Outfit influence at face {face}')
            owner = bone
        counts[owner] += 1
    check(counts == expected, f'{label} Outfit split {counts} vs {expected}')
    # Same axial plane as HemGap in ArenaGearProjection.cpp. Verify
    # the native back cannot replace any of the proximal ring samples.
    sign = 1 if label.endswith('_R') else -1
    wrist = (-7.79, sign * 5.96, -16.48)
    arm = (.868, -sign * .277, .41)
    length = math.hypot(*arm)
    rim = set()
    for vertex, owner in owners.items():
        p, valid = geometry.get_vertex_position(vertex)
        check(valid, f'{label} missing Outfit position {vertex}')
        xyz = (p.x, p.y, p.z)
        along = sum((x - w) * a for x, w, a in zip(xyz, wrist, arm)) / length
        if owner == 'cuff':
            check(-11.625 < along < -2.775, f'{label} displaced cuff vertex {vertex}')
            if abs(along + 11.6) < .025:
                rim.add(tuple(round(x, 3) for x in xyz))
        else:
            check(along > -2.775, f'{label} dorsal vertex inside forearm {vertex}')
    check(len(rim) >= 24, f'{label} missing terminal cuff ring')
    if contact:
        return counts, inspect_contact(label, geometry, pose, contact_faces, contact)
    check(not contact_faces, label + ' unexpected Hand section')
    return counts, {}


def inspect(label, row, paints, ref):
    path = DEST + '/' + label
    model = load(path, u.SkeletalMesh)
    skeleton = load(path + '_Skeleton', u.Skeleton)
    check(model.get_editor_property('skeleton') == skeleton and not model.get_editor_property('physics_asset') and
          EDITOR.get_lod_count(model) == 1 and EDITOR.get_num_sections(model, 0) == len(paints),
          label + ' skeleton/physics/LOD')
    precision = {}
    if 'dorsal' in row:
        # Verify is a fresh editor process. Never repair a defaulted asset here.
        settings = EDITOR.get_lod_build_settings(model, 0)
        precision['full_precision_uvs'] = settings.get_editor_property('bUseFullPrecisionUVs')
        check(precision['full_precision_uvs'] is True, label + ' missing full precision LOD0 UVs')
    slots = model.get_editor_property('materials')
    names = [str(s.get_editor_property('imported_material_slot_name')) for s in slots]
    check(sorted(names) == sorted(paints), label + ' missing or duplicate slot ' + str(names))
    check(names[7] == 'Outfit', label + ' expected Outfit at slot 7, found ' + str(names))
    contact = contact_count(label, row)
    if contact:
        check(tuple(names) == SLOTS + ('Outfit', 'Hand'), label + ' unexpected contact slot order')
    for slot, name in zip(slots, names):
        check(str(slot.get_editor_property('material_slot_name')) == name and
              slot.get_editor_property('material_interface') == paints[name], label + ' material ' + name)
    sections = {str(s.material_slot_name): int(s.num_triangles) for s in EDITOR.list_sections(model, 0)}
    count = sum(sections.values())
    check(set(sections) == set(names) and min(sections.values()) > 0 and count == row['triangles'],
          f'{label} expected {row["triangles"]} triangles, got {sections}')
    if 'sections' in row:
        check(row['sections'] == sections, label + ' per-slot triangle mismatch')
    expected = outfit_counts(label, row, sections['Outfit'])

    pose = bind_pose(model, label[-1])
    check(set(pose) == set(ref), label + ' mismatched bone names')
    for bone, (parent, basis) in pose.items():
        check(parent == ref[bone][0] and all(abs(a-b) < .001 for a, b in zip(basis, ref[bone][1])),
              label + ' mismatched bind transform or parent ' + bone)

    geometry, outcome = u.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
        model, u.DynamicMesh(), u.GeometryScriptCopyMeshFromAssetOptions(), u.GeometryScriptMeshReadLOD())
    check(outcome == u.GeometryScriptOutcomePins.SUCCESS and geometry.get_triangle_count() == count and
          geometry.get_num_uv_sets() == 1, label + ' source triangle or UV count')
    _, area, uv_area, _, _, valid, missing = geometry.get_mesh_uv_size_info(0, u.GeometryScriptMeshSelection())
    check(valid and not missing and math.isfinite(area) and math.isfinite(uv_area) and area > 0 and uv_area > 0,
          label + ' invalid or missing UV0')
    box = geometry.get_mesh_bounding_box()
    bounds = [[round(v, 5) for v in (p.x, p.y, p.z)] for p in (box.min, box.max)]
    check(all(0 < bounds[1][j] - bounds[0][j] < 100 for j in range(3)) and
          all(abs(bounds[i][j] - row['bounds'][i][j]) < .05 for i in range(2) for j in range(3)),
          f'{label} centimetre bounds {bounds} vs {row["bounds"]}')

    skin = u.SkinWeightModifier()
    check(skin.set_skeletal_mesh(model) and skin.get_num_vertices() > 0, label + ' missing source skin')
    active = set()
    for i in range(skin.get_num_vertices()):
        weights = skin.get_vertex_weights(i)
        check(abs(sum(weights.values()) - 1.) < .005 and min(weights.values()) >= 0, f'{label} vertex {i} weights')
        active.update(str(b) for b, w in weights.items() if w > 0)
    check(active == set(ref) - {'root', 'WristRig_' + label[-1]}, label + ' unexpected active bones ' + str(active))
    regions, contact_report = inspect_outfit(label, geometry, pose, expected, contact)
    return dict(precision, **contact_report, outfit=regions, skeleton=skeleton.get_path_name(), slots=names,
                sections=sections, triangles=count, bounds=bounds,
                vertices=EDITOR.get_num_verts(model, 0), bones=sorted(pose), weighted=sorted(active),
                materials={k: paints[k].get_path_name() for k in names}, area=round(area, 3), uv0_area=round(uv_area, 5))


def main():
    stage, phase, labels, records = configure()
    references = {side: bind_pose(load(GRIP + 'SK_Glove_' + side, u.SkeletalMesh), side) for side in 'RL'}
    paints = {key: load(GRIP + 'M_Grip_' + key, u.Material) for key in SLOTS}
    report = {}
    for label in labels:
        paints['Outfit'] = load('/Game/Rigs/Roster/M_' + label[:-2], u.Material)
        if 'contact' in records[label]:
            paints['Hand'] = paints['Outfit']
        if phase == 'Build':
            ingest(stage, label, paints, 'dorsal' in records[label])
        report[label] = inspect(label, records[label], paints, references[label[-1]])
        u.log(f'ROSTER GRIP {label} triangles={report[label]["triangles"]} slots={len(paints)}')
    if phase == 'Verify':
        check(read(stage / 'Build.json') == report, 'Fresh editor reload differs from first inspection')
    with (stage / (phase + '.json')).open('x', encoding='utf-8') as out:
        json.dump(report, out, sort_keys=True, indent=2, allow_nan=False)
    u.log('ROSTER GRIP OK ' + phase)


main()
