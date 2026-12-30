"""UE 5.9 character forearm import. Never run against ModArena.uproject.

PowerShell 7.4, from the checkout, after Blender has produced arms.json:

    $script=(Resolve-Path ./Tools/ArmoryForge/Atelier/ImportCharacterArms158.py).Path
    $project=python "$script" --prepare
    if($LASTEXITCODE){throw 'Arm staging failed'}
    $ready=Split-Path -Parent $project
    $exe="$HOME/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
    foreach($pass in '0','1'){
        $env:MA_VERIFY=$pass
        & $exe "$project" -run=pythonscript "-script=$script" -nullrhi -NoSplash -NoLiveCoding -unattended -nop4 -NoMessaging -NoSteam -nosound -DisablePlugins=ModelContextProtocol "-ExecCmds=Interchange.FeatureFlags.Import.FBX 0" "-ABSLOG=$ready/Arms-$pass.log"
        if($LASTEXITCODE){throw "Check $ready/Arms-$pass.log"}
    }

Review arms_checked.json and arms_verified.json in that project. Only the eight
packages under Content/Rigs/FirstPerson are outputs. No installation here.
"""
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import sys
import uuid

STAGE = Path('C:/MA-Work/PlayerArms99').resolve()
SCRIPT = Path(__file__).resolve()
CONTENT = SCRIPT.parents[3] / 'Content'
NAMES = ('Q3_Ranger', 'Q3_Visor', 'UT_Commando', 'UT_Xan',
         'CS_CT', 'CS_T', 'Q3F_Trooper', 'Variant_Cryo')
MAPS = ('BaseColor', 'Normal', 'Metallic', 'Roughness', 'Cavity')
ROSTER = '/Game/Rigs/Roster/'
DEST = 'Rigs/FirstPerson'
LABELS = {'SM_Arm_' + name: name for name in NAMES}
PACKAGES = [f'{DEST}/{label}.uasset' for label in LABELS]


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def digest(path):
    require(path.is_file() and path.stat().st_size, f'Missing or empty {path}')
    return hashlib.sha256(path.read_bytes()).hexdigest()


def hashes(root, files):
    return {name: digest(root / name) for name in files}


def write(path, data):
    with path.open('x', encoding='utf-8') as out:
        json.dump(data, out, sort_keys=True, indent=2, allow_nan=False)


def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def dependencies():
    # Match the original package paths, including the shared skeleton and physics asset.
    paths = ['Characters/Mannequins/Meshes/SK_Mannequin.uasset',
             'Characters/Mannequins/Rigs/PA_Mannequin.uasset']
    for name in NAMES:
        paths.extend([f'Rigs/Roster/SK_{name}.uasset', f'Rigs/Roster/M_SK_{name}.uasset'])
        paths.extend(f'Rigs/Roster/T_SK_{name}_{key}.uasset' for key in MAPS)
    return paths


def inputs():
    manifest = read(STAGE / 'arms.json')
    require(set(manifest) == set(LABELS), 'Expected the eight roster arms in arms.json')
    require({p.stem for p in STAGE.glob('SM_Arm_*.fbx')} == set(LABELS), 'Unexpected arm FBX set')
    files = hashes(STAGE, ['arms.json'] + [label + '.fbx' for label in LABELS])
    for label, name in LABELS.items():
        item = manifest[label]
        require(item['passed'] is True and item['sha256'].lower() == files[label + '.fbx'],
                f'{label} failed or stale Blender review')
        require(item['slot'] == 'M_SK_' + name and type(item['triangles']) is int and item['triangles'] > 0,
                f'{label} slot or triangle count')
        rings = item['end_rings']
        visibility = item['forward_ring_visible_samples']
        require(len(rings) == 2 and min(rings) >= 12 and item['forward_ring_samples'] >= rings[1]
                and len(visibility) >= 2 and not any(visibility.values())
                and item['receiver_crossings'] == item['self_crossings'] == 0
                and item['min_area_cm2'] > 0 and item['axial_clearance_cm'] > 0,
                f'{label} exposed end, degenerate face or bad fit')
        lo, hi = item['bounds']
        require(len(lo) == len(hi) == 3 and all(math.isfinite(v) for v in lo + hi)
                and abs(lo[0] + 42.) <= .05 and abs(hi[0] - .25) <= .05
                and all(-8.1 <= lo[i] < 0 < hi[i] <= 8.1 for i in (1, 2)), f'{label} arm fit {lo}, {hi}')
    return manifest, files


def prepare():
    _, files = inputs()
    require(SCRIPT.parents[3] not in STAGE.parents and STAGE != SCRIPT.parents[3], 'Stage outside the game')
    ready = STAGE / ('Ready-' + uuid.uuid4().hex)
    ready.mkdir()
    deps = hashes(CONTENT, dependencies())
    for rel in deps:
        target = ready / 'Content' / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(CONTENT / rel, target)
    project = ready / 'Armory.uproject'
    plugins = ('PythonScriptPlugin', 'EditorScriptingUtilities', 'GeometryScripting')
    write(project, dict(FileVersion=3, EngineAssociation='5.9', Plugins=[dict(Name=p, Enabled=True) for p in plugins]))
    write(ready / 'arms_source.json', dict(project=digest(project), importer=digest(SCRIPT),
                                           inputs=files, dependencies=deps))
    print(project)


def asset(path, cls):
    obj = u.EditorAssetLibrary.load_asset(path)
    require(isinstance(obj, cls), f'Expected {cls} at {path}')
    return obj


def surface(name):
    slots = asset(ROSTER + 'SK_' + name, u.SkeletalMesh).get_editor_property('materials')
    require(len(slots) == 1, f'{name} roster material count')
    mat = slots[0].get_editor_property('material_interface')
    require(mat == asset(ROSTER + 'M_SK_' + name, u.Material), f'{name} slot 0 mismatch')
    # Follow the actual roster graph, including wear and runtime team tint.
    edit = u.MaterialEditingLibrary
    props = ('BASE_COLOR', 'NORMAL', 'ROUGHNESS', 'METALLIC', 'AMBIENT_OCCLUSION')
    todo = [edit.get_material_property_input_node(mat, getattr(u.MaterialProperty, 'MP_' + key)) for key in props]
    require(all(todo), f'{name} missing roster surface input')
    seen = set()
    while todo:
        node = todo.pop()
        if node and node not in seen:
            seen.add(node)
            todo.extend(edit.get_inputs_for_material_expression(mat, node))
    samples = [node.get_editor_property('texture') for node in seen if isinstance(node, u.MaterialExpressionTextureSample)]
    require(len(samples) == len(MAPS), f'{name} expected five roster samples')
    for cls, key in ((u.MaterialExpressionVectorParameter, 'TeamTint'), (u.MaterialExpressionScalarParameter, 'TeamMix')):
        require(any(isinstance(node, cls) and str(node.get_editor_property('parameter_name')) == key
                    for node in seen), f'{name} missing {key}')
    maps = {}
    for key in MAPS:
        tex = asset(ROSTER + f'T_SK_{name}_{key}', u.Texture2D)
        size = [tex.blueprint_get_size_x(), tex.blueprint_get_size_y()]
        require(tex in samples and size == [2048, 2048] and tex.get_editor_property('srgb') == (key == 'BaseColor'),
                f'{name} incorrect {key} binding, dimensions or color space')
        maps[key] = dict(path=tex.get_path_name(), size=size)
    return mat, maps


def ingest(label):
    ui = u.FbxImportUI()
    for key, value in dict(import_as_skeletal=False, import_mesh=True, import_materials=False,
                           import_textures=False, import_animations=False, automated_import_should_detect_type=False,
                           mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():
        ui.set_editor_property(key, value)
    for key, value in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                           combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False,
                           transform_vertex_to_absolute=True).items():
        ui.static_mesh_import_data.set_editor_property(key, value)
    task = u.AssetImportTask()
    task.filename = str(STAGE / (label + '.fbx'))
    task.destination_path = '/Game/' + DEST
    task.destination_name = label
    task.automated = True
    task.replace_existing = False
    task.save = False
    task.factory = u.FbxFactory()
    task.options = ui
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])


def inspect(label, item, verify, sm):
    mat, textures = surface(LABELS[label])
    path = '/Game/' + DEST + '/' + label
    if not verify:
        require(not u.EditorAssetLibrary.does_asset_exist(path), f'Expected fresh stage for {label}')
        ingest(label)
    mesh = asset(path, u.StaticMesh)
    slots = [str(s.get_editor_property('material_slot_name')) for s in mesh.get_editor_property('static_materials')]
    require(slots == [item['slot']], f'{label} slot names {slots}')
    require(mesh.get_num_lods() == 1 and mesh.get_num_sections(0) == 1, f'{label} expected one LOD and one section')
    require(not mesh.get_sockets_by_tag(''), f'{label} unexpected FBX socket')
    if not verify:
        mesh.set_editor_property('allow_cpu_access', True)
        mesh.set_material(0, mat)
        if sm.is_section_collision_enabled(mesh, 0, 0):
            sm.enable_section_collision(mesh, False, 0, 0)
        require(u.EditorAssetLibrary.save_loaded_asset(mesh, False), f'Could not save {label}')
    require(mesh.get_material(0) == mat and mesh.get_editor_property('allow_cpu_access'), f'{label} material or CPU access')
    require(sm.get_simple_collision_count(mesh) == 0 and sm.get_convex_collision_count(mesh) == 0
            and not sm.is_section_collision_enabled(mesh, 0, 0), f'{label} collision')
    triangles = mesh.get_num_triangles(0)
    vertices = mesh.get_num_vertices(0)
    require(triangles == item['triangles'] and vertices > 0 and mesh.get_num_tex_coords(0) == 1,
            f'{label} expected {item["triangles"]} triangles and UV0, got {triangles} and {mesh.get_num_tex_coords(0)}')
    box = mesh.get_bounding_box()
    bounds = [box.min.to_tuple(), box.max.to_tuple()]
    for corner, expected in zip(bounds, item['bounds']):
        require(all(abs(v - target) <= .05 for v, target in zip(corner, expected)),
                f'{label} bounds {bounds} expected {item["bounds"]} cm')
    copy, result = u.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
        mesh, u.DynamicMesh(), u.GeometryScriptCopyMeshFromAssetOptions(), u.GeometryScriptMeshReadLOD())
    require(result == u.GeometryScriptOutcomePins.SUCCESS and copy.get_triangle_count() == triangles,
            f'{label} unreadable or inconsistent LOD0')
    _, area, uv_area, _, uv_box, valid, missing = copy.get_mesh_uv_size_info(0, u.GeometryScriptMeshSelection())
    require(valid and not missing and area > 0 and uv_area > 0 and
            all(-.001 <= v <= 1.001 for p in (uv_box.min, uv_box.max) for v in (p.x, p.y)),
            f'{label} missing, empty or off-atlas UV0')
    return dict(bounds_cm=bounds, slots=slots, material=mat.get_path_name(), textures=textures,
                lods=[dict(triangles=triangles, vertices=vertices, sections=1, uv_channels=1,
                           uv_area=round(uv_area, 6), area_cm2=round(area, 4))])


def run():
    project = Path(u.Paths.convert_relative_path_to_full(u.Paths.get_project_file_path())).resolve()
    ready = project.parent
    require(project.name == 'Armory.uproject' and ready.parent == STAGE and re.fullmatch(r'Ready-[a-f0-9]{32}', ready.name),
            f'Not an isolated arm stage: {project}')
    require((ready / 'Content').resolve() == ready / 'Content' and
            (ready / 'Content' / DEST).resolve() == ready / 'Content' / DEST, 'Redirected arm output folder')
    require(os.environ.get('MA_VERIFY') in ('0', '1'), 'Specify MA_VERIFY=0 or 1')
    verify = os.environ['MA_VERIFY'] == '1'
    content = ready / 'Content'
    manifest, files = inputs()
    source = read(ready / 'arms_source.json')
    require(source == dict(project=digest(project), importer=digest(SCRIPT), inputs=files,
                           dependencies=hashes(CONTENT, dependencies())), 'Source changed, prepare again')
    require(source['dependencies'] == hashes(content, dependencies()), 'Copied roster differs from game')
    staged = ready / 'arms_staged.json'
    if not verify:
        require(not staged.exists() and not (content / DEST).exists(), 'Use a new arm stage')
    sm = u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
    meshes = {label: inspect(label, manifest[label], verify, sm) for label in LABELS}
    require({p.relative_to(content).as_posix() for p in content.rglob('*.uasset')} == set(dependencies() + PACKAGES),
            'Unexpected stage package set')
    require(source['dependencies'] == hashes(content, dependencies()) and source['inputs'] == hashes(STAGE, files),
            'Dependency or FBX changed during arm audit')
    report = dict(meshes=meshes, packages=hashes(content, PACKAGES), source=digest(ready / 'arms_source.json'))
    if verify:
        checked = ready / 'arms_checked.json'
        write(checked, report)
        require(digest(staged) == digest(checked), 'Reload mismatch, compare arms_staged.json and arms_checked.json')
        write(ready / 'arms_verified.json', dict(**source, packages=report['packages'], report=digest(checked)))
    else:
        write(staged, report)
    u.log(f'CHARACTER_ARMS verified={int(verify)} meshes={len(meshes)} stage={ready}')


if sys.argv[1:] == ['--prepare']:
    prepare()
else:
    import unreal as u
    run()
