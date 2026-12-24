"""Run in a clean, isolated Unreal content project with the legacy FBX factory."""
import os, json
from pathlib import Path
import unreal as u

root=Path(os.environ['MA_ATELIER'])
data=json.loads((root/'manifest.json').read_text())
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
ed=u.MaterialEditingLibrary
dest='/Game/Pickups/Armory'
art=dest+'/Atelier'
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

def texture(name,normal):
    src=root/'Textures'/('T_AF_'+name+('_N' if normal else '')+'.tga')
    obj=ingest(src,art)
    obj.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if normal else u.TextureCompressionSettings.TC_MASKS)
    obj.set_editor_property('srgb',False)
    return save(obj)

def master(family):
    mat=tools.create_asset('M_AF_'+family,art,u.Material,u.MaterialFactoryNew())
    assert mat, 'Start in a clean staging directory'
    def node(cls,x,y,**args):
        n=ed.create_material_expression(mat,cls,x,y)
        for k,v in args.items():n.set_editor_property(k,v)
        return n
    def prop(n,p):assert ed.connect_material_property(n,'',p)
    def mix(n,tex,pin,y):
        mult=node(u.MaterialExpressionMultiply,-285,y)
        assert ed.connect_material_expressions(n,'',mult,'A')
        assert ed.connect_material_expressions(tex,pin,mult,'B')
        return mult
    color=node(u.MaterialExpressionVectorParameter,-940,-370,parameter_name='Tint',default_value=u.LinearColor(.13,.13,.13,1))
    metal=node(u.MaterialExpressionScalarParameter,-520,260,parameter_name='Metal',default_value=.8)
    rough=node(u.MaterialExpressionScalarParameter,-930,80,parameter_name='Rough',default_value=.37)
    if family=='Light':
        sig=node(u.MaterialExpressionVectorParameter,-540,480,parameter_name='Signal',default_value=u.LinearColor(1,.45,.12,1))
        prop(sig,u.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        mask=node(u.MaterialExpressionTextureSample,-785,-180,texture=texture(family,False),
                  sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        color=mix(color,mask,'R',-255)
        rough=mix(rough,mask,'G',65)
        norm=node(u.MaterialExpressionTextureSample,-540,460,texture=texture(family,True),
                  sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        prop(norm,u.MaterialProperty.MP_NORMAL)
    prop(color,u.MaterialProperty.MP_BASE_COLOR)
    prop(metal,u.MaterialProperty.MP_METALLIC)
    prop(rough,u.MaterialProperty.MP_ROUGHNESS)
    return save(mat)

def material(key,params,name=''):
    rgb,metal,rough=params
    family={'Grip':'Rubber','Walnut':'Timber','Ion':'Light','Glass':'Light','Lining':'Rubber',
            'Ceramic':'Coat','Signal':'Coat'}.get(key,'Brush')
    mi=tools.create_asset('MI_AF_'+name+key,art,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    ed.set_material_instance_parent(mi,masters[family])
    assert ed.set_material_instance_vector_parameter_value(mi,'Tint',u.LinearColor(*rgb,1))
    assert ed.set_material_instance_scalar_parameter_value(mi,'Metal',float(metal))
    assert ed.set_material_instance_scalar_parameter_value(mi,'Rough',float(rough if family=='Light' else rough*1.2))
    if family=='Light':
        assert ed.set_material_instance_vector_parameter_value(mi,'Signal',u.LinearColor(*(c*(2.6 if key=='Ion' else .17) for c in rgb),1))
    return save(mi)

def static(label,folder,materials):
    ui=u.FbxImportUI()
    for k,v in dict(import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,
                    import_animations=False,automated_import_should_detect_type=False,
                    mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():ui.set_editor_property(k,v)
    for k,v in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,combine_meshes=True,
                    auto_generate_collision=False,generate_lightmap_u_vs=False,transform_vertex_to_absolute=True).items():
        ui.static_mesh_import_data.set_editor_property(k,v)
    mesh=ingest(root/'FBX'/(label+'.fbx'),folder,ui)
    assert isinstance(mesh,u.StaticMesh),label
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        key=str(slot.get_editor_property('material_slot_name'))
        mesh.set_material(i,materials[key])
    mesh.set_editor_property('allow_cpu_access',True)
    return save(mesh)

def audit(mesh,label,keys,tris):
    slots=mesh.get_editor_property('static_materials')
    names=[str(slot.get_editor_property('material_slot_name')) for slot in slots]
    assert set(names)==set(keys) and len(names)<=12,(label,names,keys)
    assert all(slot.get_editor_property('material_interface').get_path_name().startswith(art+'/MI_AF_') for slot in slots)
    b=mesh.get_bounding_box()
    assert 0.5 < (b.max-b.min).length() < 150,(label,b)
    return dict(mesh=label,slots=names,min=list(b.min.to_tuple()),max=list(b.max.to_tuple()),sourceTriangles=tris)

if not check:
    masters={k:master(k) for k in ['Brush','Coat','Rubber','Timber','Light']}
    materials={k:material(k,v) for k,v in data['materials'].items() if k not in ('Signal','Ion')}
records=[]
for entry in data['models']:
    name=entry['name']
    if not check:
        materials['Ion']=material('Ion',entry['ion'],name+'_')
        materials['Signal']=material('Signal',entry['shell'],name+'_')
    for label,tris,keys in entry['meshes']:
        folder=dest+('/Actions' if label.endswith('_Action') else '/Reloads' if label.endswith(('_Open','_Mag')) else '')
        mesh=lib.load_asset(folder+'/'+label) if check else static(label,folder,materials)
        records.append(audit(mesh,label,keys,tris))
    u.log('ATELIER '+name+' ready')
assert len(records)==112
(root/('verified.json' if check else 'imported.json')).write_text(json.dumps(records,indent=2))

