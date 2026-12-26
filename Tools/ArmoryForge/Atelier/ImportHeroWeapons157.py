"""Import the 6 Wave 1 P0 hero weapons (2K baked PBR) in an isolated Armory.uproject."""
import json
import os
from pathlib import Path
import unreal as u

root = Path(os.environ['MA_ATELIER'])
assert Path(u.Paths.get_project_file_path()).name == 'Armory.uproject'
manifest = json.loads((root / 'manifest.json').read_text(encoding='utf-8'))
verify = os.environ.get('MA_VERIFY') == '1'

lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
ed = u.MaterialEditingLibrary

armory_dir = '/Game/Pickups/Armory'
action_dir = '/Game/Pickups/Armory/Actions'
atelier_dir = '/Game/Pickups/Armory/Atelier'
hero_tex_dir = atelier_dir + '/Hero157'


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
    full = hero_tex_dir + '/' + dest_name
    if not verify:
        tex = ingest_file(src_path, hero_tex_dir, dest_name)
        tex.set_editor_property('compression_settings', compression)
        tex.set_editor_property('srgb', srgb)
        if compression == u.TextureCompressionSettings.TC_NORMALMAP:
            tex.set_editor_property('flip_green_channel', False)
        tex.set_editor_property('lod_group', u.TextureGroup.TEXTUREGROUP_WEAPON)
        save(tex)
    tex = lib.load_asset(full)
    assert isinstance(tex, u.Texture2D), full
    assert tex.get_editor_property('srgb') == srgb, f'sRGB mismatch on {full}'
    assert tex.get_editor_property('compression_settings') == compression, f'Comp mismatch on {full}'
    return tex


def ensure_master(default_bc, default_orm, default_nrm, default_em):
    path = atelier_dir + '/M_AF_HeroPBR'
    if not verify:
        if lib.does_asset_exist(path):
            lib.delete_asset(path)
        mat = tools.create_asset('M_AF_HeroPBR', atelier_dir, u.Material, u.MaterialFactoryNew())
        assert mat, 'Failed to create M_AF_HeroPBR'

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
                      parameter_name='EmissiveScale', default_value=3.0)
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


def import_mesh(fbx_path, dest_dir, label, slot_map):
    full = dest_dir + '/' + label
    if not verify:
        ui = u.FbxImportUI()
        for k, v in dict(import_as_skeletal=False, import_mesh=True, import_materials=False,
                         import_textures=False, import_animations=False,
                         automated_import_should_detect_type=False,
                         mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():
            ui.set_editor_property(k, v)
        for k, v in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                         combine_meshes=True, auto_generate_collision=False,
                         generate_lightmap_u_vs=False, transform_vertex_to_absolute=True).items():
            ui.static_mesh_import_data.set_editor_property(k, v)
        mesh = ingest_file(fbx_path, dest_dir, label, factory=u.FbxFactory(), options=ui)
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
for name, meta in sorted(manifest.items()):
    tex_info = meta['textures']
    imported_tex[name] = (
        import_tex(tex_info['base_color'], f'T_{name}_BaseColor', u.TextureCompressionSettings.TC_DEFAULT, True),
        import_tex(tex_info['orm'], f'T_{name}_ORM', u.TextureCompressionSettings.TC_MASKS, False),
        import_tex(tex_info['normal'], f'T_{name}_Normal', u.TextureCompressionSettings.TC_NORMALMAP, False),
        import_tex(tex_info['emissive'], f'T_{name}_Emissive', u.TextureCompressionSettings.TC_DEFAULT, True),
    )

first_name = sorted(manifest.keys())[0]
master = ensure_master(*imported_tex[first_name])
report['assets'].append('Pickups/Armory/Atelier/M_AF_HeroPBR.uasset')

for name, meta in sorted(manifest.items()):
    tex_info = meta['textures']
    t_bc, t_orm, t_nrm, t_em = imported_tex[name]
    for suf in ('BaseColor', 'ORM', 'Normal', 'Emissive'):
        report['assets'].append(f'Pickups/Armory/Atelier/Hero157/T_{name}_{suf}.uasset')

    mi_name = f'MI_AF_Hero_{name}'
    mi_path = f'{hero_tex_dir}/{mi_name}'
    if not verify:
        if lib.does_asset_exist(mi_path):
            lib.delete_asset(mi_path)
        mi = tools.create_asset(mi_name, hero_tex_dir, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        ed.set_material_instance_parent(mi, master)
        assert ed.set_material_instance_texture_parameter_value(mi, 'BaseColor', t_bc)
        assert ed.set_material_instance_texture_parameter_value(mi, 'ORM', t_orm)
        assert ed.set_material_instance_texture_parameter_value(mi, 'Normal', t_nrm)
        assert ed.set_material_instance_texture_parameter_value(mi, 'Emissive', t_em)
        assert ed.set_material_instance_scalar_parameter_value(mi, 'EmissiveScale', float(tex_info.get('emissive_scale', 3.0)))
        save(mi)
    mi = lib.load_asset(mi_path)
    assert isinstance(mi, u.MaterialInstanceConstant), mi_path
    report['assets'].append(f'Pickups/Armory/Atelier/Hero157/{mi_name}.uasset')

    # Preserve dynamic M_AF_Light-parented Ion material slot for ArenaMechanism.cpp Signal pulses!
    ion_candidates = [f'{atelier_dir}/MI_AF_{name}_Ion', f'{atelier_dir}/MI_AF_{name}Ion', f'{atelier_dir}/MI_AF_RailPistol_Ion']
    ion_mat = None
    for cand in ion_candidates:
        if lib.does_asset_exist(cand):
            ion_mat = lib.load_asset(cand)
            break
    assert ion_mat, f'No Ion material found for {name} in {ion_candidates}'

    chassis_slot = f'Chassis_{name}'
    body_info = import_mesh(meta['fbx_body'], armory_dir, f'SM_{name}', {chassis_slot: mi, 'Ion': ion_mat})
    action_info = import_mesh(meta['fbx_action'], action_dir, f'SM_{name}_Action', {chassis_slot: mi})
    assert 'Ion' in body_info[2], f'Ion slot missing on SM_{name}'
    report['meshes'][f'SM_{name}'] = body_info
    report['meshes'][f'SM_{name}_Action'] = action_info
    report['assets'].append(f'Pickups/Armory/SM_{name}.uasset')
    report['assets'].append(f'Pickups/Armory/Actions/SM_{name}_Action.uasset')

out_file = root / ('hero_checked.json' if verify else 'hero_staged.json')
out_file.write_text(json.dumps(report, indent=2), encoding='utf-8')
print(f'HERO_WEAPONS_{"VERIFY" if verify else "STAGE"}_OK count={len(report["meshes"])}')
