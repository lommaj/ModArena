"""Author the animated blast sheets and the surface-only Comet scorch in UE."""
import unreal as ue

lib = ue.MaterialEditingLibrary
folder = "/Game/Effects/VFX"
noise = """
struct Plume {
    float hash(float2 p) {
        float3 h=frac(p.xyx*float3(.1031,.1030,.0973));
        h+=dot(h,h.yzx+33.33);
        return frac((h.x+h.y)*h.z);
    }
    float value(float2 p) {
        float2 k=floor(p), f=frac(p);
        f=f*f*(3.-2.*f);
        return lerp(lerp(hash(k),hash(k+float2(1,0)),f.x),
                    lerp(hash(k+float2(0,1)),hash(k+1.),f.x),f.y);
    }
    float billow(float2 p) {
        float a=value(p);
        float b=value(p*2.17+a*1.3);
        float c=value(p*4.9+b);
        return .48*a+.29*b+.16*c+.07*value(p*11.+c);
    }
};
Plume cloud;
float2 p=uv*2.-1.;
float r=length(p);
float2 dir=p/max(.001,r);
float bound=1.-smoothstep(.84,1.,r);
"""
fire = """
float2 q=p*(3.8-age*1.8)+float2(seed,age*1.6);
float n=cloud.billow(q+dir*(.6-age));
float detail=cloud.billow(q*2.4+float2(n,seed));
float dist=r+.75*(n-.5)+.21*(detail-.5);
float life=1.-smoothstep(.48,1.,age);
float alpha=(1.-smoothstep(.48,.83,dist+age*age*.29))*bound*life;
float heat=saturate(1.16-.86*dist-.80*age+.47*(detail-.5));
float3 c=lerp(float3(.062,.019,.012),float3(1.8,.095,.005),smoothstep(.12,.53,heat));
c=lerp(c,float3(4.6,1.1,.038),smoothstep(.51,.82,heat));
c=lerp(c,float3(8.,5.5,1.8),smoothstep(.78,1.,heat));
return float4(c*gain,alpha);
"""
plasma = """
float n=cloud.value(dir*7.+seed+age*2.);
float jitter=.04*(n-.5)+.017*(cloud.value(p*46.)-.5);
float d=abs(r-(.21+.54*sqrt(age))+jitter);
float rim=1.-smoothstep(.008,.055,d);
float body=exp(-r*r*(6.+age*16.));
float stream=pow(saturate(cloud.value(dir*13.+seed)),6.)*(1.-smoothstep(.38,.94,r));
float energy=body+rim*.84+stream*3.;
float3 c=lerp(float3(.016,.65,4.),float3(.27,3.,6.),rim);
c=lerp(c,float3(6.,9.,10.),smoothstep(.36,.95,body));
return float4(c*gain,bound*saturate(energy)*(1.-age*age));
"""
char = """
float n=cloud.billow(p*5.+seed);
float rays=cloud.billow(dir*10.+seed);
float d=r+.56*(n-.5)+.47*(rays-.5);
float grain=cloud.value(p*97.);
float density=(1.-smoothstep(.17,.69,d))*(.5+.46*grain);
float rim=smoothstep(.16,.34,d);
return float4(lerp(float3(.009,.006,.004),float3(.083,.037,.014),rim),density*bound*(1.-age));
"""


def build(name, body, decal=False):
    path = folder + "/" + name
    mat = ue.load_asset(path) if ue.EditorAssetLibrary.does_asset_exist(path) else None
    if not mat:
        mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    if not mat:
        raise RuntimeError(path)
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
    if decal:
        mat.set_editor_property("material_domain", ue.MaterialDomain.MD_DEFERRED_DECAL)
    else:
        mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
        mat.set_editor_property("two_sided", True)

    def node(cls, x, y, **props):
        item = lib.create_material_expression(mat, cls, x, y)
        for key, value in props.items():
            item.set_editor_property(key, value)
        return item

    pins = []
    sources = {"uv": node(ue.MaterialExpressionTextureCoordinate, -950, -300)}
    for i, key in enumerate(["Seed", "Age"] if decal else ["Seed", "Age", "Gain"]):
        sources[key.lower()] = node(ue.MaterialExpressionScalarParameter, -950, -100+i*175,
                                    parameter_name=key, default_value=1. if key=="Gain" else 0.)
    for label in sources:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", label)
        pins.append(pin)
    expr = node(ue.MaterialExpressionCustom, -620, -90, code=noise+body, inputs=pins,
                output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4)
    for label, src in sources.items():
        assert lib.connect_material_expressions(src, "", expr, label)
    rgb = node(ue.MaterialExpressionComponentMask, -350, -90, r=True, g=True, b=True, a=False)
    alpha = node(ue.MaterialExpressionComponentMask, -350, 90, r=False, g=False, b=False, a=True)
    for part in (rgb,alpha):
        assert lib.connect_material_expressions(expr,"",part,"")
    target = ue.MaterialProperty.MP_BASE_COLOR if decal else ue.MaterialProperty.MP_EMISSIVE_COLOR
    assert lib.connect_material_property(rgb,"",target)
    assert lib.connect_material_property(alpha,"",ue.MaterialProperty.MP_OPACITY)
    lib.recompile_material(mat)
    assert ue.EditorAssetLibrary.save_loaded_asset(mat)
    ue.log("Built impact material " + name)


build("M_FireBloom", fire)
build("M_IonBloom", plasma)
build("M_CometScorch", char, True)
