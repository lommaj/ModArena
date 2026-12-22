"""Refine the response of authored roster roughness maps without extra samplers.

Run with UnrealEditor-Cmd, -run=pythonscript, -EnablePlugins=PythonScriptPlugin,
-AllowCommandletRendering -RenderOffscreen -d3d12
and -script=<absolute path>. Writes the seven M_SK materials in /Game/Rigs/Roster.
"""
import unreal as ue

EDIT = ue.MaterialEditingLibrary
ROUGH = ue.MaterialProperty.MP_ROUGHNESS
METAL = ue.MaterialProperty.MP_METALLIC
# Fraction of the original roughness retained at full metal coverage.
# Tactical gear uses a separate fabric curve, since its metal map is mostly black.
FINISH = {"Q3_Visor": .55, "UT_Commando": .64, "UT_Xan": .58,
          "CS_CT": None, "CS_T": None, "Q3F_Trooper": .60, "Variant_Cryo": .48}
MARK = "Roster finish"


def apply(name, coat):
    mat = ue.load_asset("/Game/Rigs/Roster/M_SK_" + name)
    source = EDIT.get_material_property_input_node(mat, ROUGH)
    metallic = EDIT.get_material_property_input_node(mat, METAL)
    if source.get_editor_property("desc") == MARK:
        return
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
    if not EDIT.connect_material_property(blend, "", ROUGH):
        raise RuntimeError(f"Could not connect roughness on {name}")
    EDIT.layout_material_expressions(mat)
    EDIT.recompile_material(mat)
    if not ue.EditorAssetLibrary.save_loaded_asset(mat, False):
        raise RuntimeError(f"Could not save {name}")
    ue.log(f"Roster finish saved {name}")


for rig, factor in FINISH.items():
    apply(rig, factor)
