"""Read-only roster audit. Run UnrealEditor-Cmd ModArena.uproject with
-run=pythonscript -script=<absolute path> -nullrhi -unattended -nop4
-EnablePlugins=PythonScriptPlugin,GeometryScripting,SkeletalMeshModelingTools
Writes numeric results to Saved/RosterSurfaces.json. No package is saved.
"""
import json
import math
from pathlib import Path

import unreal as ue


ROOT = "/Game/Rigs/Roster/"
NAMES = ("Q3_Ranger", "Q3_Visor", "UT_Commando", "UT_Xan",
         "CS_CT", "CS_T", "Q3F_Trooper", "Variant_Cryo")
EDITOR = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
MAT = ue.MaterialEditingLibrary


def channels(color):
    return [round(v, 5) for v in (color.r, color.g, color.b)]


def textures(name):
    result = {}
    for key in ("BaseColor", "Normal", "Roughness", "Metallic", "Cavity"):
        texture = ue.load_asset(ROOT + "T_SK_" + name + "_" + key)
        low, high = texture.compute_texture_source_channel_min_max()
        result[key] = dict(size=[texture.blueprint_get_size_x(), texture.blueprint_get_size_y()],
                           compression=texture.get_editor_property("compression_settings").name,
                           srgb=texture.get_editor_property("srgb"),
                           lod_bias=texture.get_editor_property("lod_bias"),
                           minimum=channels(low), maximum=channels(high))
    return result


def linked_maps(material, name):
    def upstream(node, seen):
        if node and node not in seen:
            seen.add(node)
            for child in MAT.get_inputs_for_material_expression(material, node):
                upstream(child, seen)
        return seen

    def texture_nodes(nodes):
        return {node for node in nodes if isinstance(node, ue.MaterialExpressionTextureSample)}

    result, graphs, pins = {}, {}, {}
    for key in ("BASE_COLOR", "NORMAL", "METALLIC", "ROUGHNESS", "AMBIENT_OCCLUSION"):
        prop = getattr(ue.MaterialProperty, "MP_" + key)
        pins[key] = MAT.get_material_property_input_node(material, prop)
        graphs[key] = upstream(pins[key], set())
        result[key] = sorted(node.get_editor_property("texture").get_name()
                             for node in texture_nodes(graphs[key]))

    # The shared wear mask must read existing maps. Checking the number of
    # texture nodes as well as their names catches duplicate samples.
    prefix = f"T_SK_{name}_"
    all_maps = sorted(prefix + key for key in ("BaseColor", "Normal", "Roughness", "Metallic", "Cavity"))
    expected = dict(BASE_COLOR=all_maps, ROUGHNESS=all_maps, NORMAL=[prefix + "Normal"],
                    METALLIC=[prefix + "Metallic"], AMBIENT_OCCLUSION=[prefix + "Cavity"])
    nodes = set.union(*graphs.values())
    if result != expected or len(texture_nodes(nodes)) != 5:
        raise RuntimeError(f"{name} unexpected surface inputs {result}")
    effects = {node for node in nodes if isinstance(node, ue.MaterialExpressionCustom)}
    if len(effects) != 1 or next(iter(effects)).get_editor_property("description") != "Roster edge wear":
        raise RuntimeError(f"{name} missing or stacked wear stage")
    for key, mask in (("BASE_COLOR", (True, True, True, False)),
                      ("ROUGHNESS", (False, False, False, True))):
        pin = pins[key]
        if (not effects.issubset(graphs[key]) or not isinstance(pin, ue.MaterialExpressionComponentMask)
                or tuple(pin.get_editor_property(channel) for channel in "rgba") != mask):
            raise RuntimeError(f"{name} incorrect wear output for {key}")
    for cls, parameter in ((ue.MaterialExpressionVectorParameter, "TeamTint"),
                           (ue.MaterialExpressionScalarParameter, "TeamMix")):
        if not any(isinstance(node, cls) and str(node.get_editor_property("parameter_name")) == parameter
                   for node in graphs["BASE_COLOR"]):
            raise RuntimeError(f"{name} missing {parameter} in color path")
    return result


def component_weights(mesh, piece):
    # Match positions back to the unmodified LOD0 (UV seams have duplicates).
    def point_key(dynamic, i):
        p, valid = dynamic.get_vertex_position(i)
        if not valid:
            raise RuntimeError(f"Noncompact source at {i}")
        return round(p.x, 4), round(p.y, 4), round(p.z, 4)
    coordinates = {point_key(piece, i) for i in range(piece.get_vertex_count())}
    skin = ue.SkinWeightModifier()
    if not skin.set_skeletal_mesh(mesh):
        raise RuntimeError(f"Cannot access skin weights for {mesh.get_name()}")
    source, _ = ue.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
        mesh, ue.DynamicMesh(), ue.GeometryScriptCopyMeshFromAssetOptions(),
        ue.GeometryScriptMeshReadLOD())
    if source.get_vertex_count() != skin.get_num_vertices():
        raise RuntimeError("Skin and geometry indices do not match")
    totals, matched = {}, 0
    for i in range(skin.get_num_vertices()):
        if point_key(source, i) not in coordinates:
            continue
        matched += 1
        for bone, weight in skin.get_vertex_weights(i).items():
            totals[str(bone)] = totals.get(str(bone), 0) + weight
    if matched < len(coordinates):
        raise RuntimeError("Failed to map detached component back to source")
    return {key: round(value / matched, 5) for key, value in totals.items()}


def geometry(mesh, level, resolution):
    lod = ue.GeometryScriptMeshReadLOD()
    lod.lod_index = level
    copy, result = ue.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
        mesh, ue.DynamicMesh(), ue.GeometryScriptCopyMeshFromAssetOptions(), lod)
    if result != ue.GeometryScriptOutcomePins.SUCCESS or not copy.get_triangle_count():
        raise RuntimeError(f"Unreadable mesh {mesh.get_name()} LOD {level}")
    _, area, uv_area, bounds, _, valid, missing = copy.get_mesh_uv_size_info(
        0, ue.GeometryScriptMeshSelection())
    if not valid or missing or not area:
        raise RuntimeError(f"Invalid or missing UV0 on {mesh.get_name()} LOD {level}")
    data = dict(vertices=copy.get_vertex_count(), triangles=copy.get_triangle_count(),
                sections=EDITOR.get_num_sections(mesh, level), uv_sets=copy.get_num_uv_sets(),
                islands=copy.get_num_uv_islands(0)[0], area_cm2=round(area, 2),
                uv_area=round(uv_area, 5), texels_per_cm=round(resolution * math.sqrt(uv_area / area), 2),
                min_z=round(bounds.min.z, 2), max_z=round(bounds.max.z, 2),
                tiny_faces=copy.get_all_degenerate_triangle_i_ds()[1].get_index_list_length())
    # Mesh imports duplicate vertices on UV seams. Weld only a transient copy
    # before counting geometric openings, not UV island borders.
    options = ue.GeometryScriptWeldEdgesOptions()
    copy.weld_mesh_edges(options)
    data.update(open_edges=copy.get_num_open_border_edges(),
                components=copy.get_num_connected_components())
    if data["components"] > 1:
        _, pieces = copy.split_mesh_by_components(None)
        data["pieces"] = []
        for piece in pieces:
            box = piece.get_mesh_bounding_box()
            area, volume = piece.get_mesh_volume_area()
            data["pieces"].append(dict(
                triangles=piece.get_triangle_count(), area_cm2=round(area, 3),
                signed_volume_cm3=round(volume, 3),
                bounds_cm=[[round(p.x, 3), round(p.y, 3), round(p.z, 3)]
                           for p in (box.min, box.max)]))
            if level == 0 and piece.get_triangle_count() < data["triangles"] / 2:
                data["pieces"][-1]["mean_skin_weights"] = component_weights(mesh, piece)
    return data


def inspect(name):
    mesh = ue.load_asset(ROOT + "SK_" + name)
    maps = textures(name)
    slots = mesh.get_editor_property("materials")
    if len(slots) != 1 or slots[0].material_interface.get_name() != "M_SK_" + name:
        raise RuntimeError(f"Unexpected live material binding on {name}")
    materials = {slot.material_interface.get_name(): linked_maps(slot.material_interface, name)
                 for slot in slots}
    lods = [geometry(mesh, level, maps["BaseColor"]["size"][0])
            for level in range(EDITOR.get_lod_count(mesh))]
    ue.log(f"ROSTER {name} {lods[0]} {materials}")
    return dict(materials=materials, textures=maps, lods=lods)


report = {name: inspect(name) for name in NAMES}
output = Path(ue.Paths.project_saved_dir()) / "RosterSurfaces.json"
output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
ue.log(f"ROSTER checked {len(report)} meshes, report {output}")
