"""Duplicate the submitted glove with local tangent regeneration and matte weave materials."""
import hashlib
import json
import math
import os
import random
import struct
import zlib
from pathlib import Path
import unreal as u


def check(value, message):
    if not value:
        raise RuntimeError(message)


stage = Path(os.environ['MA_GLOVE_STAGE']).resolve()
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.get_project_file_path())).resolve()
root = project.parent
check(root.parent == stage and root.name == os.environ['MA_GLOVE_ROOT'] and
      project.name == 'Glove.uproject' and root.name.startswith('Ready-'), 'Wrong scratch project')
verify = os.environ['MA_GLOVE_PASS'] == 'Verify'
src = '/Game/Rigs/Grip'
dest = src + '/Tactical158'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
ed = u.MaterialEditingLibrary
mesh = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem) or u.get_default_object(u.SkeletalMeshEditorSubsystem)

# Slot names mirror both original gloves. Only the left duplicate gets this finish.
# The raised readout becomes charcoal stitching. One broad band is muted olive.
styles = {
    'Woven':    ((.052,.060,.068), .82, .17, .98),
    'Rubber':   ((.022,.027,.032), .72, .20, .18),
    'Leather':  ((.043,.044,.041), .70, .23, .38),
    'Ceramic':  ((.045,.049,.053), .74, .22, .25),
    'Binding':  ((.121,.121,.066), .86, .15, .85),
    'Titanium': ((.046,.053,.055), .77, .22, .35),
    'Signal':   ((.055,.062,.066), .81, .14, .66),
}


def asset(path, cls):
    obj = lib.load_asset(path)
    check(isinstance(obj, cls), f'{path}: expected {cls}')
    return obj


def save(obj):
    check(lib.save_loaded_asset(obj, False), f'Could not save {obj}')


def weave():
    # A 6 cm repeat in the existing HandForge UVs, with more weft threads along
    # the stretched cuff. Standard mips filter the high frequencies at play size.
    name = 'T_Tactical158_Twill'
    file = root / (name + '.png')
    if not verify:
        size = 256
        rng = random.Random(158)
        raw = bytearray()
        for j in range(size):
            raw.append(0)
            for i in range(size):
                u0, v0 = (i+.5)*16/size, (j+.5)*36/size
                a, b = math.sin(math.pi*u0)**2, math.sin(math.pi*v0)**2
                warp = (int(u0)-int(v0)) % 4 < 2
                t = (.7*a+.3*b) if warp else (.3*a+.7*b)
                shade = 144 + 87*t + 14*warp + 7*math.sin(.5*math.pi*(u0-v0)) + 6*rng.gauss(0,1)
                gray = max(0, min(255, round(shade)))
                raw.extend((gray, gray, gray))
        def chunk(kind, data):
            return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind+data))
        file.write_bytes(b'\x89PNG\r\n\x1a\n' +
            chunk(b'IHDR', struct.pack('>2I5B', size, size, 8, 2, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(bytes(raw))) + chunk(b'IEND', b''))
        task = u.AssetImportTask()
        task.filename = str(file)
        task.destination_path = dest
        task.destination_name = name
        task.automated = True
        task.save = False
        tools.import_asset_tasks([task])
    tex = asset(dest + '/' + name, u.Texture2D)
    flags = dict(compression_settings=u.TextureCompressionSettings.TC_MASKS,
                 srgb=False, lod_group=u.TextureGroup.TEXTUREGROUP_CHARACTER)
    if not verify:
        for key, value in flags.items():
            tex.set_editor_property(key, value)
        save(tex)
    for key, value in flags.items():
        check(tex.get_editor_property(key) == value, 'Texture settings: '+key)
    return tex


def finish(tex):
    name = 'M_Tactical158_Cloth'
    if not verify:
        mat = tools.create_asset(name, dest, u.Material, u.MaterialFactoryNew())
        check(mat, 'Could not create material')
        mat.set_editor_property('used_with_skeletal_mesh', True)
        def node(kind, x, y, **settings):
            n = ed.create_material_expression(mat, getattr(u, 'MaterialExpression'+kind), x, y)
            for k,v in settings.items():
                n.set_editor_property(k, v)
            return n
        def wire(a, out, b, pin):
            check(ed.connect_material_expressions(a,out,b,pin), 'Failed wire '+pin)
        def link(n, prop):
            check(ed.connect_material_property(n,'',getattr(u.MaterialProperty, 'MP_'+prop)), prop)
        tile = node('TextureSample', -1100,-400,texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        strength = node('ScalarParameter', -1030,-60, parameter_name='Weave', default_value=1.)
        fiber = node('LinearInterpolate', -690,-340, const_a=1.)
        wire(tile, 'R', fiber, 'B')
        wire(strength,'',fiber,'Alpha')
        tint = node('VectorParameter', -680,-70, parameter_name='Tint', default_value=u.LinearColor(.04,.05,.06,1.))
        color = node('Multiply', -360,-170)
        wire(fiber,'',color,'A')
        wire(tint,'',color,'B')
        link(color, 'BASE_COLOR')
        link(node('ScalarParameter', -360, 35, parameter_name='Rough',default_value=.8), 'ROUGHNESS')
        link(node('ScalarParameter', -360, 213, parameter_name='Sheen',default_value=.17), 'SPECULAR')
        save(mat)
    mat = asset(dest+'/'+name, u.Material)
    check(mat.get_editor_property('used_with_skeletal_mesh'), 'No skeletal permutation')
    for key in ('BASE_COLOR','SPECULAR','ROUGHNESS'):
        check(ed.get_material_property_input_node(mat,getattr(u.MaterialProperty,'MP_'+key)),key)
    check(not ed.get_material_property_input_node(mat,u.MaterialProperty.MP_EMISSIVE_COLOR), 'Unexpected light')
    return mat


def instance(label, parent):
    name = 'MI_Tactical158_' + label
    tint, rough, sheen, weave_amount = styles[label]
    params = {'Rough':rough, 'Sheen':sheen, 'Weave':weave_amount}
    if not verify:
        mi = tools.create_asset(name, dest, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        check(mi, 'Create '+name)
        ed.set_material_instance_parent(mi, parent)
        for key, value in params.items():
            check(ed.set_material_instance_scalar_parameter_value(mi, key, value), key)
        check(ed.set_material_instance_vector_parameter_value(mi,'Tint',u.LinearColor(*tint,1)), 'Tint')
        save(mi)
    mi = asset(dest+'/'+name, u.MaterialInstanceConstant)
    check(mi.get_editor_property('parent') == parent, name+' parent')
    for key, value in params.items():
        check(abs(ed.get_material_instance_scalar_parameter_value(mi,key)-value)<1.e-5,name+'.'+key)
    color = ed.get_material_instance_vector_parameter_value(mi,'Tint')
    check(all(abs(getattr(color,c)-v)<1.e-5 for c,v in zip('rgb',tint)),name+' tint')
    return mi


def summary(model):
    lods = mesh.get_lod_count(model)
    check(lods == 1,'Expected one source LOD')
    slots = model.get_editor_property('materials')
    labels = [str(s.get_editor_property('imported_material_slot_name')) for s in slots]
    check(sorted(labels)==sorted(styles),'Unexpected material contract')
    sections = mesh.get_num_sections(model,0)
    vertices = mesh.get_num_verts(model,0)
    check(vertices>=11912 and sections>=7, 'LOD data missing')
    check(not model.get_editor_property('physics_asset'),'Unexpected physics body')
    return dict(lods=lods, vertices=vertices, sections=sections, labels=labels,
                skeleton=model.get_editor_property('skeleton').get_path_name())


base = asset(src+'/SK_Glove_L',u.SkeletalMesh)
result = summary(base)
check(result['skeleton']==src+'/SK_Glove_L_Skeleton.SK_Glove_L_Skeleton','Wrong reference skeleton')
target = dest+'/SK_Glove_L158'
if not verify:
    check(not lib.does_asset_exist(target), 'Expected fresh project')
    check(lib.duplicate_asset(src+'/SK_Glove_L',target),'Could not duplicate support glove')
model = asset(target,u.SkeletalMesh)
check(summary(model)==result,'Duplication changed source layout')
master = finish(weave())
surfaces = {label:instance(label,master) for label in styles}
if not verify:
    slots = model.get_editor_property('materials')
    for i,label in enumerate(result['labels']):
        entry = slots[i]
        entry.set_editor_property('material_interface',surfaces[label])
        slots[i] = entry
    model.set_editor_property('materials',slots)
    for s in range(result['sections']):
        check(mesh.set_section_recompute_tangent(model,0,s,True),'Tangent rebuild '+str(s))
    save(model)
check(summary(model)==result,'Tangent regeneration changed mesh layout')
for s in range(result['sections']):
    value = mesh.get_section_recompute_tangent(model,0,s)
    if isinstance(value, (list,tuple)):
        value = all(value)
    check(value is True,'Tangents disabled for section '+str(s))
for label,slot in zip(result['labels'],model.get_editor_property('materials')):
    check(slot.get_editor_property('material_interface')==surfaces[label],label+' missing')
result.update(id='SK_Glove_L158',tangent_sections=result['sections'],materials=styles,
    twill=hashlib.sha256((root/'T_Tactical158_Twill.png').read_bytes()).hexdigest())
(root/(os.environ['MA_GLOVE_PASS']+'.json')).write_text(json.dumps(result,sort_keys=True,indent=2))
u.log('SUPPORT_GLOVE PASS '+str(result))
