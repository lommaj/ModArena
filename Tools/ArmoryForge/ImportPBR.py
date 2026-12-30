"""UE5 Python Commandlet: Import 25 multi-material PBR weapons + enhance Modern Strike Signal shaders.

Creates /Game/Pickups/Armory/Materials/M_Forge_<Name> shaders wired with
/Game/Pickups/Aegis/T_MA_Brushed_N & T_MA_Grip_N micro-detail normals,
imports all 25 FBX meshes from C:\\MA-Work\\ArmoryPBR\\ into /Game/Pickups/Armory/,
binds every material slot (verifying mandatory 'Ion' slot on all 36!),
and enhances Modern Strike (FORGE-5) M_<Name>_Signal shaders while leaving
Modern Strike meshes and Reloads/ split pairs untouched.
"""
import json
import os
from pathlib import Path
import unreal as u

SRC = Path(os.environ.get('MODARENA_FORGE_PBR_DIR', r'C:\MA-Work\ArmoryPBR'))
DEST = '/Game/Pickups/Armory'
MAT_DIR = DEST + '/Materials'
AEGIS = '/Game/Pickups/Aegis'

lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
ed = u.MaterialEditingLibrary

# (base_rgb, metallic, roughness, emission_scale, normal_tex_name_or_none)
FORGE_MATS = {
    'BluedSteel':   ((0.11, 0.13, 0.16), 0.90, 0.30, 0.0, 'T_MA_Brushed_N'),
    'BrushedAlloy': ((0.56, 0.60, 0.64), 0.92, 0.24, 0.0, 'T_MA_Brushed_N'),
    'Polymer':      ((0.06, 0.065, 0.075), 0.08, 0.62, 0.0, 'T_MA_Grip_N'),
    'ODPolymer':    ((0.17, 0.21, 0.14), 0.10, 0.56, 0.0, 'T_MA_Grip_N'),
    'Hardwood':     ((0.28, 0.14, 0.065), 0.02, 0.44, 0.0, 'T_MA_Brushed_N'),
    'BrassCopper':  ((0.72, 0.48, 0.20), 0.92, 0.28, 0.0, 'T_MA_Brushed_N'),
    'HazardYellow': ((0.84, 0.58, 0.05), 0.18, 0.42, 0.0, 'T_MA_Brushed_N'),
    'HazardOlive':  ((0.24, 0.27, 0.17), 0.32, 0.48, 0.0, 'T_MA_Brushed_N'),
    'OpticGlass':   ((0.08, 0.38, 0.48), 0.25, 0.06, 0.45, None),
    'RubberGrip':   ((0.035, 0.038, 0.042), 0.02, 0.86, 0.0, 'T_MA_Grip_N'),
}

MODERN_STRIKE = ['Wave', 'SaltPrism', 'Chime', 'Skip', 'Reach', 'Fold', 'Spark', 'Veil', 'Knot']
MODERN_SIGNAL_TINTS = {
    'Wave':      ((0.36, 0.20, 0.09), 0.18, 0.42),  # rich oiled walnut furniture
    'SaltPrism': ((0.18, 0.24, 0.16), 0.14, 0.50),  # matte OD sniper chassis
    'Chime':     ((0.16, 0.26, 0.20), 0.25, 0.46),  # tactical green carbine finish
    'Skip':      ((0.14, 0.16, 0.19), 0.72, 0.36),  # brushed SMG steel
    'Reach':     ((0.20, 0.22, 0.18), 0.35, 0.44),  # marksman parkerized tone
    'Fold':      ((0.34, 0.17, 0.09), 0.12, 0.46),  # shotgun hardwood pump
    'Spark':     ((0.12, 0.14, 0.17), 0.80, 0.32),  # blued pistol slide
    'Veil':      ((0.11, 0.12, 0.14), 0.78, 0.34),  # suppressed black steel
    'Knot':      ((0.68, 0.72, 0.76), 0.94, 0.22),  # honed stainless blade
}


def make_node(mat, cls, x, y, **props):
    n = ed.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def build_pbr_mat(pkg_dir, asset_name, rgb, metal, rough, glow=0.0, normal_name=None, overwrite=True):
    path = f'{pkg_dir}/{asset_name}'
    if lib.does_asset_exist(path):
        if not overwrite:
            return lib.load_asset(path)
        mat = lib.load_asset(path)
        ed.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(asset_name, pkg_dir, u.Material, u.MaterialFactoryNew())

    tint = make_node(mat, u.MaterialExpressionVectorParameter, -620, -220,
                     parameter_name='Tint', default_value=u.LinearColor(*rgb, 1.0))
    assert ed.connect_material_property(tint, '', u.MaterialProperty.MP_BASE_COLOR)

    met = make_node(mat, u.MaterialExpressionScalarParameter, -420, 10,
                    parameter_name='Metal', default_value=float(metal))
    assert ed.connect_material_property(met, '', u.MaterialProperty.MP_METALLIC)

    rgh = make_node(mat, u.MaterialExpressionScalarParameter, -420, 140,
                    parameter_name='Rough', default_value=float(rough))
    assert ed.connect_material_property(rgh, '', u.MaterialProperty.MP_ROUGHNESS)

    if glow > 0.0:
        sig = make_node(mat, u.MaterialExpressionVectorParameter, -460, 280,
                        parameter_name='Signal',
                        default_value=u.LinearColor(rgb[0] * glow, rgb[1] * glow, rgb[2] * glow, 1.0))
        assert ed.connect_material_property(sig, '', u.MaterialProperty.MP_EMISSIVE_COLOR)

    if normal_name:
        tex_path = f'{AEGIS}/{normal_name}'
        if lib.does_asset_exist(tex_path):
            tex = lib.load_asset(tex_path)
            coord = make_node(mat, u.MaterialExpressionTextureCoordinate, -860, 380, u_tiling=6.0, v_tiling=6.0)
            samp = make_node(mat, u.MaterialExpressionTextureSample, -600, 380,
                             texture=tex, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            ed.connect_material_expressions(coord, '', samp, 'UVs')
            ed.connect_material_property(samp, '', u.MaterialProperty.MP_NORMAL)

    assert lib.save_loaded_asset(mat, False), f'Failed saving {path}'
    return mat


def main():
    manifest_path = SRC / 'manifest.json'
    assert manifest_path.is_file(), f'Missing {manifest_path}'
    manifest = json.loads(manifest_path.read_text())

    if not lib.does_directory_exist(MAT_DIR):
        lib.make_directory(MAT_DIR)

    # 1. Create/update shared 10 PBR Forge materials
    shared_mats = {}
    for name, (rgb, metal, rough, glow, ntex) in FORGE_MATS.items():
        shared_mats[name] = build_pbr_mat(MAT_DIR, f'M_Forge_{name}', rgb, metal, rough, glow, ntex, overwrite=True)
        u.log(f'IMPORT_PBR mat M_Forge_{name}')

    # 2. Import all 25 multi-material FBX meshes into /Game/Pickups/Armory/
    for name, info in manifest.items():
        fbx = str(SRC / f'SM_{name}.fbx')
        assert Path(fbx).is_file(), f'Missing {fbx}'
        ui = u.FbxImportUI()
        ui.set_editor_property('import_as_skeletal', False)
        ui.set_editor_property('import_mesh', True)
        ui.set_editor_property('import_materials', False)
        ui.set_editor_property('import_textures', False)
        ui.set_editor_property('import_animations', False)
        ui.set_editor_property('automated_import_should_detect_type', False)
        ui.set_editor_property('mesh_type_to_import', u.FBXImportType.FBXIT_STATIC_MESH)
        data = ui.static_mesh_import_data
        data.set_editor_property('normal_import_method', u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        data.set_editor_property('combine_meshes', True)
        data.set_editor_property('auto_generate_collision', False)
        data.set_editor_property('generate_lightmap_u_vs', False)

        task = u.AssetImportTask()
        task.filename = fbx
        task.destination_path = DEST
        task.destination_name = f'SM_{name}'
        task.automated = True
        task.replace_existing = True
        task.save = False
        task.options = ui
        task.factory = u.FbxFactory()
        tools.import_asset_tasks([task])

        mesh = lib.load_asset(f'{DEST}/SM_{name}')
        assert isinstance(mesh, u.StaticMesh), f'Failed loading SM_{name}'

        # Per-weapon Signal and Ion shaders
        sig_rgb = tuple(info['signal_rgb'])
        ion_rgb = tuple(info['ion_rgb'])
        sig_mat = build_pbr_mat(DEST, f'M_{name}_Signal', sig_rgb, 0.42, 0.36, 0.0, 'T_MA_Brushed_N', overwrite=True)
        ion_mat = build_pbr_mat(DEST, f'M_{name}_Ion', ion_rgb, 0.05, 0.14, 3.2, None, overwrite=True)

        slots = mesh.get_editor_property('static_materials')
        slot_names = []
        for idx, sm in enumerate(slots):
            sname = str(sm.get_editor_property('material_slot_name'))
            slot_names.append(sname)
            if sname in shared_mats:
                mesh.set_material(idx, shared_mats[sname])
            elif sname == 'Signal':
                mesh.set_material(idx, sig_mat)
            elif sname == 'Ion':
                mesh.set_material(idx, ion_mat)
            else:
                u.log_warning(f'IMPORT_PBR unexpected slot {sname} on SM_{name}')
        assert 'Ion' in slot_names, f'SM_{name} missing mandatory Ion slot!'
        assert 'Signal' in slot_names, f'SM_{name} missing mandatory Signal slot!'
        mesh.set_editor_property('allow_cpu_access', True)
        assert lib.save_loaded_asset(mesh, False), f'Failed saving SM_{name}'
        u.log(f'IMPORT_PBR mesh SM_{name} slots={len(slot_names)}')

    # 3. FORGE-5: Re-wire Modern Strike M_<Name>_Signal shaders to their crisp T_<Name>_* PBR maps
    # (meshes + Reloads/ pairs untouched; preserves real wood grain, blued steel & wear!).
    for name in MODERN_STRIKE:
        sig_path = f'{DEST}/M_{name}_Signal'
        if not lib.does_asset_exist(sig_path):
            continue
        mat = lib.load_asset(sig_path)
        ed.delete_all_material_expressions(mat)
        bc_path = f'{DEST}/T_{name}_BaseColor'
        mt_path = f'{DEST}/T_{name}_Metallic'
        rg_path = f'{DEST}/T_{name}_Roughness'
        nm_path = f'{DEST}/T_{name}_Normal'
        if lib.does_asset_exist(bc_path):
            tex = lib.load_asset(bc_path)
            s = make_node(mat, u.MaterialExpressionTextureSample, -480, -240, texture=tex)
            ed.connect_material_property(s, 'RGB', u.MaterialProperty.MP_BASE_COLOR)
        else:
            rgb, _, _ = MODERN_SIGNAL_TINTS[name]
            t = make_node(mat, u.MaterialExpressionVectorParameter, -480, -240,
                          parameter_name='Tint', default_value=u.LinearColor(*rgb, 1.0))
            ed.connect_material_property(t, '', u.MaterialProperty.MP_BASE_COLOR)
        if lib.does_asset_exist(mt_path):
            tex = lib.load_asset(mt_path)
            s = make_node(mat, u.MaterialExpressionTextureSample, -480, 0,
                          texture=tex, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            ed.connect_material_property(s, 'R', u.MaterialProperty.MP_METALLIC)
        if lib.does_asset_exist(rg_path):
            tex = lib.load_asset(rg_path)
            s = make_node(mat, u.MaterialExpressionTextureSample, -480, 220,
                          texture=tex, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            ed.connect_material_property(s, 'R', u.MaterialProperty.MP_ROUGHNESS)
        if lib.does_asset_exist(nm_path):
            tex = lib.load_asset(nm_path)
            s = make_node(mat, u.MaterialExpressionTextureSample, -480, 440,
                          texture=tex, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            ed.connect_material_property(s, 'RGB', u.MaterialProperty.MP_NORMAL)
        assert lib.save_loaded_asset(mat, False), f'Failed saving {sig_path}'
        u.log(f'IMPORT_PBR modern_strike_pbr M_{name}_Signal')

    # 4. Final audit: confirm ALL 36 SM_* in Armory have a valid 'Ion' material slot!
    all_assets = lib.list_assets(DEST, recursive=False)
    sm_count = 0
    for asset_path in all_assets:
        clean = asset_path.split('.')[0]
        leaf = clean.split('/')[-1]
        if not leaf.startswith('SM_'):
            continue
        m = lib.load_asset(clean)
        if not isinstance(m, u.StaticMesh):
            continue
        sm_count += 1
        snames = [str(s.get_editor_property('material_slot_name')) for s in m.get_editor_property('static_materials')]
        assert 'Ion' in snames, f'{leaf} missing Ion slot in final audit: {snames}'
    assert sm_count == 36, f'Expected 36 SM_* assets in Armory, found {sm_count}'
    u.log(f'IMPORT_PBR_VALIDATED meshes={sm_count}')


if __name__ == '__main__':
    main()
