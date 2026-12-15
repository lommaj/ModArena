import unreal as u
asset=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
path='/Game/Foundry'
if not asset.does_asset_exist(path+'/SM_Panel'):
    mesh=u.DynamicMesh()
    u.GeometryScript_Primitives.append_box(mesh,u.GeometryScriptPrimitiveOptions(),u.Transform(),100,100,100,origin=u.GeometryScriptPrimitiveOriginMode.CENTER)
    opt=u.GeometryScriptMeshBevelOptions()
    opt.set_editor_property('bevel_distance',1.8)
    opt.set_editor_property('subdivisions',4)
    u.GeometryScript_MeshModeling.apply_mesh_polygroup_bevel(mesh,opt)
    settings=u.GeometryScriptCreateNewStaticMeshAssetOptions()
    settings.set_editor_property('enable_nanite',True)
    settings.set_editor_property('collision_mode',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    sm,result=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh,path+'/SM_Panel',settings)
    nanite=sm.get_editor_property('nanite_settings')
    nanite.set_editor_property('enabled',True)
    sm.set_editor_property('nanite_settings',nanite)
    asset.save_loaded_asset(sm,False)
    u.log('PROBE built '+str(result))
if not asset.does_asset_exist(path+'/M_Alloy'):
    mat=tools.create_asset('M_Alloy',path,u.Material,u.MaterialFactoryNew())
    lib=u.MaterialEditingLibrary
    def node(t,x,y,**props):
        n=lib.create_material_expression(mat,t,x,y)
        for k,v in props.items(): n.set_editor_property(k,v)
        return n
    def prop(n,key):
        assert lib.connect_material_property(n,'',getattr(u.MaterialProperty,'MP_'+key))
    def bind(src,dest,key):
        assert lib.connect_material_expressions(src,'',dest,key)
    color=node(u.MaterialExpressionVectorParameter,-800,0,parameter_name='Tint',default_value=u.LinearColor(.25,.3,.35,1))
    glow=node(u.MaterialExpressionScalarParameter,-650,350,parameter_name='Glow',default_value=0)
    pos=node(u.MaterialExpressionWorldPosition,-1000,-340)
    inp=u.CustomInput()
    inp.set_editor_property('input_name','P')
    grain=node(u.MaterialExpressionCustom,-650,-320,inputs=[inp],output_type=u.CustomMaterialOutputType.CMOT_FLOAT1,code="""float3 p = floor(P*2.0);
float3 q = frac(p * float3(0.1031,0.1030,0.0973));
q += dot(q,q.yzx+33.33);
float n=frac((q.x+q.y)*q.z);
float ridge = 0.04 * sin(P.z*5.6 + sin(P.x*0.4));
return 0.74+0.32*n+ridge;""")
    bind(pos,grain,'P')
    tint=node(u.MaterialExpressionMultiply,-340,-120)
    bind(color,tint,'A')
    bind(grain,tint,'B')
    prop(tint,'BASE_COLOR')
    emit=node(u.MaterialExpressionMultiply,-300,300)
    bind(color,emit,'A')
    bind(glow,emit,'B')
    prop(emit,'EMISSIVE_COLOR')
    prop(node(u.MaterialExpressionScalarParameter,-320,50,parameter_name='Metal',default_value=.42),'METALLIC')
    prop(node(u.MaterialExpressionScalarParameter,-320,160,parameter_name='Rough',default_value=.38),'ROUGHNESS')
    asset.save_loaded_asset(mat,False)
    u.log('PROBE alloy saved')


alloy=asset.load_asset(path+'/M_Alloy')
if not alloy.get_editor_property('used_with_nanite'):
    alloy.set_editor_property('used_with_nanite',True)
    asset.save_loaded_asset(alloy,False)
u.log('PROBE Nanite material '+str(alloy.get_editor_property('used_with_nanite')))


if not alloy.get_editor_property('used_with_instanced_static_meshes'):
    alloy.set_editor_property('used_with_instanced_static_meshes',True)
    asset.save_loaded_asset(alloy,False)
