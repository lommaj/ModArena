"""Author the eight roster finishes in /Game/Rigs/Roster.

Run UnrealEditor-Cmd ModArena.uproject -run=pythonscript -EnablePlugins=PythonScriptPlugin
-AllowCommandletRendering -RenderOffscreen -d3d12 -script=<absolute path>.
Reuses the five original texture samples and the existing team tint on each mesh.
"""
import unreal as ue

EDIT = ue.MaterialEditingLibrary
ROUGH = ue.MaterialProperty.MP_ROUGHNESS
METAL = ue.MaterialProperty.MP_METALLIC
COLOR = ue.MaterialProperty.MP_BASE_COLOR
NORMAL = ue.MaterialProperty.MP_NORMAL
AO = ue.MaterialProperty.MP_AMBIENT_OCCLUSION

# Preserve the 1.4 finish curves when rebuilding from the original graphs.
FINISH = {"Q3_Visor": .55, "UT_Commando": .64, "UT_Xan": .58,
          "CS_CT": None, "CS_T": None, "Q3F_Trooper": .60, "Variant_Cryo": .48}
MARK = "Roster finish"


def legacy_coat(mat, name, source, metallic):
    if name not in FINISH:
        return source
    coat = FINISH[name]
    if source.get_editor_property("desc") == MARK:
        return source
    for sample, suffix in ((source, "Roughness"), (metallic, "Metallic")):
        if not isinstance(sample, ue.MaterialExpressionTextureSample) or (
                sample.get_editor_property("texture").get_name() != f"T_SK_{name}_{suffix}"):
            raise RuntimeError(f"Unexpected {suffix} on {name}")

    def wire(node, output, target, pin):
        if not EDIT.connect_material_expressions(node, output, target, pin):
            raise RuntimeError(f"Cannot connect {name} {pin}")

    product = EDIT.create_material_expression(mat, ue.MaterialExpressionMultiply, -520, 780)
    blend = EDIT.create_material_expression(mat, ue.MaterialExpressionLinearInterpolate, -260, 680)
    blend.set_editor_property("desc", MARK)
    wire(source, "R", product, "A")
    if coat is None:
        # R²(2-R) accentuates smoother leather and lenses, retaining matte cloth.
        wire(source, "R", product, "B")
        wire(product, "", blend, "A")
        wire(source, "R", blend, "B")
        wire(source, "R", blend, "Alpha")
    else:
        # A continuous transition protects textile regions and blends at mip boundaries.
        product.set_editor_property("const_b", coat)
        wire(source, "R", blend, "A")
        wire(product, "", blend, "B")
        wire(metallic, "R", blend, "Alpha")
    return blend


# Raw roughness midpoint, extra contrast, dielectric wear, polish, edge lift.
# Midpoints come from the median of the linear source maps on occupied UVs.
# Tactical fabric has little metal coverage. Give its creased weave a faint
# rubbed finish without treating it as polished plate. Xan is mostly alloy.
SURFACES = {
    "Q3_Ranger":    (.74, .62, .12, .23, .43),
    "Q3_Visor":     (.70, .55, .11, .19, .32),
    "UT_Commando":  (.76, .64, .14, .22, .40),
    "UT_Xan":       (.69, .48, .10, .16, .32),
    "CS_CT":        (.84, .52, .36, .23, .39),
    "CS_T":         (.84, .61, .32, .22, .35),
    "Q3F_Trooper":  (.78, .57, .14, .24, .42),
    "Variant_Cryo": (.66, .45, .09, .15, .28),
}
WEAR = "Roster edge wear"


def shader(profile):
    midpoint, contrast, fabric, polish, lift = profile
    # Use tangent-space slope as a bevel/detail proxy. Cavity rejects sheltered
    # slopes. At distance the source normal mips naturally attenuate fine wear.
    # Keep both outputs together to reuse the mask and all five original fetches.
    return f"""
float bevel = saturate((1.0 - detailZ) * 11.0);
float exposure = saturate(1.75 * cavityR - 0.66);
float wear = bevel * exposure * saturate({fabric} + 1.55 * alloyR);
float recess = 1.0 - cavityR;
float gain = 1.0 + {lift} * wear - 0.15 * recess;
float response = coatR + (rawR - {midpoint}) * {contrast};
response += 0.16 * recess - {polish} * wear;
return float4(saturate(tintedRGB * gain), clamp(response, 0.16, 0.95));
"""


def upstream(mat, roots):
    pending = list(roots)
    seen = set()
    while pending:
        node = pending.pop()
        if node and node not in seen:
            seen.add(node)
            pending.extend(EDIT.get_inputs_for_material_expression(mat, node))
    return seen


def finish(name, profile):
    mat = ue.load_asset("/Game/Rigs/Roster/M_SK_" + name)
    color, coat, metal, normal, ao = [
        EDIT.get_material_property_input_node(mat, prop)
        for prop in (COLOR, ROUGH, METAL, NORMAL, AO)
    ]
    graph = upstream(mat, (color, coat, metal, normal, ao))
    textures = [node for node in graph if isinstance(node, ue.MaterialExpressionTextureSample)]
    if len(textures) != 5:
        raise RuntimeError(f"Expected five existing texture samples on {name}")

    def sample(key):
        wanted = f"T_SK_{name}_{key}"
        return next(node for node in textures if node.get_editor_property("texture").get_name() == wanted)

    raw = sample("Roughness")
    cavity = sample("Cavity")
    if normal != sample("Normal") or metal != sample("Metallic"):
        raise RuntimeError(f"Unexpected normal or metal graph on {name}")

    def create(cls, **props):
        node = EDIT.create_material_expression(mat, cls, -220, 120)
        for key, value in props.items():
            node.set_editor_property(key, value)
        return node

    code = shader(profile)
    existing = [node for node in graph if isinstance(node, ue.MaterialExpressionCustom)
                and node.get_editor_property("description") == WEAR]
    if existing:
        # Re-running after a tuning change must never stack the finish.
        if len(existing) != 1 or any(existing[0] not in upstream(mat, (pin,)) for pin in (color, coat)):
            raise RuntimeError(f"Partial finish on {name}")
        if existing[0].get_editor_property("code") == code:
            ue.log(f"Roster wear unchanged {name}")
            return
        existing[0].set_editor_property("code", code)
    else:
        coat = legacy_coat(mat, name, coat, metal)
        inputs = {
            "tintedRGB": (color, ""),
            "coatR": (coat, "R" if coat == raw else ""),
            "rawR": (raw, "R"),
            "alloyR": (metal, "R"),
            "detailZ": (normal, "B"),
            "cavityR": (cavity, "R"),
        }
        pins = []
        for label in inputs:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", label)
            pins.append(pin)
        effect = create(ue.MaterialExpressionCustom, inputs=pins, code=code,
                        description=WEAR, output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4)
        for label, (source, channel) in inputs.items():
            if not EDIT.connect_material_expressions(source, channel, effect, label):
                raise RuntimeError(f"Missing wear input {label} on {name}")
        for prop in (COLOR, ROUGH):
            rgb = prop == COLOR
            mask = create(ue.MaterialExpressionComponentMask, r=rgb, g=rgb, b=rgb, a=not rgb)
            if (not EDIT.connect_material_expressions(effect, "", mask, "")
                    or not EDIT.connect_material_property(mask, "", prop)):
                raise RuntimeError(f"Could not connect {prop} on {name}")
        EDIT.layout_material_expressions(mat)

    EDIT.recompile_material(mat)
    if not ue.EditorAssetLibrary.save_loaded_asset(mat, False):
        raise RuntimeError(f"Could not save {name}")
    ue.log(f"Roster wear saved {name}")


for rig, settings in SURFACES.items():
    finish(rig, settings)
