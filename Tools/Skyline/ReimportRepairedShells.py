"""Re-import repaired classic shells from MA_ATELIER/FBX into an isolated Armory.uproject
with pre-copied Content/Foundry/Skyline materials preserved untouched."""
import json
import os
from pathlib import Path
import unreal as u

root = Path(os.environ['MA_ATELIER'])
assert Path(u.Paths.get_project_file_path()).name == 'Armory.uproject'
verify = os.environ.get('MA_VERIFY') == '1'
data = json.loads((root / 'scene.json').read_text(encoding='utf-8'))

SKIP_LABELS = {'SM_SC_Launch', 'SM_SC_Horizon'}
CLASSIC_SHELLS = frozenset({
    'SM_SC_2Fort', 'SM_SC_Badlands', 'SM_SC_CampingGrounds', 'SM_SC_Deck16',
    'SM_SC_Dustbowl', 'SM_SC_DustII', 'SM_SC_FacingWorlds', 'SM_SC_Inferno',
    'SM_SC_LongestYard', 'SM_SC_Morpheus', 'SM_SC_Nuke', 'SM_SC_Office',
    'SM_SC_SpaceCTF', 'SM_SC_Well',
})
NANITE_RESIDENCY_KB = 32768

lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
art = '/Game/Foundry/Skyline'


def save(obj):
    assert obj and lib.save_loaded_asset(obj, False), str(obj)
    return obj


def load_mat(key):
    for prefix in ('MI_SC_', 'M_SC_', 'MI_Riad_', 'M_Riad_'):
        path = f'{art}/{prefix}{key}'
        if lib.does_asset_exist(path):
            return lib.load_asset(path)
    raise AssertionError(f'Missing Skyline material for slot {key} in {art}')


def ingest_shell(label, expected_slots):
    full = f'{art}/{label}'
    if not verify:
        # Remove previous asset so obsolete material slots (e.g. 'Lime' / 'Bone') are never retained across reimport.
        if lib.does_asset_exist(full):
            lib.delete_asset(full)
        ui = u.FbxImportUI()
        for k, v in dict(
            import_as_skeletal=False, import_mesh=True, import_materials=False,
            import_textures=False, import_animations=False,
            automated_import_should_detect_type=False,
            mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
        ).items():
            ui.set_editor_property(k, v)
        for k, v in dict(
            normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS,
            combine_meshes=True, build_nanite=False, auto_generate_collision=False,
            generate_lightmap_u_vs=False, transform_vertex_to_absolute=True,
        ).items():
            ui.static_mesh_import_data.set_editor_property(k, v)

        task = u.AssetImportTask()
        task.filename = str(root / 'FBX' / f'{label}.fbx')
        task.destination_path = art
        task.destination_name = label
        task.automated = True
        task.replace_existing = True
        task.save = False
        task.options = ui
        task.factory = u.FbxFactory()
        tools.import_asset_tasks([task])

        mesh = lib.load_asset(full)
        assert isinstance(mesh, u.StaticMesh), label
        for i, slot in enumerate(mesh.get_editor_property('static_materials')):
            skey = str(slot.get_editor_property('material_slot_name'))
            mesh.set_material(i, load_mat(skey))
        settings = mesh.get_editor_property('nanite_settings')
        settings.set_editor_property('enabled', True)
        settings.set_editor_property('target_minimum_residency_in_kb', NANITE_RESIDENCY_KB)
        settings.set_editor_property('fallback_relative_error', 0.0)
        settings.set_editor_property('fallback_target', u.NaniteFallbackTarget.RELATIVE_ERROR)
        mesh.set_editor_property('nanite_settings', settings)
        save(mesh)

    mesh = lib.load_asset(full)
    assert isinstance(mesh, u.StaticMesh), label
    slots = mesh.get_editor_property('static_materials')
    names = [str(s.get_editor_property('material_slot_name')) for s in slots]
    assert set(names) == set(expected_slots), (label, sorted(names), sorted(expected_slots))
    for s in slots:
        mi = s.get_editor_property('material_interface')
        assert mi and mi.get_path_name().startswith(art + '/'), (label, mi)
    ns = mesh.get_editor_property('nanite_settings')
    assert bool(ns.enabled) is True, label
    assert ns.get_editor_property('target_minimum_residency_in_kb') == NANITE_RESIDENCY_KB, label
    assert ns.fallback_target == u.NaniteFallbackTarget.RELATIVE_ERROR, label
    assert ns.fallback_relative_error == 0.0, label
    b = mesh.get_bounding_box()
    return {
        'bounds_min': list(b.min.to_tuple()),
        'bounds_max': list(b.max.to_tuple()),
        'slots': sorted(names),
    }


targets = [k for k in sorted(data) if k in CLASSIC_SHELLS and k not in SKIP_LABELS]
report = {}
for label in targets:
    expected_slots = data[label][0]
    report[label] = ingest_shell(label, expected_slots)

out = root / ('shells_checked.json' if verify else 'shells_staged.json')
out.write_text(json.dumps(report, indent=2), encoding='utf-8')
print(f'SKYLINE_SHELLS_{"VERIFY" if verify else "STAGE"}_OK count={len(report)}')
