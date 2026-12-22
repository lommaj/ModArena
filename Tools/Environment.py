"""Create the shared scan materials and eroded Nanite geometry in the UE editor."""
import unreal as u
import os, math, random
from math import sin,cos
asset=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
path='/Game/Environment/Common'
src=os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()), 'Tools', 'SurfaceSources')
soil_only=os.environ.get('MODARENA_SOIL_ONLY')=='1'
scales={'soil':200} if soil_only else {'concrete':200,'rust':200,'rock':270,'gravel':246,'corrugated':180,'soil':200}
def load_maps():
    tasks=[]
    for kind in scales:
        for channel in ['color','normal','rough']:
            name=kind+'_'+channel
            if asset.does_asset_exist(path+'/'+name): continue
            t=u.AssetImportTask()
            t.filename=os.path.join(src,name+'.jpg')
            t.destination_path=path
            t.automated=True
            t.save=True
            tasks.append(t)
    if tasks: tools.import_asset_tasks(tasks)
    for kind in scales:
        for channel in ['color','normal','rough']:
            tex=asset.load_asset(path+'/'+kind+'_'+channel)
            assert tex, kind+' '+channel
            tex.set_editor_property('compression_settings',{'normal':u.TextureCompressionSettings.TC_NORMALMAP,'rough':u.TextureCompressionSettings.TC_MASKS,'color':u.TextureCompressionSettings.TC_DEFAULT}[channel])
            tex.set_editor_property('srgb',channel=='color')
            if channel=='normal': tex.set_editor_property('flip_green_channel',False)
            asset.save_loaded_asset(tex)
    u.log('PROBE imported textures')

def rock(index):
    name=path+'/SM_Crag'+str(index)
    if asset.does_asset_exist(name): return
    mesh=u.DynamicMesh()
    u.GeometryScript_Primitives.append_sphere_box(mesh,u.GeometryScriptPrimitiveOptions(),u.Transform(),50,54,54,54)
    rng=random.Random(45+index)
    planes=[]
    for i in range(13):
        a,b=rng.uniform(0,6.28),rng.uniform(-1.5,1.5)
        planes.append((cos(a)*cos(b),sin(a)*cos(b),sin(b),rng.uniform(.62,.92)))
    count=mesh.get_vertex_count()
    positions=[]
    for i in range(count):
        p,_=mesh.get_vertex_position(i)
        x,y,z=p.x/50,p.y/50,p.z/50
        d=max(abs(x)*1.08, abs(y)*1.1, abs(z)*1.06, max((x*a+y*b+z*c)/k for a,b,c,k in planes))
        r=1/max(.85,d)
        t=z+.21*x+.08*sin(x*6+y*3)
        r+=.047*sin(7*x+index)*cos(y*7+t*2)+.026*sin(15*y+4*x)*cos(t*18)+.02*sin(t*36+sin(x*8))+.006*sin(58*y+34*z)*cos(x*42)
        positions.append((x*r,y*r,z*r))
    lo=[min(p[i] for p in positions) for i in range(3)]
    hi=[max(p[i] for p in positions) for i in range(3)]
    for i,p in enumerate(positions):
        pos=u.Vector(*[100*(p[j]-lo[j])/(hi[j]-lo[j])-50 for j in range(3)])
        mesh.set_vertex_position(i,pos,i+1<count)
    mesh.set_per_vertex_normals()
    options=u.GeometryScriptCreateNewStaticMeshAssetOptions()
    options.set_editor_property('enable_nanite',True)
    options.set_editor_property('enable_collision',False)
    sm,result=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh,name,options)
    settings=sm.get_editor_property('nanite_settings')
    settings.set_editor_property('enabled',True)
    sm.set_editor_property('nanite_settings',settings)
    asset.save_loaded_asset(sm,False)
    u.log('PROBE created '+name+' '+str(count))

def build_material():
    lib=u.MaterialEditingLibrary
    name=path+'/M_Scan'
    existing=asset.does_asset_exist(name)
    mat=asset.load_asset(name) if existing else tools.create_asset('M_Scan',path,u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('used_with_nanite',True)
    # Cook the instanced permutation for Spillway's rock material.
    mat.set_editor_property('used_with_instanced_static_meshes',True)
    mat.set_editor_property('tangent_space_normal',False)
    def node(t,x,y,**props):
        n=lib.create_material_expression(mat,t,x,y)
        for k,v in props.items(): n.set_editor_property(k,v)
        return n
    def prop(n,key):
        assert lib.connect_material_property(n,'',getattr(u.MaterialProperty,'MP_'+key))
    def custom(code,inputs,channel,y):
        args=[]
        for key in inputs:
            a=u.CustomInput()
            a.set_editor_property('input_name',key)
            args.append(a)
        c=node(u.MaterialExpressionCustom,-430,y,inputs=args,output_type=getattr(u.CustomMaterialOutputType,channel),code=code)
        for k,v in inputs.items(): assert lib.connect_material_expressions(v,'',c,k)
        return c
    def texture(label,channel,sampler,y):
        return node(u.MaterialExpressionTextureObjectParameter,-1120,y,parameter_name=label,texture=asset.load_asset(path+'/concrete_'+channel),sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+sampler))
    shared="""float3 n=normalize(Parameters.TangentToWorld[2]);
float3 b=pow(abs(n),6.0);
b/=max(0.001,b.x+b.y+b.z);
float3 p=P/max(20.0,S);
float2 u0=float2(p.y,-p.z);
float2 u1=float2(p.x,-p.z);
float2 u2=float2(p.x,-p.y);
float3 x=Texture2DSample(T,TSampler,u0).rgb;
float3 y=Texture2DSample(T,TSampler,u1).rgb;
float3 z=Texture2DSample(T,TSampler,u2).rgb;
float3 value=x*b.x+y*b.y+z*b.z;
float2 g=p.xy+float2(p.z*.87,p.z*.42);
float mottled=0;
float level=1.1;
[unroll] for(int octave=0;octave<4;octave++){
    float2 cell=floor(g);
    float2 s=frac(g); s=s*s*(3.-2.*s);
    float4 h=frac(float4(dot(cell,float2(.1931,.277)),dot(cell+float2(1,0),float2(.1931,.277)),dot(cell+float2(0,1),float2(.1931,.277)),dot(cell+float2(1,1),float2(.1931,.277))));
    h=frac(h*(h+33.33)*(h+11.7));
    mottled+=level*(lerp(lerp(h.x,h.y,s.x),lerp(h.z,h.w,s.x),s.y)*2-1);
    g=mul(float2x2(1.93,1.58,-1.58,1.93),g)+1.49;
    level*=.54;
}
"""
    base=shared+"""float dirt=0.78+0.22*smoothstep(0.0,38.0,P.z+8*mottled);
return saturate(value*Tone*(1+0.19*mottled)*dirt*(1-0.32*Wet));"""
    normal=shared+"""float2 a=x.rg*2-1;
float2 d=y.rg*2-1;
float2 e=z.rg*2-1;
float3 slope=b.x*float3(0,a.x,-a.y)+b.y*float3(d.x,0,-d.y)+b.z*float3(e.x,-e.y,0);
return normalize(n+(slope-dot(n,slope)*n)*(1.0-.36*Wet));"""
    gloss=shared+"""return clamp(value.r*(1.0-Wet*smoothstep(-.53,.35,mottled)*.86)-.08*Wet,.095,.96);"""
    if existing:
        for key,code in [('BASE_COLOR',base),('NORMAL',normal),('ROUGHNESS',gloss)]:
            expr=lib.get_material_property_input_node(mat,getattr(u.MaterialProperty,'MP_'+key))
            assert isinstance(expr,u.MaterialExpressionCustom)
            if expr.get_editor_property('code')!=code: expr.set_editor_property('code',code)
        asset.save_loaded_asset(mat,False)
        u.log('PROBE updated scan material')
        build_instances(mat)
        return
    albedo=texture('Albedo','color','COLOR',-480)
    height=texture('SurfaceNormal','normal','NORMAL',-190)
    rough=texture('SurfaceRoughness','rough','MASKS',80)
    tint=node(u.MaterialExpressionVectorParameter,-900,-640,parameter_name='Tint',default_value=u.LinearColor(1,1,1,1))
    pos=node(u.MaterialExpressionWorldPosition,-990,430)
    scale=node(u.MaterialExpressionScalarParameter,-980,580,parameter_name='ScaleCM',default_value=200)
    wet=node(u.MaterialExpressionScalarParameter,-980,720,parameter_name='Wetness',default_value=0)
    args=dict(P=pos,S=scale,Wet=wet)
    prop(custom(base,dict(**args,T=albedo,Tone=tint),'CMOT_FLOAT3',-390),'BASE_COLOR')
    prop(custom(normal,dict(**args,T=height),'CMOT_FLOAT3',-10),'NORMAL')
    prop(custom(gloss,dict(**args,T=rough),'CMOT_FLOAT1',390),'ROUGHNESS')
    prop(node(u.MaterialExpressionScalarParameter,-380,730,parameter_name='Metal',default_value=0),'METALLIC')
    asset.save_loaded_asset(mat,False)
    u.log('PROBE scan material saved')
    build_instances(mat)

def build_instances(mat):
    lib=u.MaterialEditingLibrary
    for kind,scale in scales.items():
        label='MI_'+kind
        if asset.does_asset_exist(path+'/'+label): continue
        inst=tools.create_asset(label,path,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
        lib.set_material_instance_parent(inst,mat)
        for key,channel in [('Albedo','color'),('SurfaceNormal','normal'),('SurfaceRoughness','rough')]:
            lib.set_material_instance_texture_parameter_value(inst,key,asset.load_asset(path+'/'+kind+'_'+channel))
        lib.set_material_instance_scalar_parameter_value(inst,'ScaleCM',scale)
        lib.set_material_instance_scalar_parameter_value(inst,'Metal',.46 if kind in ('rust','corrugated') else 0)
        asset.save_loaded_asset(inst,False)
        u.log('PROBE saved '+label)

if soil_only:
    parent=asset.load_asset(path+'/M_Scan')
    assert parent, 'Import the common material before adding the soil layer'
    load_maps()
    build_instances(parent)
    assert asset.does_asset_exist(path+'/MI_soil')
    u.log('PROBE soil-only import complete')
else:
    alloy=asset.load_asset('/Game/Foundry/M_Alloy')
    if not alloy.get_editor_property('used_with_instanced_static_meshes'):
        alloy.set_editor_property('used_with_instanced_static_meshes',True)
        asset.save_loaded_asset(alloy,False)
    load_maps()
    for index in range(3): rock(index)
    build_material()
