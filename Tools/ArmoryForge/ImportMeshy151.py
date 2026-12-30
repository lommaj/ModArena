"""UE5 Python Commandlet: Import 35 Meshy 7.5 + Blender 5.3.1 LED-finished weapons + SK_Glove_L.

Reads C:\\MA-Work\\ArmoryMeshy151\\manifest.json produced by Tools/ArmoryForge/PolishMeshyPBR.py:
  - Creates/updates shared /Game/Pickups/Armory/Materials/M_Forge_* (including LEDGreen + LEDAmber)
  - Deletes stale /Game/Pickups/Armory/SM_Lance so legacy unused slots are removed cleanly
  - Imports Ultra-4K Meshy PBR textures for all 19 Batch151 weapons (and missing maps for Ready)
  - Wires M_<Name>_Signal to T_<Name>_{BaseColor,Metallic,Roughness,Normal}
  - Wires M_<Name>_Ion to bright emissive per-weapon ion_rgb (glow=3.2)
  - Imports all 35 SM_<Name>.fbx meshes, binds all material slots, sets allow_cpu_access=True
  - Leaves all 9 Modern Strike meshes & Reloads/ split pairs untouched
  - Asserts 44 SM_* meshes in /Game/Pickups/Armory/, all with valid Ion & Signal slots
  - Imports unmirrored left hand /Game/Rigs/Grip/SK_Glove_L + SK_Glove_L_Skeleton (GRIP_L_VALIDATED)
"""
import json
import os
from pathlib import Path
import unreal as u

SRC = Path(os.environ.get('MODARENA_MESHY151_DIR', r'C:\MA-Work\ArmoryMeshy151'))
DEST = '/Game/Pickups/Armory'
MAT_DIR = DEST + '/Materials'
AEGIS = '/Game/Pickups/Aegis'
HAND_SRC = Path(r'C:\MA-Work\HandLab\Smooth')
GRIP_DEST = '/Game/Rigs/Grip'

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
    'OpticGlass':   ((0.08, 0.42, 0.56), 0.20, 0.05, 0.55, None),
    'RubberGrip':   ((0.035, 0.038, 0.042), 0.02, 0.86, 0.0, 'T_MA_Grip_N'),
    'LEDGreen':     ((0.07, 0.98, 0.34), 0.05, 0.14, 3.20, None),
    'LEDAmber':     ((1.00, 0.54, 0.06), 0.05, 0.14, 3.20, None),
}

MODERN_STRIKE = frozenset({'Wave', 'SaltPrism', 'Chime', 'Skip', 'Reach', 'Fold', 'Spark', 'Veil', 'Knot'})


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


def import_texture(src_file, dest_name, is_srgb=True, is_normal=False, overwrite=False):
    pkg = f'{DEST}/{dest_name}'
    if lib.does_asset_exist(pkg) and not overwrite:
        return lib.load_asset(pkg)
    if not src_file or not Path(src_file).is_file():
        return lib.load_asset(pkg) if lib.does_asset_exist(pkg) else None

    task = u.AssetImportTask()
    task.filename = str(src_file)
    task.destination_path = DEST
    task.destination_name = dest_name
    task.automated = True
    task.replace_existing = True
    task.save = False
    task.factory = u.TextureFactory()
    tools.import_asset_tasks([task])

    tex = lib.load_asset(pkg)
    assert isinstance(tex, u.Texture2D), f'Failed importing texture {pkg} from {src_file}'
    tex.set_editor_property('srgb', bool(is_srgb))
    if is_normal:
        tex.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_NORMALMAP)
    elif not is_srgb:
        tex.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_DEFAULT)
    assert lib.save_loaded_asset(tex, False), f'Failed saving texture {pkg}'
    return tex


def sampler_for_texture(tex, is_normal=False):
    comp = tex.get_editor_property('compression_settings')
    srgb = bool(tex.get_editor_property('srgb'))
    if is_normal or comp == u.TextureCompressionSettings.TC_NORMALMAP:
        return u.MaterialSamplerType.SAMPLERTYPE_NORMAL
    if comp == u.TextureCompressionSettings.TC_MASKS:
        return u.MaterialSamplerType.SAMPLERTYPE_MASKS
    if comp == u.TextureCompressionSettings.TC_GRAYSCALE:
        return (u.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE
                if srgb else u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    return (u.MaterialSamplerType.SAMPLERTYPE_COLOR
            if srgb else u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)


def build_signal_textured_mat(name, sig_rgb, tex_map):
    path = f'{DEST}/M_{name}_Signal'
    if lib.does_asset_exist(path):
        mat = lib.load_asset(path)
        ed.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(f'M_{name}_Signal', DEST, u.Material, u.MaterialFactoryNew())

    bc = tex_map.get('base_color')
    mt = tex_map.get('metallic')
    rg = tex_map.get('roughness')
    nm = tex_map.get('normal')

    if bc is not None:
        s = make_node(mat, u.MaterialExpressionTextureSample, -520, -240,
                      texture=bc, sampler_type=sampler_for_texture(bc))
        assert ed.connect_material_property(s, '', u.MaterialProperty.MP_BASE_COLOR)
    else:
        t = make_node(mat, u.MaterialExpressionVectorParameter, -520, -240,
                      parameter_name='Tint', default_value=u.LinearColor(*sig_rgb, 1.0))
        assert ed.connect_material_property(t, '', u.MaterialProperty.MP_BASE_COLOR)

    if mt is not None:
        s = make_node(mat, u.MaterialExpressionTextureSample, -520, 0,
                      texture=mt, sampler_type=sampler_for_texture(mt))
        assert ed.connect_material_property(s, 'R', u.MaterialProperty.MP_METALLIC)
    else:
        m = make_node(mat, u.MaterialExpressionScalarParameter, -520, 0,
                      parameter_name='Metal', default_value=0.45)
        assert ed.connect_material_property(m, '', u.MaterialProperty.MP_METALLIC)

    if rg is not None:
        s = make_node(mat, u.MaterialExpressionTextureSample, -520, 220,
                      texture=rg, sampler_type=sampler_for_texture(rg))
        assert ed.connect_material_property(s, 'R', u.MaterialProperty.MP_ROUGHNESS)
    else:
        r = make_node(mat, u.MaterialExpressionScalarParameter, -520, 220,
                      parameter_name='Rough', default_value=0.38)
        assert ed.connect_material_property(r, '', u.MaterialProperty.MP_ROUGHNESS)

    if nm is not None:
        s = make_node(mat, u.MaterialExpressionTextureSample, -520, 440,
                      texture=nm, sampler_type=sampler_for_texture(nm, is_normal=True))
        assert ed.connect_material_property(s, '', u.MaterialProperty.MP_NORMAL)

    assert lib.save_loaded_asset(mat, False), f'Failed saving {path}'
    return mat


def import_glove_l():
    name = 'SK_Glove_L'
    path = f'{GRIP_DEST}/{name}'
    report = json.loads((HAND_SRC / 'SM_Glove_L.json').read_text(encoding='utf-8'))

    if not lib.does_asset_exist(path):
        ui = u.FbxImportUI()
        for key, value in dict(
            import_as_skeletal=True, import_mesh=True, import_materials=False,
            import_textures=False, import_animations=False, create_physics_asset=False,
            automated_import_should_detect_type=False,
            mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
        ).items():
            ui.set_editor_property(key, value)
        ui.skeletal_mesh_import_data.set_editor_property(
            'normal_import_method', u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
        )
        task = u.AssetImportTask()
        task.filename = str(HAND_SRC / (name + '.fbx'))
        task.destination_path = GRIP_DEST
        task.destination_name = name
        task.factory = u.FbxFactory()
        task.automated = True
        task.replace_existing = False
        task.save = False
        task.options = ui
        tools.import_asset_tasks([task])
        model, = [obj for obj in task.get_objects() if isinstance(obj, u.SkeletalMesh)]
        skeleton = model.get_editor_property('skeleton')
        assert skeleton.get_name() == name + '_Skeleton'
        assert lib.save_loaded_asset(skeleton, False)
        slots = model.get_editor_property('materials')
        for i, slot in enumerate(slots):
            label = str(slot.get_editor_property('imported_material_slot_name'))
            mat = lib.load_asset(f'{GRIP_DEST}/M_Grip_{label}')
            assert mat is not None, f'Missing shared grip material M_Grip_{label}'
            slot.set_editor_property('material_interface', mat)
            slots[i] = slot
        model.set_editor_property('materials', slots)
        assert lib.save_loaded_asset(model, False)

    model = lib.load_asset(path)
    assert model is not None
    assert model.get_editor_property('skeleton').get_name() == name + '_Skeleton'
    slots = model.get_editor_property('materials')
    assert sorted(str(s.get_editor_property('imported_material_slot_name')) for s in slots) == sorted(report['materials'])
    u.log('GRIP_L_VALIDATED')


def main():
    manifest_path = SRC / 'manifest.json'
    assert manifest_path.is_file(), f'Missing {manifest_path}'
    manifest = json.loads(manifest_path.read_text(encoding='utf-8'))

    if not lib.does_directory_exist(MAT_DIR):
        lib.make_directory(MAT_DIR)

    # 1. Create/update shared 12 PBR Forge materials (incl. LEDGreen & LEDAmber)
    shared_mats = {}
    for name, (rgb, metal, rough, glow, ntex) in FORGE_MATS.items():
        shared_mats[name] = build_pbr_mat(MAT_DIR, f'M_Forge_{name}', rgb, metal, rough, glow, ntex, overwrite=True)
        u.log(f'IMPORT_MESHY151 mat M_Forge_{name}')

    # 2. Remove stale SM_Lance so legacy unused slots (Enamel, Carbon) vanish cleanly
    lance_pkg = f'{DEST}/SM_Lance'
    if lib.does_asset_exist(lance_pkg):
        lib.delete_asset(lance_pkg)
        u.log('IMPORT_MESHY151 deleted stale SM_Lance')

    # 3. Import all 35 polished Meshy weapons (never touch Modern Strike!)
    tex_defs = [
        ('base_color', 'BaseColor', True, False),
        ('metallic',   'Metallic',  False, False),
        ('roughness',  'Roughness', False, False),
        ('normal',     'Normal',    False, True),
    ]
    for name, info in sorted(manifest.items()):
        assert name not in MODERN_STRIKE, f'Refusing to overwrite Modern Strike weapon {name}'
        fbx = str(info.get('fbx') or (SRC / f'SM_{name}.fbx'))
        assert Path(fbx).is_file(), f'Missing {fbx}'

        src_kind = info.get('source_kind', 'ready')
        overwrite_tex = (src_kind == 'batch151')
        src_tex = info.get('source_textures') or {}
        tex_map = {}
        for key, suffix, is_srgb, is_norm in tex_defs:
            tex_map[key] = import_texture(
                src_tex.get(key),
                f'T_{name}_{suffix}',
                is_srgb=is_srgb,
                is_normal=is_norm,
                overwrite=overwrite_tex,
            )

        sig_rgb = tuple(info['signal_rgb'])
        ion_rgb = tuple(info['ion_rgb'])
        sig_mat = build_signal_textured_mat(name, sig_rgb, tex_map)
        ion_mat = build_pbr_mat(DEST, f'M_{name}_Ion', ion_rgb, 0.05, 0.14, 3.2, None, overwrite=True)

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
                u.log_warning(f'IMPORT_MESHY151 unexpected slot {sname} on SM_{name}')
        assert 'Ion' in slot_names, f'SM_{name} missing mandatory Ion slot!'
        assert 'Signal' in slot_names, f'SM_{name} missing mandatory Signal slot!'
        mesh.set_editor_property('allow_cpu_access', True)
        assert lib.save_loaded_asset(mesh, False), f'Failed saving SM_{name}'
        u.log(
            f'IMPORT_MESHY151 mesh SM_{name} [{src_kind}] '
            f'slots={len(slot_names)} tex={"Y" if tex_map.get("base_color") else "N"}'
        )

    # 4. Final audit: confirm ALL 44 SM_* in Armory have valid Ion & Signal slots!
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
        assert 'Signal' in snames, f'{leaf} missing Signal slot in final audit: {snames}'
    assert sm_count == 44, f'Expected 44 SM_* assets in Armory, found {sm_count}'
    u.log(f'IMPORT_MESHY151_VALIDATED meshes={sm_count}')

    # 5. Import real unmirrored left hand SK_Glove_L
    import_glove_l()


if __name__ == '__main__':
    main()
