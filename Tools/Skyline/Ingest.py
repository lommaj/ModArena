"""Run in a clean, isolated Unreal content project with the legacy FBX factory."""
import os, json
from pathlib import Path
import unreal as u

root=Path(os.environ['MA_ATELIER'])
data=json.loads((root/'scene.json').read_text())
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
ed=u.MaterialEditingLibrary
dest='/Game/Foundry/Skyline'
art=dest
check=os.getenv('MA_VERIFY')=='1'
assert Path(u.Paths.get_project_file_path()).name=='Armory.uproject'
def save(obj):
    assert obj and lib.save_loaded_asset(obj,False),str(obj)
    return obj

def ingest(path,directory,options=None):
    task=u.AssetImportTask()
    task.filename=str(path)
    task.destination_path=directory
    task.destination_name=path.stem
    task.automated=True
    task.replace_existing=True
    task.save=False
    if options:
        task.options=options
        task.factory=u.FbxFactory()
    tools.import_asset_tasks([task])
    return lib.load_asset(directory+'/'+path.stem)

def static(label,folder,materials):
    ui=u.FbxImportUI()
    for k,v in dict(import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,
                    import_animations=False,automated_import_should_detect_type=False,
                    mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():ui.set_editor_property(k,v)
    for k,v in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,combine_meshes=True,
                    build_nanite=not label.endswith("Horizon"),auto_generate_collision=False,generate_lightmap_u_vs=False,transform_vertex_to_absolute=True).items():
        ui.static_mesh_import_data.set_editor_property(k,v)
    mesh=ingest(root/'FBX'/(label+'.fbx'),folder,ui)
    assert isinstance(mesh,u.StaticMesh),label
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        key=str(slot.get_editor_property('material_slot_name'))
        mesh.set_material(i,materials[key])
    assert bool(mesh.get_editor_property('nanite_settings').enabled)==(not label.endswith('Horizon'))
    return save(mesh)

def texture(name,kind=None):
    asset=ingest(root/(name+'.tga'),art)
    if kind:
        asset.set_editor_property('compression_settings',kind)
        asset.set_editor_property('srgb',False)
    return save(asset)

def start(name):
    if lib.does_asset_exist(art+'/'+name):
        m=lib.load_asset(art+'/'+name)
        ed.delete_all_material_expressions(m)
        return m
    return tools.create_asset(name,art,u.Material,u.MaterialFactoryNew())
def node(cls,x,y,**args):
    n=ed.create_material_expression(mat,cls,x,y)
    for k,v in args.items():n.set_editor_property(k,v)
    return n
def prop(n,p):assert ed.connect_material_property(n,'',p)
def mul(a,b,y,channel=''):
    m=node(u.MaterialExpressionMultiply,-260,y)
    assert ed.connect_material_expressions(a,'',m,'A')
    assert ed.connect_material_expressions(b,channel,m,'B')
    return m
def finish():
    ed.layout_material_expressions(mat)
    save(mat)
palette=json.loads((root/'palette.json').read_text())
if not check:
    lib.make_directory(art)
    field=ingest(root/'T_Skyline_DeepField.tga',art)
    field.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_SKYBOX)
    field.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_BC7)
    field.set_editor_property('srgb',True)
    field.set_editor_property('never_stream',True)
    field.set_editor_property('virtual_texture_streaming',False)
    field.set_editor_property('max_texture_size',8192)
    field.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
    save(field)
    mask=texture('T_SC_Patina',u.TextureCompressionSettings.TC_MASKS)
    normal=texture('T_SC_Hone',u.TextureCompressionSettings.TC_NORMALMAP)
    mat=start('M_SC_Celestial')
    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('is_sky',True)
    args={'Panorama':node(u.MaterialExpressionTextureObject,-910,0,texture=field),
          'ToEye':node(u.MaterialExpressionCameraVectorWS,-910,270),
          'Azimuth':node(u.MaterialExpressionVectorParameter,-910,410,parameter_name='Azimuth',default_value=u.LinearColor(1,0,0,1))}
    pins=[]
    for key in args:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
    sky=node(u.MaterialExpressionCustom,-630,0,inputs=pins,code=Path(__file__).with_name('Sky.ush').read_text(),
             output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    for key,source in args.items():assert ed.connect_material_expressions(source,'',sky,key)
    prop(mul(sky,node(u.MaterialExpressionConstant,-475,360,r=2.55),100),u.MaterialProperty.MP_EMISSIVE_COLOR)
    finish()
    skyMat=mat
    mat=start('M_SC_Finish')
    mat.set_editor_property('used_with_nanite',True)
    paint=node(u.MaterialExpressionVectorParameter,-900,-340,parameter_name='Tint',default_value=u.LinearColor(.4,.4,.4,1))
    metal=node(u.MaterialExpressionScalarParameter,-630,20,parameter_name='Metal',default_value=.4)
    grain=node(u.MaterialExpressionTextureSample,-810,165,texture=mask,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    rough=node(u.MaterialExpressionScalarParameter,-620,480,parameter_name='Rough',default_value=.46)
    strength=node(u.MaterialExpressionScalarParameter,-580,-150,parameter_name='Power',default_value=0.)
    prop(mul(paint,grain,-220,'R'),u.MaterialProperty.MP_BASE_COLOR)
    prop(mul(rough,grain,320,'G'),u.MaterialProperty.MP_ROUGHNESS)
    prop(metal,u.MaterialProperty.MP_METALLIC)
    prop(mul(paint,strength,120),u.MaterialProperty.MP_EMISSIVE_COLOR)
    prop(node(u.MaterialExpressionTextureSample,-420,570,texture=normal,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL),u.MaterialProperty.MP_NORMAL)
    finish()
    materials={}
    for key,(r,g,b,met,rough,power) in palette.items():
        name='MI_SC_'+key
        mi=lib.load_asset(art+'/'+name) if lib.does_asset_exist(art+'/'+name) else tools.create_asset(name,art,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
        ed.set_material_instance_parent(mi,mat)
        assert ed.set_material_instance_vector_parameter_value(mi,'Tint',u.LinearColor(r,g,b,1))
        for propname,value in [('Power',power),('Metal',met),('Rough',rough)]:
            assert ed.set_material_instance_scalar_parameter_value(mi,propname,float(value))
        materials[key]=save(mi)
    for key in data:
        if not lib.does_asset_exist(art+'/'+key):
            static(key,art,{'Glass':skyMat} if key.endswith('Horizon') else materials)
assert lib.load_asset(art+'/M_SC_Finish').get_editor_property('used_with_nanite')
field=lib.load_asset(art+'/T_Skyline_DeepField')
assert field.blueprint_get_size_x()==8192 and field.blueprint_get_size_y()==4096
assert field.get_editor_property('never_stream')
assert field.get_editor_property('compression_settings')==u.TextureCompressionSettings.TC_BC7
bounds={}
for key,(keys,tris) in data.items():
    mesh=lib.load_asset(art+'/'+key)
    assert isinstance(mesh,u.StaticMesh),key
    slots=mesh.get_editor_property('static_materials')
    names=[str(s.get_editor_property('material_slot_name')) for s in slots]
    assert set(names)==set(keys),(key,names)
    assert all(s.get_editor_property('material_interface').get_path_name().startswith(art+'/') for s in slots),key
    assert bool(mesh.get_editor_property('nanite_settings').enabled)==(not key.endswith('Horizon')),key
    b=mesh.get_bounding_box()
    bounds[key]=[*b.min.to_tuple(),*b.max.to_tuple()]
    if key=='SM_SC_Launch':
        box=mesh.get_bounding_box()
        assert abs(box.max.x-100)<1 and abs(box.max.y-100)<1 and 4<box.max.z<8,str(box)
(root/'imported.json').write_text(json.dumps(bounds,indent=2))
u.log('ATELIER Skyline ready')
