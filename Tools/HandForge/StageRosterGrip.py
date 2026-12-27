"""UE 5.9 commandlet for StageRosterGrip.ps1. Isolated build and reload only.

grips.json is keyed by SK_<roster>_<R|L>. Each record includes passed,
sha256 of the FBX, triangles and bounds [minXYZ,maxXYZ] in UE centimetres.
"""
import hashlib
import json
import math
import os
from pathlib import Path
import re

import unreal as u


ROOT = Path('D:/MA/Grip104Stage')
GRIP = '/Game/Rigs/Grip/'
DEST = GRIP + 'Roster158'
NAMES = ('Q3_Ranger', 'Q3_Visor', 'UT_Commando', 'UT_Xan',
         'CS_CT', 'CS_T', 'Q3F_Trooper', 'Variant_Cryo')
SLOTS = ('Binding', 'Ceramic', 'Leather', 'Rubber', 'Signal', 'Titanium', 'Woven')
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


def ingest(stage, label, paints):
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
    check(LIB.save_loaded_asset(skeleton, False) and LIB.save_loaded_asset(model, False), 'Save failed ' + label)


def inspect(label, row, paints, ref):
    path = DEST + '/' + label
    model = load(path, u.SkeletalMesh)
    skeleton = load(path + '_Skeleton', u.Skeleton)
    check(model.get_editor_property('skeleton') == skeleton and not model.get_editor_property('physics_asset') and
          EDITOR.get_lod_count(model) == 1 and EDITOR.get_num_sections(model, 0) == 8, label + ' skeleton/physics/LOD')
    slots = model.get_editor_property('materials')
    names = [str(s.get_editor_property('imported_material_slot_name')) for s in slots]
    check(sorted(names) == sorted(paints), label + ' missing or duplicate slot ' + str(names))
    check(names[7] == 'Outfit', label + ' expected Outfit at slot 7, found ' + str(names))
    for slot, name in zip(slots, names):
        check(str(slot.get_editor_property('material_slot_name')) == name and
              slot.get_editor_property('material_interface') == paints[name], label + ' material ' + name)
    sections = {str(s.material_slot_name): int(s.num_triangles) for s in EDITOR.list_sections(model, 0)}
    count = sum(sections.values())
    check(set(sections) == set(names) and min(sections.values()) > 0 and count == row['triangles'],
          f'{label} expected {row["triangles"]} triangles, got {sections}')
    if 'sections' in row:
        check(row['sections'] == sections, label + ' per-slot triangle mismatch')
    if 'garment' in row:
        check(row['garment'] == sections['Outfit'], label + ' outfit triangle mismatch')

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
    return dict(skeleton=skeleton.get_path_name(), slots=names, sections=sections, triangles=count, bounds=bounds,
                vertices=EDITOR.get_num_verts(model, 0), bones=sorted(pose), weighted=sorted(active),
                materials={k: paints[k].get_path_name() for k in names}, area=round(area, 3), uv0_area=round(uv_area, 5))


def main():
    stage, phase, labels, records = configure()
    references = {side: bind_pose(load(GRIP + 'SK_Glove_' + side, u.SkeletalMesh), side) for side in 'RL'}
    paints = {key: load(GRIP + 'M_Grip_' + key, u.Material) for key in SLOTS}
    report = {}
    for label in labels:
        paints['Outfit'] = load('/Game/Rigs/Roster/M_' + label[:-2], u.Material)
        if phase == 'Build':
            ingest(stage, label, paints)
        report[label] = inspect(label, records[label], paints, references[label[-1]])
        u.log(f'ROSTER GRIP {label} triangles={report[label]["triangles"]} slots=8')
    if phase == 'Verify':
        check(read(stage / 'Build.json') == report, 'Fresh editor reload differs from first inspection')
    with (stage / (phase + '.json')).open('x', encoding='utf-8') as out:
        json.dump(report, out, sort_keys=True, indent=2, allow_nan=False)
    u.log('ROSTER GRIP OK ' + phase)


main()
