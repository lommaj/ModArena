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
CLASSIC_SHELLS=frozenset({
    'SM_SC_2Fort','SM_SC_Badlands','SM_SC_CampingGrounds','SM_SC_Deck16',
    'SM_SC_Dustbowl','SM_SC_DustII','SM_SC_FacingWorlds','SM_SC_Inferno',
    'SM_SC_LongestYard','SM_SC_Morpheus','SM_SC_Nuke','SM_SC_Office',
    'SM_SC_SpaceCTF','SM_SC_Well',
})
NANITE_RESIDENCY_KB=32768
def is_nanite_mesh(label):
    return not label.endswith(('Horizon','_Riad','FortCanal','FortSteam')) and not label.startswith('SM_SC_Loose')
def run_wall_seams_audit(keys):
    """Run WallSeams.py audit against available LOD0 .xyz dumps for classic shells."""
    shells=sorted(CLASSIC_SHELLS.intersection(keys))
    if not shells:return
    strict=os.getenv('MA_STRICT_SEAMS','1')!='0'
    search_dirs=[Path(p) for p in (os.getenv('MA_WALL_AUDIT'),os.getenv('MA_EXCHANGE')) if p]
    search_dirs.extend((root/'WallAudit',root))
    audit_dir=next((d for d in search_dirs if d.is_dir() and any((d/(s+'.xyz')).is_file() for s in shells)),None)
    if audit_dir is None:
        u.log(f'WallSeams audit: no .xyz LOD0 buffers found for {len(shells)} classic shells (checked {[str(d) for d in search_dirs]}); set MA_WALL_AUDIT=<folder> after -WallAudit to enforce post-import gate.')
        return
    try:
        import runpy
        seams=runpy.run_path(str(Path(__file__).with_name('WallSeams.py')))
    except Exception as exc:
        u.log_warning(f'WallSeams audit skipped (failed to load WallSeams.py: {exc})')
        return
    failures=[]
    for shell in shells:
        if shell=='SM_SC_DustII' and (audit_dir/'SM_SC_Riad.xyz').is_file() and (audit_dir/'SM_SC_DustII.xyz').is_file():
            job=('SM_SC_Riad','SM_SC_DustII')
        elif (audit_dir/(shell+'.xyz')).is_file():
            job=(shell,)
        else:
            continue
        walls=seams['audit'](str(audit_dir),job)
        if walls:
            failures.append((job,len(walls)))
    if failures:
        msg=f'WallSeams audit detected severe coplanar panel overlaps (>1 cm2, min altitude >=2 cm): {failures}'
        if strict:
            raise RuntimeError(msg)
        u.log_warning(msg)
    else:
        u.log(f'WallSeams audit passed for shells in {audit_dir}')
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
    is_shell=label in CLASSIC_SHELLS
    normals=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    if is_shell or label=='SM_SC_Riad':
        normals=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS
    for k,v in dict(normal_import_method=normals,combine_meshes=True,
                    build_nanite=not is_shell and is_nanite_mesh(label),auto_generate_collision=False,generate_lightmap_u_vs=False,transform_vertex_to_absolute=True).items():
        ui.static_mesh_import_data.set_editor_property(k,v)
    mesh=ingest(root/'FBX'/(label+'.fbx'),folder,ui)
    assert isinstance(mesh,u.StaticMesh),label
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        key=str(slot.get_editor_property('material_slot_name'))
        mesh.set_material(i,materials[key])
    if is_shell:
        # Configure the dense fallback before the first Nanite build. The default
        # simplifier collapses thin mullions, bevels, and sign outlines and
        # leaves missing tangent bases across all 14 classic map shells.
        settings=mesh.get_editor_property('nanite_settings')
        settings.set_editor_property('enabled',True)
        settings.set_editor_property('target_minimum_residency_in_kb',NANITE_RESIDENCY_KB)
        settings.set_editor_property('fallback_relative_error',0.)
        settings.set_editor_property('fallback_target',u.NaniteFallbackTarget.RELATIVE_ERROR)
        mesh.set_editor_property('nanite_settings',settings)
    assert bool(mesh.get_editor_property('nanite_settings').enabled)==is_nanite_mesh(label)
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
    if 'SM_SC_Riad' in data and not lib.does_asset_exist(art+'/M_Riad'):
        exec(Path(__file__).with_name('RiadMaterials.py').read_text(),globals())
        riad_materials()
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
    if 'SM_SC_FacingWorlds' in data:
        orbit=ingest(root/'T_SC_OrbitalSky.tga',art)
        for setting in ('lod_group','compression_settings','srgb','never_stream',
                        'virtual_texture_streaming','max_texture_size','address_y'):
            orbit.set_editor_property(setting,field.get_editor_property(setting))
        save(orbit)
        mat=start('M_SC_Precession')
        mat.set_editor_property('two_sided',True)
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        mat.set_editor_property('is_sky',True)
        args={'Panorama':node(u.MaterialExpressionTextureObject,-910,0,texture=orbit),
              'ToEye':node(u.MaterialExpressionCameraVectorWS,-910,270),
              'Azimuth':node(u.MaterialExpressionVectorParameter,-910,410,parameter_name='Azimuth',default_value=u.LinearColor(1,0,0,1)),
              'GameSeconds':node(u.MaterialExpressionTime,-910,610),
              'PreviewSeconds':node(u.MaterialExpressionScalarParameter,-910,760,parameter_name='PreviewSeconds',default_value=-1.)}
        pins=[]
        for key in args:
            pin=u.CustomInput()
            pin.set_editor_property('input_name',key)
            pins.append(pin)
        source=Path(__file__).with_name('Sky.ush').read_text()
        spin=Path(__file__).with_name('Orbit.ush').read_text()
        assert source.count('float2 east =')==1
        code=source.replace('float2 east =',spin+'\nfloat2 east =')
        shader=node(u.MaterialExpressionCustom,-630,0,inputs=pins,code=code,
                    output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for key,source in args.items():assert ed.connect_material_expressions(source,'',shader,key)
        prop(mul(shader,node(u.MaterialExpressionConstant,-475,360,r=2.1),100),u.MaterialProperty.MP_EMISSIVE_COLOR)
        finish()
    mat=start('M_SC_Finish')
    mat.set_editor_property('used_with_instanced_static_meshes',True)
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
    if 'SM_SC_Riad' in data:
        riad=lib.load_asset(art+'/M_Riad')
        if not riad.get_editor_property('used_with_instanced_static_meshes'):
            riad.set_editor_property('used_with_instanced_static_meshes',True)
            save(riad)
        for label in json.loads(Path(__file__).with_name('Riad.json').read_text()):
            materials[label]=lib.load_asset(art+'/MI_Riad_'+label)
            assert materials[label],label
    finishes=[]
    if 'SM_SC_Riad' in data:
        finishes.extend(('Flax','Sienna','Kilim','Limewash','BluePine','Packing','Wool'))
    if {'SM_SC_2Fort','SM_SC_FacingWorlds'}.intersection(data):
        finishes.extend(('Rainstone','Keel','Ceramica'))
    if 'SM_SC_2Fort' in data:finishes.append('Brine')
    if 'SM_SC_FacingWorlds' in data:finishes.extend(('Regolith','Talus','Crust'))
    if finishes:
        for key in finishes:
            paint_tex=texture('T_SC_'+key,u.TextureCompressionSettings.TC_BC7)
            paint_tex.set_editor_property('srgb',True)
            paint_tex.set_editor_property('compression_no_alpha',False)
            paint_tex.set_editor_property('virtual_texture_streaming',False)
            if key=='Wool':
                paint_tex.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_SHARPEN2)
            save(paint_tex)
            grain_tex=texture('T_SC_'+key+'_N',u.TextureCompressionSettings.TC_NORMALMAP)
            if key=='Wool':
                grain_tex.set_editor_property('srgb',False)
                grain_tex.set_editor_property('virtual_texture_streaming',False)
                save(grain_tex)
            mat=start('M_SC_'+key)
            mat.set_editor_property('used_with_instanced_static_meshes',True)
            mat.set_editor_property('used_with_nanite',True)
            if key=='Wool':mat.set_editor_property('two_sided',True)
            if key=='Brine':
                # Keep translucent water in a dedicated non-Nanite mesh.
                # At grazing angles, reflect more of the skyline.
                mat.set_editor_property('used_with_nanite',False)
                mat.set_editor_property('two_sided',True)
                mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
                mat.set_editor_property('translucency_lighting_mode',u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
                fresnel=node(u.MaterialExpressionFresnel,-830,420,exponent=3.,base_reflect_fraction=.42)
                prop(fresnel,u.MaterialProperty.MP_OPACITY)
            pigment=node(u.MaterialExpressionTextureSample,-550,-220,texture=paint_tex,
                         sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
            prop(pigment,u.MaterialProperty.MP_BASE_COLOR)
            assert ed.connect_material_property(pigment,'A',u.MaterialProperty.MP_ROUGHNESS)
            surface=node(u.MaterialExpressionTextureSample,-550,170,texture=grain_tex,
                         sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            if key=='Brine':
                for sample,vx,vy in ((pigment,.011,-.007),(surface,-.026,.009)):
                    pan=node(u.MaterialExpressionPanner,-1100,170,speed_x=vx,speed_y=vy)
                    assert ed.connect_material_expressions(pan,'',sample,'UVs')
            prop(surface,u.MaterialProperty.MP_NORMAL)
            if key in ('Rainstone','Keel','Ceramica','Brine'):
                prop(node(u.MaterialExpressionConstant,-275,470,r={'Rainstone':.09,'Keel':.57,'Ceramica':.26,'Brine':.37}[key]),
                     u.MaterialProperty.MP_METALLIC)
            finish()
            materials[key]=mat
    if 'SM_SC_FortSteam' in data:
        mist=texture('T_SC_Vapour',u.TextureCompressionSettings.TC_MASKS)
        mat=start('M_SC_Vapour')
        mat.set_editor_property('two_sided',True)
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
        args={'Clouds':node(u.MaterialExpressionTextureObject,-910,0,texture=mist,
                           sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS),
              'Coords':node(u.MaterialExpressionTextureCoordinate,-910,270),
              'ClockSec':node(u.MaterialExpressionTime,-910,490)}
        pins=[]
        for key in args:
            pin=u.CustomInput()
            pin.set_editor_property('input_name',key)
            pins.append(pin)
        code="""
        float phase = floor(Coords.x)*0.237;
        float2 st = float2(frac(Coords.x), Coords.y);
        float t = ClockSec*0.115 + phase;
        float broad = Texture2DSample(Clouds, CloudsSampler, st + float2(phase, t)).r;
        float fine = Texture2DSample(Clouds, CloudsSampler, st*1.73 + float2(-t*.28,t*1.47)).r;
        st.x += (broad - .5)*.29*(1-st.y);
        float edge = saturate(min(st.x, 1-st.x)*12);
        float envelope = Texture2DSample(Clouds, CloudsSampler, st).g*edge;
        return envelope * smoothstep(.14,.83,broad*.63+fine*.37)*.50;
        """
        wisps=node(u.MaterialExpressionCustom,-630,0,inputs=pins,code=code,
                   output_type=u.CustomMaterialOutputType.CMOT_FLOAT1)
        for key,source in args.items():assert ed.connect_material_expressions(source,'',wisps,key)
        prop(wisps,u.MaterialProperty.MP_OPACITY)
        prop(node(u.MaterialExpressionConstant3Vector,-490,-200,constant=u.LinearColor(.49,.65,.82,1)),
             u.MaterialProperty.MP_EMISSIVE_COLOR)
        finish()
        materials['Vapour']=mat
    if 'SM_SC_LooseJug' in data:
        for key in ('Faience','Peel'):
            # Packed sRGB pigment and linear roughness in alpha.
            tex=ingest(root/('T_SC_'+key+'.png'),art)
            tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_BC7)
            tex.set_editor_property('srgb',True)
            tex.set_editor_property('compression_no_alpha',False)
            tex.set_editor_property('virtual_texture_streaming',False)
            save(tex)
            mat=start('M_SC_'+key)
            mat.set_editor_property('used_with_instanced_static_meshes',True)
            pigment=node(u.MaterialExpressionTextureSample,-490,-200,texture=tex,
                         sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
            prop(pigment,u.MaterialProperty.MP_BASE_COLOR)
            assert ed.connect_material_property(pigment,'A',u.MaterialProperty.MP_ROUGHNESS)
            finish()
            materials[key]=mat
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
    if key.startswith('SM_SC_Loose'):
        for slot in slots:
            parent=slot.get_editor_property('material_interface')
            while isinstance(parent,u.MaterialInstance):
                parent=parent.get_editor_property('parent')
            assert parent.get_editor_property('used_with_instanced_static_meshes'),(key,parent)
    names=[str(s.get_editor_property('material_slot_name')) for s in slots]
    assert set(names)==set(keys),(key,names)
    if key in ('SM_SC_2Fort','SM_SC_FacingWorlds'):
        assert {'Keel','Ceramica'}.issubset(names)
        for layer in ('Keel','Ceramica','Rainstone'):
            for suffix in ('','_N'):
                tex=lib.load_asset(art+'/T_SC_'+layer+suffix)
                assert tex.blueprint_get_size_x()==2048 and tex.get_editor_property('srgb')==(suffix=='')
    if key in ('SM_SC_Riad','SM_SC_DustII','SM_SC_LooseRoll'):
        wool=slots[names.index('Wool')].get_editor_property('material_interface')
        assert wool.get_name()=='M_SC_Wool' and wool.get_editor_property('two_sided')
        assert wool.get_editor_property('used_with_nanite')
        for suffix in ('','_N'):
            source=lib.load_asset(art+'/T_SC_Wool'+suffix)
            assert source.blueprint_get_size_x()==4096 and source.blueprint_get_size_y()==4096
            assert source.get_editor_property('srgb')==(suffix=='')
    assert all(s.get_editor_property('material_interface').get_path_name().startswith(art+'/') for s in slots),key
    assert bool(mesh.get_editor_property('nanite_settings').enabled)==is_nanite_mesh(key),key
    if key in CLASSIC_SHELLS:
        fallback=mesh.get_editor_property('nanite_settings')
        assert fallback.get_editor_property('target_minimum_residency_in_kb')==NANITE_RESIDENCY_KB,key
        assert fallback.fallback_target==u.NaniteFallbackTarget.RELATIVE_ERROR,key
        assert fallback.fallback_relative_error==0.,key
    b=mesh.get_bounding_box()
    bounds[key]=[*b.min.to_tuple(),*b.max.to_tuple()]
    if key=='SM_SC_Launch':
        box=mesh.get_bounding_box()
        assert abs(box.max.x-100)<1 and abs(box.max.y-100)<1 and 4<box.max.z<8,str(box)
run_wall_seams_audit(data)
(root/'imported.json').write_text(json.dumps(bounds,indent=2))
u.log('ATELIER Skyline ready')
