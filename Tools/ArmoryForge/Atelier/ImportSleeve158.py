"""Unreal commandlet for InstallSleeve158.ps1. Run once to import and again to audit on disk."""
import json
import math
import os
from pathlib import Path
import shutil

import unreal as u


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


stage = Path(os.environ['MA_SLEEVE_STAGE']).resolve()
ready = stage / os.environ['MA_SLEEVE_READY']
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.get_project_file_path())).resolve()
require(ready.parent == stage and project == ready / 'Armory.uproject', f'Wrong project: {project}')
verify = os.environ['MA_VERIFY'] == '1'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
ed = u.MaterialEditingLibrary
# Headless commandlets do not populate the editor subsystem collection.
# These mesh helpers operate entirely on the supplied asset.
sm = u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
armory = '/Game/Pickups/Armory'
atelier = armory + '/Atelier'
surfaces = atelier + '/Sleeve158'
chassis = 'Chassis_LanceSleeve'
sockets = {'GripR': (3, 0, 0), 'Muzzle': (46, 0, 0)}


def save(obj):
    require(lib.save_loaded_asset(obj, False), f'Could not save {obj}')


def asset(package, expected):
    obj = lib.load_asset(package)
    require(isinstance(obj, expected), f'Expected {expected} at {package}')
    return obj


def ingest(source, package, options=None):
    require(not lib.does_asset_exist(package), f'Expected fresh stage for {package}')
    task = u.AssetImportTask()
    task.filename = str(source)
    task.destination_path, task.destination_name = package.rsplit('/', 1)
    task.automated = True
    task.replace_existing = False
    task.save = False
    if options:
        task.factory = u.FbxFactory()
        task.options = options
    tools.import_asset_tasks([task])
    require(lib.does_asset_exist(package), f'Failed to import {source} to {package}')


def texture(name, compression, srgb):
    label = f'T_LanceSleeve_{name}'
    package = surfaces + '/' + label
    if not verify:
        # Interchange can derive the asset name from the source filename.
        source = ready / 'Sources' / (label + '.png')
        source.parent.mkdir(exist_ok=True)
        shutil.copyfile(stage / 'textures' / (name + '.png'), source)
        ingest(source, package)
    tex = asset(package, u.Texture2D)
    settings = dict(compression_settings=compression, srgb=srgb, lod_group=u.TextureGroup.TEXTUREGROUP_WEAPON)
    if name == 'Normal':
        settings['flip_green_channel'] = False
    if not verify:
        for key, value in settings.items():
            tex.set_editor_property(key, value)
        save(tex)
    for key, value in settings.items():
        require(tex.get_editor_property(key) == value, f'{label} incorrect {key}')
    return tex


def instance(name, parent_name, textures, scalars, colors):
    parent = asset(atelier + '/' + parent_name, u.Material)
    if not verify:
        mi = tools.create_asset(name, surfaces, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        require(mi, f'Could not create {name}')
        ed.set_material_instance_parent(mi, parent)
        for key, tex in textures.items():
            require(ed.set_material_instance_texture_parameter_value(mi, key, tex), f'{name}.{key}')
        for key, value in scalars.items():
            require(ed.set_material_instance_scalar_parameter_value(mi, key, value), f'{name}.{key}')
        for key, rgba in colors.items():
            require(ed.set_material_instance_vector_parameter_value(mi, key, u.LinearColor(*rgba)), f'{name}.{key}')
        save(mi)
    mi = asset(surfaces + '/' + name, u.MaterialInstanceConstant)
    require(mi.get_editor_property('parent') == parent, f'Wrong parent for {name}')
    for key, tex in textures.items():
        require(ed.get_material_instance_texture_parameter_value(mi, key) == tex, f'{name}.{key}')
    for key, value in scalars.items():
        require(math.isclose(ed.get_material_instance_scalar_parameter_value(mi, key), value, abs_tol=1e-5), f'{name}.{key}')
    for key, rgba in colors.items():
        color = ed.get_material_instance_vector_parameter_value(mi, key)
        for actual, wanted in zip((color.r, color.g, color.b, color.a), rgba):
            require(math.isclose(actual, wanted, abs_tol=1e-5), f'{name}.{key}')
    return mi


def mesh_import(source, package):
    ui = u.FbxImportUI()
    for key, value in dict(import_as_skeletal=False, import_mesh=True, import_materials=False,
                           import_textures=False, import_animations=False, automated_import_should_detect_type=False,
                           mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():
        ui.set_editor_property(key, value)
    for key, value in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                           combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False,
                           transform_vertex_to_absolute=True).items():
        ui.static_mesh_import_data.set_editor_property(key, value)
    ingest(source, package, ui)


def check_bounds(mesh, suffix):
    box = mesh.get_bounding_box()
    lo, hi = box.min.to_tuple(), box.max.to_tuple()
    # Same origin in cm. The sleeve follows the bore through the cuff.
    if suffix == '_Arm':
        minimum, maximum = (-46, -8, -8), (7, 8, 8)
        require(lo[0] <= -37 and hi[0] >= -1, f'Arm reach {lo}, {hi}')
        for axis in (1, 2):
            require(lo[axis] <= -5 and hi[axis] >= 5 and abs(lo[axis] + hi[axis]) <= 2,
                    f'Arm off bore axis: {lo}, {hi}')
    else:
        minimum, maximum = (-24, -9, -11), (48, 9, 11)
        if not suffix:
            require(lo[0] <= -16 and abs(hi[0] - 46) <= 1, f'Cuff or muzzle misplaced: {lo}, {hi}')
    for a, b, lower, upper in zip(lo, hi, minimum, maximum):
        require(lower <= a < b <= upper, f'{mesh.get_name()} bounds {lo}, {hi}')
    return [lo, hi]


def part(suffix, materials):
    label = 'SM_LanceSleeve' + suffix
    package = armory + ('/Actions/' if suffix else '/') + label
    if not verify:
        mesh_import(stage / 'fbx' / (label + '.fbx'), package)
    mesh = asset(package, u.StaticMesh)
    slots = [str(slot.get_editor_property('material_slot_name')) for slot in mesh.get_editor_property('static_materials')]
    require(sorted(slots) == sorted(materials), f'{label} unexpected slots {slots}')
    if not verify:
        mesh.set_editor_property('allow_cpu_access', True)
        for index, slot in enumerate(slots):
            mesh.set_material(index, materials[slot])
        for lod in range(mesh.get_num_lods()):
            for section in range(mesh.get_num_sections(lod)):
                if sm.is_section_collision_enabled(mesh, lod, section):
                    sm.enable_section_collision(mesh, False, lod, section)
        if not suffix:
            for name, xyz in sockets.items():
                require(not mesh.find_socket(name), f'Unexpected FBX socket {name}')
                socket = u.StaticMeshSocket(outer=mesh)
                socket.set_editor_property('socket_name', name)
                socket.set_editor_property('relative_location', u.Vector(*xyz))
                mesh.add_socket(socket)
        save(mesh)
    require(mesh.get_editor_property('allow_cpu_access'), f'{label} CPU access')
    for index, slot in enumerate(slots):
        require(mesh.get_material(index) == materials[slot], f'{label} wrong material for {slot}')
    require(sm.get_simple_collision_count(mesh) == 0 and sm.get_convex_collision_count(mesh) == 0,
            f'{label} collision geometry')
    lods = []
    for lod in range(mesh.get_num_lods()):
        sections = mesh.get_num_sections(lod)
        triangles = mesh.get_num_triangles(lod)
        vertices = mesh.get_num_vertices(lod)
        channels = mesh.get_num_tex_coords(lod)
        require(min(sections, triangles, vertices, channels) > 0, f'{label} empty LOD or missing UVs at LOD {lod}')
        for section in range(sections):
            require(not sm.is_section_collision_enabled(mesh, lod, section), f'{label} collision {lod}:{section}')
        lods.append(dict(triangles=triangles, vertices=vertices, uv_channels=channels, sections=sections))
    require(lods and lods[0]['sections'] == len(slots), f'{label} LOD0 material sections')
    found = {}
    if not suffix:
        for name, xyz in sockets.items():
            socket = mesh.find_socket(name)
            require(socket, f'{label} missing {name}')
            found[name] = socket.get_editor_property('relative_location').to_tuple()
            require(found[name] == xyz, f'{label} {name} misplaced: {found[name]}')
    return dict(bounds_cm=check_bounds(mesh, suffix), slots=slots, lods=lods, sockets=found)


tc = u.TextureCompressionSettings
maps = dict(BaseColor=texture('BaseColor', tc.TC_DEFAULT, True),
            ORM=texture('ORM', tc.TC_MASKS, False),
            Normal=texture('Normal', tc.TC_NORMALMAP, False),
            Emissive=texture('Emissive', tc.TC_DEFAULT, True))
hero = instance('MI_AF_Hero_LanceSleeve', 'M_AF_HeroPBR', maps, dict(EmissiveScale=3.0), {})
cyan = (0.03, 0.72, 1.0)
ion = instance('MI_AF_LanceSleeve_Ion', 'M_AF_Light', {}, dict(Metal=0.65, Rough=0.25),
               dict(Tint=(*cyan, 1), Signal=(*(v * 2.6 for v in cyan), 1)))
# The cloth uses the same UV atlas as the chassis. Suppress all emission on
# this mesh, including bleed from adjacent lights in distant mip levels.
woven = instance('MI_AF_LanceSleeve_Arm', 'M_AF_HeroPBR', maps, dict(EmissiveScale=0.0), {})
meshes = {'SM_LanceSleeve': part('', {chassis: hero, 'Ion': ion}),
          'SM_LanceSleeve_Action': part('_Action', {chassis: hero}),
          'SM_LanceSleeve_Arm': part('_Arm', {chassis: woven})}
report = dict(meshes=meshes, lod0_triangles=sum(m['lods'][0]['triangles'] for m in meshes.values()),
              arm_material=woven.get_name(),
              arm_emission=ed.get_material_instance_scalar_parameter_value(woven, 'EmissiveScale'))
path = ready / ('sleeve_checked.json' if verify else 'sleeve_staged.json')
path.write_text(json.dumps(report, indent=2, sort_keys=True, allow_nan=False), encoding='utf-8')
