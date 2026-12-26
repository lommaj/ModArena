"""Use isolated Crew.uproject after staging the existing Atelier finishes."""
import json
import os
from pathlib import Path
import unreal as u

root = Path(os.environ['MA_ATELIER'])
assert Path(u.Paths.get_project_file_path()).name == 'Crew.uproject'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
ed = u.MaterialEditingLibrary
folder = '/Game/Pickups/Relay/Crew'
atelier_dir = '/Game/Pickups/Armory/Atelier'
cw_dir = folder + '/Materials'
verify = os.environ.get('MA_VERIFY') == '1'

CW_TEX_SLOTS = {
    'Screen_ECG': ('T_CW_ECG.png', True, 2.2),
    'Screen_Dispenser': ('T_CW_DispenserUI.png', True, 1.8),
    'Timer_Dial': ('T_CW_TimerDial.png', False, 0.0),
    'Pressure_Gauge': ('T_CW_PressureGauge.png', False, 0.0),
    'Caution': ('T_CW_Caution.png', False, 0.0),
}


def save(obj):
    assert obj and lib.save_loaded_asset(obj, False), str(obj)
    return obj


def ensure_cw_materials():
    out = {}
    textures = {}
    for key, (fname, emissive, glow) in CW_TEX_SLOTS.items():
        tname = Path(fname).stem
        tpath = cw_dir + '/' + tname
        if not verify:
            src = root / 'Textures' / fname
            if not src.exists():
                continue
            task = u.AssetImportTask()
            task.filename = str(src)
            task.destination_path = cw_dir
            task.destination_name = tname
            task.automated = True
            task.replace_existing = True
            task.save = False
            tools.import_asset_tasks([task])
            tex = lib.load_asset(tpath)
            assert tex, tpath
            tex.set_editor_property('srgb', True)
            save(tex)
        if lib.does_asset_exist(tpath):
            textures[key] = lib.load_asset(tpath)
    assert textures, f'No T_CW_* textures found in {root / "Textures"}'
    default_tex = textures.get('Screen_ECG') or next(iter(textures.values()))

    master_path = cw_dir + '/M_CW_Decal'
    if not verify:
        if lib.does_asset_exist(master_path):
            lib.delete_asset(master_path)
        mat = tools.create_asset('M_CW_Decal', cw_dir, u.Material, u.MaterialFactoryNew())
        p_tex = ed.create_material_expression(mat, u.MaterialExpressionTextureSampleParameter2D, -500, -140)
        p_tex.set_editor_property('parameter_name', 'Map')
        p_tex.set_editor_property('texture', default_tex)
        p_tex.set_editor_property('sampler_type', u.MaterialSamplerType.SAMPLERTYPE_COLOR)
        s_em = ed.create_material_expression(mat, u.MaterialExpressionScalarParameter, -500, 180)
        s_em.set_editor_property('parameter_name', 'Glow')
        s_em.set_editor_property('default_value', 0.0)
        s_rgh = ed.create_material_expression(mat, u.MaterialExpressionScalarParameter, -500, 320)
        s_rgh.set_editor_property('parameter_name', 'Rough')
        s_rgh.set_editor_property('default_value', 0.28)
        mul = ed.create_material_expression(mat, u.MaterialExpressionMultiply, -200, 140)
        assert ed.connect_material_property(p_tex, 'RGB', u.MaterialProperty.MP_BASE_COLOR)
        assert ed.connect_material_expressions(p_tex, 'RGB', mul, 'A')
        assert ed.connect_material_expressions(s_em, '', mul, 'B')
        assert ed.connect_material_property(mul, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
        assert ed.connect_material_property(s_rgh, '', u.MaterialProperty.MP_ROUGHNESS)
        ed.layout_material_expressions(mat)
        save(mat)
    master = lib.load_asset(master_path)
    assert isinstance(master, u.Material), master_path
    for key, (fname, emissive, glow) in CW_TEX_SLOTS.items():
        if key not in textures:
            continue
        tex = textures[key]
        mname = 'MI_CW_' + key
        mpath = cw_dir + '/' + mname
        if not verify:
            if lib.does_asset_exist(mpath):
                lib.delete_asset(mpath)
            mi = tools.create_asset(mname, cw_dir, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
            ed.set_material_instance_parent(mi, master)
            assert ed.set_material_instance_texture_parameter_value(mi, 'Map', tex)
            assert ed.set_material_instance_scalar_parameter_value(mi, 'Glow', float(glow if emissive else 0.0))
            assert ed.set_material_instance_scalar_parameter_value(mi, 'Rough', float(0.14 if emissive else 0.42))
            save(mi)
        if lib.does_asset_exist(mpath):
            out[key] = lib.load_asset(mpath)
    return out


cw_mats = ensure_cw_materials()
report = {}
for label, tris, keys in json.loads((root / 'Crew.json').read_text(encoding='utf-8')):
    path = folder + '/' + label
    if not verify:
        ui = u.FbxImportUI()
        for k, v in dict(import_as_skeletal=False, import_mesh=True, import_materials=False, import_textures=False,
                         import_animations=False, automated_import_should_detect_type=False,
                         mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():
            ui.set_editor_property(k, v)
        for k, v in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, combine_meshes=True,
                         auto_generate_collision=False, generate_lightmap_u_vs=False,
                         transform_vertex_to_absolute=True).items():
            ui.static_mesh_import_data.set_editor_property(k, v)
        task = u.AssetImportTask()
        task.filename = str(root / 'FBX' / (label + '.fbx'))
        task.destination_path = folder
        task.destination_name = label
        task.automated = True
        task.replace_existing = True
        task.save = False
        task.options = ui
        task.factory = u.FbxFactory()
        tools.import_asset_tasks([task])
    mesh = lib.load_asset(path)
    assert isinstance(mesh, u.StaticMesh), path
    names = []
    for i, slot in enumerate(mesh.get_editor_property('static_materials')):
        key = str(slot.get_editor_property('material_slot_name'))
        names.append(key)
        if key in cw_mats:
            mat = cw_mats[key]
        else:
            material = atelier_dir + '/MI_AF_' + ('RailPistol_' if key in ('Ion', 'Signal') else '') + key
            mat = lib.load_asset(material)
            assert mat, material
        if not verify:
            mesh.set_material(i, mat)
        assert mesh.get_material(i) == mat
    assert sorted(names) == keys, (label, sorted(names), keys)
    if label in ('SM_Crew_Medic', 'SM_Crew_Medic_Action', 'SM_Crew_Weaver', 'SM_Crew_Weaver_Action'):
        if not verify:
            mesh.set_editor_property('allow_cpu_access', True)
        assert mesh.get_editor_property('allow_cpu_access')
    if not verify:
        save(mesh)
    b = mesh.get_bounding_box()
    assert 2 < (b.max - b.min).length() < 90, (label, b)
    if label.endswith('Pack'):
        # Harness straps extend forward onto chest (~+11.8 cm).
        assert -24 <= b.min.x < 0 and 0 <= b.max.x <= 15.0 and b.min.y >= -21 and b.max.y <= 21 and b.min.z >= -25 and b.max.z <= 25, (label, b)
    if label == 'SM_Crew_Medic':
        assert abs(b.max.x - 43) < 0.25, b
    if label == 'SM_Crew_Weaver_Action':
        assert abs(b.max.x - 58.05) < 0.25, b
        assert abs((b.max.z + b.min.z) * 0.5 + 0.59) < 0.5, b
    if label.split('_')[-1] in ['Detpipe', 'Frag', 'EMP', 'MIRV', 'Conc', 'Napalm']:
        assert max(abs(c) for c in (*b.min.to_tuple(), *b.max.to_tuple())) <= 13.0, (label, b)
    if label == 'SM_Crew_Detpack':
        assert max(abs(c) for c in (*b.min.to_tuple(), *b.max.to_tuple())) <= 24.0, (label, b)
    assert 'Signal' in names and 'Ion' in names, (label, names)
    report[label] = [b.min.to_tuple(), b.max.to_tuple(), names, tris]

extra = []
if lib.does_asset_exist(cw_dir + '/M_CW_Decal'):
    extra.append('Pickups/Relay/Crew/Materials/M_CW_Decal.uasset')
for key in sorted(cw_mats):
    tname = Path(CW_TEX_SLOTS[key][0]).stem
    extra.append(f'Pickups/Relay/Crew/Materials/{tname}.uasset')
    extra.append(f'Pickups/Relay/Crew/Materials/MI_CW_{key}.uasset')

out = {'meshes': report, 'materials': extra}
(root / ('checked.json' if verify else 'staged.json')).write_text(json.dumps(out, indent=2), encoding='utf-8')
print(f'CREW_{"VERIFY" if verify else "STAGE"}_OK meshes={len(report)} mats={len(extra)}')
