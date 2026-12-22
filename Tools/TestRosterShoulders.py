"""Check the standing, mannequin-sized roster meshes for stray limb weights.

Run in UnrealEditor-Cmd with the project, -run=pythonscript,
-script=<absolute path to this file>, -nullrhi -unattended -nop4 and
-EnablePlugins=PythonScriptPlugin,SkeletalMeshModelingTools,GeometryScripting.
"""
import unreal as ue


def check_shoulders(path):
    mesh = ue.load_asset(path)
    skin = ue.SkinWeightModifier()
    if not mesh or not skin.set_skeletal_mesh(mesh):
        raise RuntimeError(f"Cannot read skin weights on {path}")
    geometry, result = ue.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
        mesh, ue.DynamicMesh(), ue.GeometryScriptCopyMeshFromAssetOptions(),
        ue.GeometryScriptMeshReadLOD())
    if geometry.get_vertex_count() != skin.get_num_vertices():
        raise RuntimeError(f"Cannot match source vertices on {path} ({result})")

    # On this A-pose rig the elbow is 121 cm above the floor. The sleeve
    # can blend across the joint, but the cap must not follow the forearm.
    checked = 0
    errors = []
    for index in range(skin.get_num_vertices()):
        point, valid = geometry.get_vertex_position(index)
        if not valid:
            raise RuntimeError(f"Missing vertex {index} on {path}")
        if point.z < 121:
            continue
        checked += 1
        for bone, weight in skin.get_vertex_weights(index).items():
            if weight <= 0.0002:
                continue
            leg = str(bone).startswith(("thigh_", "calf_", "foot_", "ball_"))
            forearm = point.z > 136 and str(bone).startswith("lowerarm_")
            if leg or forearm:
                errors.append((index, str(bone), round(weight, 4)))
    if not checked or errors:
        raise RuntimeError(f"{path} checked {checked} upper vertices, found "
                           f"{len(errors)} stray weights. First entries {errors[:5]}")
    ue.log(f"Shoulder check passed for {path} ({checked} upper vertices)")


for name in ("Q3_Ranger", "Q3_Visor", "UT_Commando", "UT_Xan",
             "CS_CT", "CS_T", "Q3F_Trooper", "Variant_Cryo"):
    check_shoulders("/Game/Rigs/Roster/SK_" + name)
