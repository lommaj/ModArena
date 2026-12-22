"""Build the two unlit projectile materials in Unreal Editor with PythonScriptPlugin."""
import unreal as ue

lib = ue.MaterialEditingLibrary
folder = "/Game/Effects/VFX"

# Domain-warped value noise with a soft, irregular boundary. Use UVs so the
# volume travels with the puff instead of sliding through world-space noise.
vapor = """
struct CloudNoise {
    float hash(float2 p) {
        float3 v = frac(p.xyx * float3(.1031, .1030, .0973));
        v += dot(v, v.yzx + 33.33);
        return frac((v.x + v.y) * v.z);
    }
    float sampleAt(float2 p) {
        float2 k = floor(p);
        float2 f = frac(p);
        f = f*f*(3.-2.*f);
        return lerp(lerp(hash(k), hash(k+float2(1,0)), f.x),
                    lerp(hash(k+float2(0,1)), hash(k+1.), f.x), f.y);
    }
};
CloudNoise cloud;
float2 p = uv * 2. - 1.;
float2 q = p * 3. + float2(seed, age*.8);
float n = cloud.sampleAt(q);
n = .53*n + .31*cloud.sampleAt(q*2.3+n) + .16*cloud.sampleAt(q*5.1-n);
float edge = 1.-smoothstep(.12,.98,length(p)+.46*(n-.5));
return saturate((n-.18)*1.6)*edge;
"""


def build(name, smoke):
    path = folder + "/" + name
    mat = ue.load_asset(path) if ue.EditorAssetLibrary.does_asset_exist(path) else None
    if not mat:
        mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    if not mat:
        raise RuntimeError(path)
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    def node(cls, x, y, **props):
        item = lib.create_material_expression(mat, cls, x, y)
        for key, value in props.items():
            item.set_editor_property(key, value)
        return item

    def scalar(label, value, y):
        return node(ue.MaterialExpressionScalarParameter, -880, y,
                    parameter_name=label, default_value=value)

    def multiply(a, b, y):
        out = node(ue.MaterialExpressionMultiply, -350, y)
        assert lib.connect_material_expressions(a, "", out, "A")
        assert lib.connect_material_expressions(b, "", out, "B")
        return out

    color = node(ue.MaterialExpressionVectorParameter, -880, -500,
                 parameter_name="Tint", default_value=ue.LinearColor(.32, .36, .42, 1))
    light = multiply(color, scalar("Glow", 1., -270), -340)
    if smoke:
        inputs = {"uv": node(ue.MaterialExpressionTextureCoordinate, -880, 0),
                  "seed": scalar("Seed", 0., 180), "age": scalar("Age", 0., 350)}
        pins = []
        for label in inputs:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", label)
            pins.append(pin)
        density = node(ue.MaterialExpressionCustom, -600, 60, code=vapor, inputs=pins,
                       output_type=ue.CustomMaterialOutputType.CMOT_FLOAT1)
        for label, src in inputs.items():
            assert lib.connect_material_expressions(src, "", density, label)
    else:
        density = node(ue.MaterialExpressionFresnel, -600, 40,
                       exponent=1.7, base_reflect_fraction=0.34)
    opacity = multiply(density, scalar("OpacityScale", .7, 540), 100)
    assert lib.connect_material_property(light, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(opacity, "", ue.MaterialProperty.MP_OPACITY)
    lib.recompile_material(mat)
    assert ue.EditorAssetLibrary.save_loaded_asset(mat)
    ue.log("Built projectile material " + path)


build("M_ProjectileVapor", True)
build("M_PlasmaShell", False)
