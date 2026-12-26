"""Build and reload material-only first-person glove variants in a scratch project."""
import json
import math
import os
from pathlib import Path

import unreal as u


def require(test, message):
    if not test:
        raise RuntimeError(message)


root = Path(u.Paths.convert_relative_path_to_full(u.Paths.get_project_file_path())).resolve()
require(root.name == 'GripSurfaces.uproject' and root.parent.name.startswith('Ready-') and
        root.parent == Path(os.environ['MA_GRIP_SCRATCH']).resolve(), 'Wrong scratch project')
stage = root.parent
phase = os.environ['MA_GRIP_PHASE']
require(phase in ('Build', 'Verify'), 'Bad pass')
build = phase == 'Build'
src = '/Game/Rigs/Grip/'
dest = src + 'Surface158'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
ed = u.MaterialEditingLibrary
mesh = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem) or u.get_default_object(u.SkeletalMeshEditorSubsystem)

# Linear tints. The anatomical palm has woven backing with four leather
# contact welts. Keep the same authored UVs, welts, stitches and finger pads.
# Surface, tint, roughness midpoint, roughness variation, specular, metallic.
styles = {
    'Field': {
        'Woven':    ('Twill',   (.044,.048,.055), .78, .34, .20, .00),
        'Leather':  ('Leather', (.079,.067,.057), .56, .46, .30, .00),
        'Rubber':   ('Rubber',  (.025,.028,.031), .70, .23, .23, .00),
        'Ceramic':  ('Rubber',  (.156,.158,.145), .54, .23, .34, .03),
        'Binding':  ('Twill',   (.213,.115,.052), .72, .31, .23, .00),
        'Titanium': ('Rubber',  (.206,.210,.216), .42, .30, .40, .82),
        'Signal':   ('Rubber',  (.058,.86,.90),   .31, .10, .31, .00),
    },
    'Tactical': {
        'Woven':    ('Twill',   (.040,.044,.046), .80, .32, .17, .00),
        'Leather':  ('Leather', (.062,.052,.045), .59, .44, .26, .00),
        'Rubber':   ('Rubber',  (.019,.021,.022), .73, .25, .18, .00),
        'Ceramic':  ('Rubber',  (.042,.043,.041), .70, .28, .19, .00),
        'Binding':  ('Twill',   (.116,.107,.056), .81, .30, .18, .00),
        'Titanium': ('Rubber',  (.053,.055,.054), .69, .26, .23, .13),
        'Signal':   ('Twill',   (.053,.055,.050), .81, .24, .17, .00),
    },
}


def load(path, cls):
    result = lib.load_asset(path)
    require(isinstance(result, cls), 'Missing '+path)
    return result


def save(obj):
    require(lib.save_loaded_asset(obj, False), 'Save '+obj.get_name())


def glove(path, side, tactical=False):
    obj = load(src+path, u.SkeletalMesh)
    labels = [str(slot.get_editor_property('imported_material_slot_name'))
              for slot in obj.get_editor_property('materials')]
    require(sorted(labels) == sorted(styles['Field']) == sorted(styles['Tactical']), path+' slots')
    require([str(slot.get_editor_property('material_slot_name')) for slot in obj.get_editor_property('materials')]
            == labels, path+' imported and runtime slot names differ')
    skeleton = obj.get_editor_property('skeleton')
    require(skeleton.get_path_name() == src+f'SK_Glove_{side}_Skeleton.SK_Glove_{side}_Skeleton', path+' skeleton')
    require(mesh.get_lod_count(obj) == 1 and not obj.get_editor_property('physics_asset'), path+' LOD or physics')
    sections = mesh.get_num_sections(obj, 0)
    vertices = mesh.get_num_verts(obj, 0)
    require(sections == 7 and vertices >= 11912, path+' layout')
    for n, slot in enumerate(obj.get_editor_property('materials')):
        ref = ('Tactical158/MI_Tactical158_' if tactical else 'M_Grip_') + labels[n]
        require(slot.get_editor_property('material_interface') == load(src+ref, u.MaterialInterface), path+' default '+ref)
    if tactical:
        for n in range(sections):
            enabled = mesh.get_section_recompute_tangent(obj, 0, n)
            if isinstance(enabled, (tuple, list)):
                enabled = all(enabled)
            require(enabled is True, path+' tangent section '+str(n))
    return dict(mesh=path, labels=labels, vertices=vertices, sections=sections, skeleton=skeleton.get_name())


def texture(tile, channel):
    name = f'T_Grip158_{tile}_{channel}'
    if build:
        task = u.AssetImportTask()
        task.filename = str(stage / 'Tiles' / (name + '.png'))
        task.destination_path = dest
        task.destination_name = name
        task.automated = True
        task.save = False
        tools.import_asset_tasks([task])
    obj = load(dest+'/'+name, u.Texture2D)
    tc = u.TextureCompressionSettings
    settings = dict(compression_settings=tc.TC_NORMALMAP if channel == 'Normal' else tc.TC_MASKS,
                    srgb=False, lod_group=u.TextureGroup.TEXTUREGROUP_CHARACTER,
                    address_x=u.TextureAddress.TA_WRAP, address_y=u.TextureAddress.TA_WRAP)
    if channel == 'Normal':
        settings['flip_green_channel'] = False
    if build:
        for k, v in settings.items():
            obj.set_editor_property(k, v)
        save(obj)
    for k, v in settings.items():
        require(obj.get_editor_property(k) == v, name+'.'+k)
    return obj


def master():
    name = 'M_Grip158_Surface'
    if build:
        mat = tools.create_asset(name, dest, u.Material, u.MaterialFactoryNew())
        require(mat, name)
        mat.set_editor_property('used_with_skeletal_mesh', True)
        def node(kind, x, y, **settings):
            n = ed.create_material_expression(mat, getattr(u, 'MaterialExpression'+kind), x, y)
            require(n, kind)
            for key, value in settings.items():
                n.set_editor_property(key, value)
            return n

        def wire(a, out, b, pin):
            require(ed.connect_material_expressions(a, out, b, pin), 'Connection '+pin)

        def link(n, key, out=''):
            require(ed.connect_material_property(n, out, getattr(u.MaterialProperty, 'MP_'+key)), key)

        def scalar(key, value, x, y):
            return node('ScalarParameter', x, y, parameter_name=key, default_value=value)

        def pair(kind, a, b, x, y, out=''):
            n = node(kind, x, y)
            wire(a, out, n, 'A')
            wire(b, '', n, 'B')
            return n

        # Native UV0 wraps once per nominal 6 cm. All relief comes from
        # tangent normals with no displacement or world-space projection.
        sampler = u.MaterialSamplerType
        mask = node('TextureSampleParameter2D', -1240, -490, parameter_name='Grain',
                    texture=tiles['Twill']['Grain'], sampler_type=sampler.SAMPLERTYPE_MASKS)
        normal = node('TextureSampleParameter2D', -360, 505, parameter_name='Relief',
                      texture=tiles['Twill']['Relief'], sampler_type=sampler.SAMPLERTYPE_NORMAL)
        tint = node('VectorParameter', -920, -715, parameter_name='Tint',
                    default_value=u.LinearColor(.044,.048,.055,1))
        level = node('Multiply', -875, -476, const_b=2.)
        wire(mask, 'R', level, 'A')
        link(pair('Multiply', tint, level, -410, -560), 'BASE_COLOR')
        bias = node('Add', -870, -235, const_b=-.5)
        wire(mask, 'G', bias, 'A')
        spread = pair('Multiply', bias, scalar('Variation', .30, -870, -70), -605, -160)
        link(pair('Add', spread, scalar('Rough', .74, -605, 0), -330, -125), 'ROUGHNESS')
        link(mask, 'AMBIENT_OCCLUSION', 'B')
        link(normal, 'NORMAL', 'RGB')
        link(scalar('Metal', 0., -330, -420), 'METALLIC')
        link(scalar('Sheen', .2, -330, -266), 'SPECULAR')
        sig = node('VectorParameter', -685, 145, parameter_name='Signal', default_value=u.LinearColor(0,0,0,1))
        link(pair('Multiply', sig, scalar('Glow', 0., -685, 327), -330, 195), 'EMISSIVE_COLOR')
        save(mat)
    mat = load(dest+'/'+name, u.Material)
    require(mat.get_editor_property('used_with_skeletal_mesh'), 'Missing skeletal permutation')
    for key, expected in [('BASE_COLOR','Multiply'), ('ROUGHNESS','Add'), ('NORMAL','TextureSampleParameter2D'),
                          ('AMBIENT_OCCLUSION','TextureSampleParameter2D'), ('METALLIC','ScalarParameter'),
                          ('SPECULAR','ScalarParameter'), ('EMISSIVE_COLOR','Multiply')]:
        n = ed.get_material_property_input_node(mat, getattr(u.MaterialProperty, 'MP_'+key))
        require(isinstance(n, getattr(u, 'MaterialExpression'+expected)), key+' graph')
    return mat


def instance(style, slot, values):
    tile, tint, rough, variation, spec, metal = values
    name = f'MI_Grip158_{style}_{slot}'
    lit = style == 'Field' and slot == 'Signal'
    params = dict(Rough=rough, Variation=variation, Sheen=spec, Metal=metal, Glow=float(lit))
    vectors = dict(Tint=tint, Signal=(.079,1.17,1.22) if lit else (0.,0.,0.))
    require(0 < rough-.5*variation <= rough+.5*variation <= 1, name+' roughness')
    if build:
        mi = tools.create_asset(name, dest, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        require(mi, name)
        ed.set_material_instance_parent(mi, parent)
        for key, tex in tiles[tile].items():
            require(ed.set_material_instance_texture_parameter_value(mi, key, tex), name+'.'+key)
        for key, value in params.items():
            require(ed.set_material_instance_scalar_parameter_value(mi, key, value), name+'.'+key)
        for key, rgb in vectors.items():
            require(ed.set_material_instance_vector_parameter_value(mi, key, u.LinearColor(*rgb,1)), name+'.'+key)
        save(mi)
    mi = load(dest+'/'+name, u.MaterialInstanceConstant)
    require(mi.get_editor_property('parent') == parent, name+' parent')
    for key, tex in tiles[tile].items():
        require(ed.get_material_instance_texture_parameter_value(mi, key) == tex, name+'.'+key)
    for key, value in params.items():
        require(math.isclose(ed.get_material_instance_scalar_parameter_value(mi, key), value, abs_tol=1.e-5), name+'.'+key)
    for key, rgb in vectors.items():
        actual = ed.get_material_instance_vector_parameter_value(mi, key)
        require(all(math.isclose(getattr(actual, c), v, abs_tol=1.e-5) for c, v in zip('rgba', (*rgb,1))), name+'.'+key)
    return dict(asset=mi.get_path_name(), tile=tile, params=params, vectors=vectors)


hands = [glove('SK_Glove_R','R'), glove('SK_Glove_L','L'), glove('Tactical158/SK_Glove_L158','L', True)]
require(hands[1]['vertices'] == hands[2]['vertices'], 'Left reference mismatch')
tiles = {tile: dict(Grain=texture(tile, 'Grain'), Relief=texture(tile, 'Normal'))
         for tile in ('Twill', 'Leather', 'Rubber')}
parent = master()
finishes = {style: {slot: instance(style, slot, values) for slot, values in slots.items()}
            for style, slots in styles.items()}
report = dict(hands=hands, parent=parent.get_path_name(), finishes=finishes)
(stage/(phase+'.json')).write_text(json.dumps(report, sort_keys=True, indent=2), encoding='utf-8')
u.log('GRIP SURFACES READY '+phase)
