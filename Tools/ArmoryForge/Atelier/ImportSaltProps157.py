"""Import the 6 Wave 2 Salt tactical props (2K baked PBR) in an isolated SaltProps.uproject."""
import json
import os
from pathlib import Path
import unreal as u

root = Path(os.environ['MA_ATELIER'])
assert Path(u.Paths.get_project_file_path()).name == 'SaltProps.uproject'
manifest = json.loads((root / 'manifest.json').read_text(encoding='utf-8-sig'))
verify = os.environ.get('MA_VERIFY') == '1'

lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
ed = u.MaterialEditingLibrary

props_dir = '/Game/Pickups/Salt/Props'
mat_dir = props_dir + '/Materials'
tex_dir = props_dir + '/Textures'


def save(obj):
    assert obj and lib.save_loaded_asset(obj, False), str(obj)
    return obj


def ingest_file(src_path, dest_dir, dest_name, factory=None, options=None):
    task = u.AssetImportTask()
    task.filename = str(src_path)
    task.destination_path = dest_dir
    task.destination_name = dest_name
    task.automated = True
    task.replace_existing = True
    task.save = False
    if options is not None:
        task.options = options
    if factory is not None:
        task.factory = factory
    tools.import_asset_tasks([task])
    obj = lib.load_asset(dest_dir + '/' + dest_name)
    assert obj, f'Failed to import {src_path} -> {dest_dir}/{dest_name}'
    return obj


def import_tex(src_path, dest_name, compression, srgb):
    full = tex_dir + '/' + dest_name
    if not verify:
        tex = ingest_file(src_path, tex_dir, dest_name)
        tex.set_editor_property('compression_settings', compression)
        tex.set_editor_property('srgb', srgb)
        if compression == u.TextureCompressionSettings.TC_NORMALMAP:
            tex.set_editor_property('flip_green_channel', False)
        tex.set_editor_property('lod_group', u.TextureGroup.TEXTUREGROUP_WORLD)
        save(tex)
    tex = lib.load_asset(full)
    assert isinstance(tex, u.Texture2D), full
    assert tex.get_editor_property('srgb') == srgb, f'sRGB mismatch on {full}'
    assert tex.get_editor_property('compression_settings') == compression, f'Comp mismatch on {full}'
    return tex


def ensure_master_pbr(default_bc, default_orm, default_nrm, default_em):
    """Unified 2K PBR master material with default texture= bindings (prevents WorldGridMaterial!)."""
    path = mat_dir + '/M_SaltPropPBR'
    if not verify:
        mat = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(
            'M_SaltPropPBR', mat_dir, u.Material, u.MaterialFactoryNew())
        assert mat, 'Failed to create M_SaltPropPBR'
        ed.delete_all_material_expressions(mat)

        def node(cls, x, y, **kw):
            n = ed.create_material_expression(mat, cls, x, y)
            for k, v in kw.items():
                n.set_editor_property(k, v)
            return n

        p_base = node(u.MaterialExpressionTextureSampleParameter2D, -520, -320,
                      parameter_name='BaseColor',
                      texture=default_bc,
                      sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
        p_orm = node(u.MaterialExpressionTextureSampleParameter2D, -520, -40,
                     parameter_name='ORM',
                     texture=default_orm,
                     sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        p_norm = node(u.MaterialExpressionTextureSampleParameter2D, -520, 260,
                      parameter_name='Normal',
                      texture=default_nrm,
                      sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        p_emis = node(u.MaterialExpressionTextureSampleParameter2D, -520, 540,
                      parameter_name='Emissive',
                      texture=default_em,
                      sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
        s_emis = node(u.MaterialExpressionScalarParameter, -520, 800,
                      parameter_name='EmissiveScale', default_value=0.0)
        mul_e = node(u.MaterialExpressionMultiply, -220, 560)

        assert ed.connect_material_property(p_base, 'RGB', u.MaterialProperty.MP_BASE_COLOR)
        assert ed.connect_material_property(p_orm, 'R', u.MaterialProperty.MP_AMBIENT_OCCLUSION)
        assert ed.connect_material_property(p_orm, 'G', u.MaterialProperty.MP_ROUGHNESS)
        assert ed.connect_material_property(p_orm, 'B', u.MaterialProperty.MP_METALLIC)
        assert ed.connect_material_property(p_norm, 'RGB', u.MaterialProperty.MP_NORMAL)
        assert ed.connect_material_expressions(p_emis, 'RGB', mul_e, 'A')
        assert ed.connect_material_expressions(s_emis, '', mul_e, 'B')
        assert ed.connect_material_property(mul_e, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
        ed.layout_material_expressions(mat)
        save(mat)
    mat = lib.load_asset(path)
    assert isinstance(mat, u.Material), path
    return mat


def ensure_molotov_glass_mat(mat_name='M_Salt_Molotov_Glass'):
    """Fresnel-driven dark bottle-green translucent glass shader for SM_Salt_Molotov."""
    path = mat_dir + '/' + mat_name
    if not verify:
        mat = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(
            mat_name, mat_dir, u.Material, u.MaterialFactoryNew())
        assert mat, f'Failed to create {mat_name}'
        ed.delete_all_material_expressions(mat)
        mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property('translucency_lighting_mode',
                                u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)

        def node(cls, x, y, **kw):
            n = ed.create_material_expression(mat, cls, x, y)
            for k, v in kw.items():
                n.set_editor_property(k, v)
            return n

        c_base = node(u.MaterialExpressionVectorParameter, -460, -240,
                      parameter_name='BaseColor',
                      default_value=u.LinearColor(0.04, 0.14, 0.05, 1.0))
        s_op_min = node(u.MaterialExpressionScalarParameter, -620, 0,
                        parameter_name='OpacityMin', default_value=0.08)
        s_op_max = node(u.MaterialExpressionScalarParameter, -620, 120,
                        parameter_name='OpacityMax', default_value=0.58)
        fresnel = node(u.MaterialExpressionFresnel, -620, 260,
                       exponent=3.2, base_reflect_fraction=0.04)
        op_lerp = node(u.MaterialExpressionLinearInterpolate, -320, 110)
        s_rgh = node(u.MaterialExpressionScalarParameter, -460, 380,
                     parameter_name='Roughness', default_value=0.03)
        s_spec = node(u.MaterialExpressionScalarParameter, -460, 500,
                      parameter_name='Specular', default_value=1.0)
        s_ior = node(u.MaterialExpressionScalarParameter, -460, 620,
                     parameter_name='Refraction', default_value=1.08)

        assert ed.connect_material_expressions(s_op_min, '', op_lerp, 'A')
        assert ed.connect_material_expressions(s_op_max, '', op_lerp, 'B')
        assert ed.connect_material_expressions(fresnel, '', op_lerp, 'Alpha')
        assert ed.connect_material_property(c_base, '', u.MaterialProperty.MP_BASE_COLOR)
        assert ed.connect_material_property(op_lerp, '', u.MaterialProperty.MP_OPACITY)
        assert ed.connect_material_property(s_rgh, '', u.MaterialProperty.MP_ROUGHNESS)
        assert ed.connect_material_property(s_spec, '', u.MaterialProperty.MP_SPECULAR)
        assert ed.connect_material_property(s_ior, '', u.MaterialProperty.MP_REFRACTION)
        ed.layout_material_expressions(mat)
        save(mat)
    mat = lib.load_asset(path)
    assert isinstance(mat, u.Material), path
    assert mat.get_editor_property('blend_mode') == u.BlendMode.BLEND_TRANSLUCENT, path
    assert mat.get_editor_property('translucency_lighting_mode') == u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING, path
    return mat


def ensure_molotov_liquid_mat(mat_name='M_Salt_Molotov_Liquid'):
    """Opaque glossy amber-orange gasoline shader (avoids translucent-inside-translucent haze)."""
    path = mat_dir + '/' + mat_name
    if not verify:
        mat = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(
            mat_name, mat_dir, u.Material, u.MaterialFactoryNew())
        assert mat, f'Failed to create {mat_name}'
        ed.delete_all_material_expressions(mat)
        mat.set_editor_property('blend_mode', u.BlendMode.BLEND_OPAQUE)

        def node(cls, x, y, **kw):
            n = ed.create_material_expression(mat, cls, x, y)
            for k, v in kw.items():
                n.set_editor_property(k, v)
            return n

        c_base = node(u.MaterialExpressionVectorParameter, -420, -200,
                      parameter_name='BaseColor',
                      default_value=u.LinearColor(0.56, 0.17, 0.015, 1.0))
        s_rgh = node(u.MaterialExpressionScalarParameter, -420, 40,
                     parameter_name='Roughness', default_value=0.05)
        s_spec = node(u.MaterialExpressionScalarParameter, -420, 160,
                      parameter_name='Specular', default_value=0.92)
        c_emis = node(u.MaterialExpressionVectorParameter, -420, 300,
                      parameter_name='EmissiveColor',
                      default_value=u.LinearColor(0.08, 0.025, 0.002, 1.0))

        assert ed.connect_material_property(c_base, '', u.MaterialProperty.MP_BASE_COLOR)
        assert ed.connect_material_property(s_rgh, '', u.MaterialProperty.MP_ROUGHNESS)
        assert ed.connect_material_property(s_spec, '', u.MaterialProperty.MP_SPECULAR)
        assert ed.connect_material_property(c_emis, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
        ed.layout_material_expressions(mat)
        save(mat)
    mat = lib.load_asset(path)
    assert isinstance(mat, u.Material), path
    assert mat.get_editor_property('blend_mode') == u.BlendMode.BLEND_OPAQUE, path
    return mat


def import_mesh(fbx_path, label, slot_map):
    full = props_dir + '/' + label
    if not verify:
        ui = u.FbxImportUI()
        for k, v in dict(import_as_skeletal=False, import_mesh=True, import_materials=False,
                         import_textures=False, import_animations=False,
                         automated_import_should_detect_type=False,
                         mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():
            ui.set_editor_property(k, v)
        for k, v in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                         combine_meshes=True, auto_generate_collision=True,
                         generate_lightmap_u_vs=False, transform_vertex_to_absolute=True).items():
            ui.static_mesh_import_data.set_editor_property(k, v)
        mesh = ingest_file(fbx_path, props_dir, label, factory=u.FbxFactory(), options=ui)
        mesh.set_editor_property('allow_cpu_access', True)
        for i, slot in enumerate(mesh.get_editor_property('static_materials')):
            sname = str(slot.get_editor_property('material_slot_name'))
            assert sname in slot_map, f'Unexpected slot {sname} on {label}'
            mesh.set_material(i, slot_map[sname])
        save(mesh)
    mesh = lib.load_asset(full)
    assert isinstance(mesh, u.StaticMesh), full
    assert mesh.get_editor_property('allow_cpu_access'), f'CPU access missing on {full}'
    found = []
    for i, slot in enumerate(mesh.get_editor_property('static_materials')):
        sname = str(slot.get_editor_property('material_slot_name'))
        found.append(sname)
        assert sname in slot_map, f'Unexpected slot {sname} on {label}'
        assert mesh.get_material(i) == slot_map[sname], f'Material mismatch on {label}:{sname}'
    b = mesh.get_bounding_box()
    return [list(b.min.to_tuple()), list(b.max.to_tuple()), sorted(found)]


report = {'assets': [], 'meshes': {}}
imported_tex = {}

# 1. Import ALL 2K PBR PNG textures FIRST so master material binds valid default texture= refs!
for name, meta in sorted(manifest.items()):
    ti = meta['textures']
    t_bc = import_tex(ti['base_color'], f'T_Salt_{name}_BaseColor', u.TextureCompressionSettings.TC_DEFAULT, True)
    t_orm = import_tex(ti['orm'], f'T_Salt_{name}_ORM', u.TextureCompressionSettings.TC_MASKS, False)
    t_nrm = import_tex(ti['normal'], f'T_Salt_{name}_Normal', u.TextureCompressionSettings.TC_NORMALMAP, False)
    t_em = import_tex(ti['emissive'], f'T_Salt_{name}_Emissive', u.TextureCompressionSettings.TC_DEFAULT, True)
    imported_tex[name] = (t_bc, t_orm, t_nrm, t_em)
    for suf in ('BaseColor', 'ORM', 'Normal', 'Emissive'):
        report['assets'].append(f'Pickups/Salt/Props/Textures/T_Salt_{name}_{suf}.uasset')

first_name = sorted(manifest.keys())[0]
master = ensure_master_pbr(*imported_tex[first_name])
report['assets'].append('Pickups/Salt/Props/Materials/M_SaltPropPBR.uasset')

m_glass = ensure_molotov_glass_mat('M_Salt_Molotov_Glass')
m_liquid = ensure_molotov_liquid_mat('M_Salt_Molotov_Liquid')
report['assets'].append('Pickups/Salt/Props/Materials/M_Salt_Molotov_Glass.uasset')
report['assets'].append('Pickups/Salt/Props/Materials/M_Salt_Molotov_Liquid.uasset')

# 2. Create per-prop MaterialInstanceConstant + import StaticMesh
for name, meta in sorted(manifest.items()):
    ti = meta['textures']
    t_bc, t_orm, t_nrm, t_em = imported_tex[name]
    mi_name = f'MI_Salt_{name}'
    mi_path = f'{mat_dir}/{mi_name}'
    if not verify:
        if lib.does_asset_exist(mi_path):
            lib.delete_asset(mi_path)
        mi = tools.create_asset(mi_name, mat_dir, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        ed.set_material_instance_parent(mi, master)
        assert ed.set_material_instance_texture_parameter_value(mi, 'BaseColor', t_bc)
        assert ed.set_material_instance_texture_parameter_value(mi, 'ORM', t_orm)
        assert ed.set_material_instance_texture_parameter_value(mi, 'Normal', t_nrm)
        assert ed.set_material_instance_texture_parameter_value(mi, 'Emissive', t_em)
        assert ed.set_material_instance_scalar_parameter_value(mi, 'EmissiveScale', float(ti.get('emissive_scale', 0.0)))
        save(mi)
    mi = lib.load_asset(mi_path)
    assert isinstance(mi, u.MaterialInstanceConstant), mi_path
    report['assets'].append(f'Pickups/Salt/Props/Materials/{mi_name}.uasset')

    slot_map = {f'M_Salt_{name}': mi}
    if name == 'Molotov':
        slot_map['M_Salt_Molotov_Glass'] = m_glass
        slot_map['M_Salt_Molotov_Liquid'] = m_liquid

    asset_name = meta['asset']
    info = import_mesh(meta['fbx_path'], asset_name, slot_map)
    report['meshes'][asset_name] = info
    report['assets'].append(f'Pickups/Salt/Props/{asset_name}.uasset')

out_file = root / ('saltprops_checked.json' if verify else 'saltprops_staged.json')
out_file.write_text(json.dumps(report, indent=2), encoding='utf-8')
print(f'SALT_PROPS_{"VERIFY" if verify else "STAGE"}_OK count={len(report["meshes"])}')
