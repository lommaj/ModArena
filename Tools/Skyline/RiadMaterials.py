"""Compile CC0 scans into material instances for the Cistern district.
Run through Ingest.py. MA_RIAD_ONLY builds just the reusable materials."""
def riad_materials():
    settings=json.loads(Path(__file__).with_name('Riad.json').read_text())
    def texture_map(label,channel):
        stem='T_Riad_'+label+'_'+channel
        tex=ingest(root/'Surfaces'/(stem+'.jpg'),art)
        if channel!='Diffuse':
            tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if channel=='nor_dx' else u.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property('srgb',False)
        tex.set_editor_property('virtual_texture_streaming',False)
        return save(tex)
    def sample(tex,key,kind,y):
        return node(u.MaterialExpressionTextureSampleParameter2D,-1000,y,
            parameter_name=key,texture=tex,sampler_type=kind)
    def param(key,x,y,val):
        return node(u.MaterialExpressionVectorParameter,x,y,parameter_name=key,default_value=u.LinearColor(*val))
    profiles=json.loads(Path(__file__).with_name('Relief.json').read_text())
    assert profiles.keys()==settings.keys()
    scans={label:[texture_map(label,c) for c in ('Diffuse','nor_dx','arm','Displacement')] for label in settings}
    def wire(src,dst,pin='',channel=''):
        assert ed.connect_material_expressions(src,channel,dst,pin),pin
    def custom(args,code,kind,x,y):
        pins=[]
        for key in args:
            pin=u.CustomInput()
            pin.set_editor_property('input_name',key)
            pins.append(pin)
        graph=node(u.MaterialExpressionCustom,x,y,inputs=pins,code=code,output_type=kind)
        for k,v in args.items():wire(v,graph,k)
        return graph
    global mat
    mat=start('M_Riad')
    mat.set_editor_property('used_with_instanced_static_meshes',True)
    mat.set_editor_property('used_with_nanite',True)
    types=u.MaterialSamplerType
    pigment,normal,masks,height=scans['Ashlar']
    outtype=u.CustomMaterialOutputType
    eye=node(u.MaterialExpressionTransform,-2280,80,
        transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
        transform_type=u.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
    wire(node(u.MaterialExpressionCameraVectorWS,-2520,80),eye)
    profile=param('Relief',-2280,390,(.01,.5,1.,1.))
    uv=node(u.MaterialExpressionTextureCoordinate,-2280,-240)
    field=node(u.MaterialExpressionTextureObjectParameter,-2300,-550,
               parameter_name='Height',texture=height,sampler_type=types.SAMPLERTYPE_MASKS)
    offset=custom(dict(TexUV=uv,EyeTS=eye,HeightField=field,Profile=profile),
                  Path(__file__).with_name('Relief.ush').read_text(),outtype.CMOT_FLOAT2,-1630,-230)
    base=sample(pigment,'Albedo',types.SAMPLERTYPE_COLOR,-540)
    bump=sample(normal,'Normal',types.SAMPLERTYPE_NORMAL,460)
    packed=sample(masks,'ARM',types.SAMPLERTYPE_MASKS,100)
    for tex in (base,bump,packed):wire(offset,tex,'UVs')
    # Add small-scale worn plaster grain to the scanned normals. Fine and
    # structural frequencies share tangent space and fade with their own mips.
    detail=node(u.MaterialExpressionTextureSample,-970,845,texture=scans['Calcine'][1],
                sampler_type=types.SAMPLERTYPE_NORMAL)
    wire(node(u.MaterialExpressionTextureCoordinate,-1490,880,u_tiling=5.7,v_tiling=5.7),detail,'UVs')
    combined=custom(dict(MacroN=bump,GrainN=detail,Profile=profile),
        'return normalize(float3(MacroN.xy*Profile.z+GrainN.xy*.54,max(.22,MacroN.z)));',
        outtype.CMOT_FLOAT3,-315,640)
    tint=param('Dye',-840,-260,(1,1,1,1))
    survey=ingest(root/'T_Riad_Street.tga',art)
    survey.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_BC7)
    survey.set_editor_property('srgb',False)
    survey.set_editor_property('virtual_texture_streaming',False)
    survey.set_editor_property('never_stream',True)
    save(survey)
    marks=texture('T_SC_Carriage',u.TextureCompressionSettings.TC_BC7)
    marks.set_editor_property('compression_no_alpha',False)
    marks.set_editor_property('srgb',True)
    marks.set_editor_property('virtual_texture_streaming',False)
    save(marks)
    args=dict(Pigment=(base,''),Occlusion=(packed,'R'),Dye=(tint,''),
              Tracks=(node(u.MaterialExpressionTextureObject,-780,515,texture=marks),''),
              Position=(node(u.MaterialExpressionWorldPosition,-780,-90),''),
              StreetMap=(node(u.MaterialExpressionTextureObject,-780,180,texture=survey,
                              sampler_type=types.SAMPLERTYPE_LINEAR_COLOR),''),
              StoneFace=(node(u.MaterialExpressionTextureObject,-780,340,texture=pigment),''),
              FinishKind=(node(u.MaterialExpressionScalarParameter,-780,600,parameter_name='FinishKind',default_value=0.),''))
    pins=[]
    for k in args:
        i=u.CustomInput()
        i.set_editor_property('input_name',k)
        pins.append(i)
    shade=node(u.MaterialExpressionCustom,-310,-320,inputs=pins,
        code=Path(__file__).with_name('Wash.ush').read_text(),
        output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    for k,(n,socket) in args.items():assert ed.connect_material_expressions(n,socket,shade,k)
    prop(shade,u.MaterialProperty.MP_BASE_COLOR)
    prop(combined,u.MaterialProperty.MP_NORMAL)
    for name,channel in [('MP_ROUGHNESS','G'),('MP_AMBIENT_OCCLUSION','R')]:
        assert ed.connect_material_property(packed,channel,getattr(u.MaterialProperty,name))
    finish()
    for label,(_,_,rgb) in settings.items():
        mi=tools.create_asset('MI_Riad_'+label,art,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
        ed.set_material_instance_parent(mi,mat)
        depth,mid,strength=profiles[label]
        assert ed.set_material_instance_vector_parameter_value(mi,'Relief',u.LinearColor(depth/settings[label][1],mid,strength,1))
        for k,tex in zip(('Albedo','Normal','ARM','Height'),scans[label]):
            assert ed.set_material_instance_texture_parameter_value(mi,k,tex)
        assert ed.set_material_instance_vector_parameter_value(mi,'Dye',u.LinearColor(*rgb,1))
        kind={'Cobbles':1,'Pavers':1,'Calcine':2,'Terra':2,'Indigo':2,'Rosewash':2,'Planks':3}.get(label,0)
        assert ed.set_material_instance_scalar_parameter_value(mi,'FinishKind',float(kind))
        save(mi)
    # A bounded participating medium. Sun shadows from the real roof determine
    # which cells scatter light. No additive sheets or baked-in shafts.
    mat=start('M_Riad_Dust')
    mat.set_editor_property('material_domain',u.MaterialDomain.MD_VOLUME)
    mat.set_editor_property('blend_mode',u.BlendMode.BLEND_ADDITIVE)
    color=node(u.MaterialExpressionConstant3Vector,-340,-220,constant=u.LinearColor(.96,.85,.68,1))
    prop(color,u.MaterialProperty.MP_BASE_COLOR)
    density=custom(dict(P=node(u.MaterialExpressionWorldPosition,-910,120),
                        Center=node(u.MaterialExpressionObjectPositionWS,-910,400)),
        """float3 p=P.xyz-Center.xyz;
        float3 w=1.-smoothstep(float3(252.,575.,127.),float3(432.,793.,263.),abs(p));
        float airborne=smoothstep(-256.,-80.,p.z);
        float swirl=.91+.09*sin(.018*p.y+.014*p.x+sin(.027*p.z));
        return .018*w.x*w.y*w.z*airborne*swirl;""",outtype.CMOT_FLOAT1,-310,120)
    prop(density,u.MaterialProperty.MP_SUBSURFACE_COLOR)
    finish()
    u.log('ATELIER Riad materials ready')
