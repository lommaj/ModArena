"""Run via a UE Python commandlet on an isolated copy with generated maps."""
from pathlib import Path
import unreal as u

base = Path(u.Paths.project_saved_dir()).resolve() / "Finishes"
assert (base / "isolated.txt").is_file(), "Only generate in an isolated project copy"
dest = "/Game/Pickups/Aegis"
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
ed = u.MaterialEditingLibrary
props = u.MaterialProperty
sampler = u.MaterialSamplerType
compression = u.TextureCompressionSettings
palette = {
    "Carbon": ((.007, .012, .018), .14, .63),
    "Titanium": ((.32, .41, .47), .86, .48),
    "Enamel": ((.78, .84, .76), .30, .55),
    "Obsidian": ((.026, .044, .065), .67, .64),
}


def texture(family, normal):
    name = "T_MA_" + family + ("_N" if normal else "_M")
    path = dest + "/" + name
    setting = compression.TC_NORMALMAP if normal else compression.TC_MASKS
    if not lib.does_asset_exist(path):
        task = u.AssetImportTask()
        task.filename = str(base / (name + ".tga"))
        task.destination_path = dest
        task.automated = True
        task.save = False
        task.replace_existing = False
        tools.import_asset_tasks([task])
        tex, = task.get_objects()
        assert isinstance(tex, u.Texture2D) and tex.get_name() == name
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", setting)
        assert lib.save_loaded_asset(tex, False)
    tex = lib.load_asset(path)
    assert tex.blueprint_get_size_x() == 512 and tex.blueprint_get_size_y() == 512
    assert tex.get_editor_property("compression_settings") == setting
    assert not tex.get_editor_property("srgb")
    return tex


def finish(label, pair):
    color, metallic, rough = palette[label]
    name = "M_MA_" + label
    path = dest + "/" + name
    if not lib.does_asset_exist(path):
        mat = tools.create_asset(name, dest, u.Material, u.MaterialFactoryNew())

        def node(cls, x, y, **settings):
            obj = ed.create_material_expression(mat, cls, x, y)
            for key, value in settings.items():
                obj.set_editor_property(key, value)
            return obj

        def link(a, b, pin, output=""):
            assert ed.connect_material_expressions(a, output, b, pin)

        uv = node(u.MaterialExpressionTextureCoordinate, -1200, 0, u_tiling=4., v_tiling=4.)
        mask = node(u.MaterialExpressionTextureSample, -925, -180, texture=pair[0],
                    sampler_type=sampler.SAMPLERTYPE_MASKS)
        normal = node(u.MaterialExpressionTextureSample, -925, 280, texture=pair[1],
                      sampler_type=sampler.SAMPLERTYPE_NORMAL)
        link(uv, mask, "UVs")
        link(uv, normal, "UVs")
        tint = node(u.MaterialExpressionVectorParameter, -676, -410, parameter_name="Tint",
                    default_value=u.LinearColor(*color))
        albedo = node(u.MaterialExpressionMultiply, -330, -175)
        link(tint, albedo, "A")
        link(mask, albedo, "B", "R")
        metal = node(u.MaterialExpressionScalarParameter, -330, -22, parameter_name="Metal", default_value=metallic)
        scale = node(u.MaterialExpressionScalarParameter, -650, 196, parameter_name="Rough", default_value=rough)
        gloss = node(u.MaterialExpressionMultiply, -330, 155)
        link(mask, gloss, "A", "G")
        link(scale, gloss, "B")
        for output, target in [(albedo, props.MP_BASE_COLOR), (metal, props.MP_METALLIC),
                               (gloss, props.MP_ROUGHNESS), (normal, props.MP_NORMAL)]:
            assert ed.connect_material_property(output, "", target)
        assert lib.save_loaded_asset(mat, False)
    mat = lib.load_asset(path)
    for prop in [props.MP_BASE_COLOR, props.MP_METALLIC, props.MP_ROUGHNESS, props.MP_NORMAL]:
        assert ed.get_material_property_input_node(mat, prop)
    assert ed.get_num_material_expressions(mat) == 8
    u.log("FINISH validated " + name)


for family, names in (("Grip", ["Carbon"]), ("Brushed", ["Enamel", "Titanium", "Obsidian"])):
    maps = [texture(family, normal) for normal in (False, True)]
    for name in names:
        finish(name, maps)
meshes = [p for p in lib.list_assets("/Game/Pickups", recursive=True) if "/SM_" in p and "/Armory/" not in p]
assert len(meshes) == 37, len(meshes)
for path in meshes:
    model = lib.load_asset(path)
    slots = [str(s.get_editor_property("material_slot_name")) for s in model.get_editor_property("static_materials")]
    assert sorted(slots) == sorted([*palette.keys(), "Ion", "Signal"]), (path, slots)
    assert model.get_num_tex_coords(0) >= 1, path
    for i, label in enumerate(slots):
        assert model.get_material(i), (path, label)
        if label in palette:
            assert model.get_material(i).get_name() == "M_Aegis_" + label, path
u.log("FINISH ready")
