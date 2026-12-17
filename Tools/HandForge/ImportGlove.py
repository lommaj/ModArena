"""Import the original right-hand rig in an isolated project."""
from pathlib import Path
import json
import unreal as u

src = Path(u.Paths.project_saved_dir()).resolve() / "HandForge"
assert (src / "isolated.txt").is_file()
dest = "/Game/Rigs/Grip"
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
ed = u.MaterialEditingLibrary
name = "SK_Glove_R"
path = dest + "/" + name
report = json.loads((src / "SM_Glove_R.json").read_text())

def material(label,settings):
    key="M_Grip_"+label
    if lib.does_asset_exist(dest+"/"+key):return lib.load_asset(dest+"/"+key)
    mat=tools.create_asset(key,dest,u.Material,u.MaterialFactoryNew())
    mat.set_editor_property("used_with_skeletal_mesh",True)
    def node(cls,x,y,**props):
        n=ed.create_material_expression(mat,cls,x,y)
        for k,v in props.items(): n.set_editor_property(k,v)
        return n
    def link(n,prop,pin=""):
        assert ed.connect_material_property(n,pin,getattr(u.MaterialProperty,"MP_"+prop))
    c,m,r,g=settings
    tint=node(u.MaterialExpressionVectorParameter,-680,-215,parameter_name="Tint",default_value=u.LinearColor(*c))
    link(tint,"BASE_COLOR")
    link(node(u.MaterialExpressionScalarParameter,-465,28,parameter_name="Metal",default_value=m),"METALLIC")
    link(node(u.MaterialExpressionScalarParameter,-465,171,parameter_name="Rough",default_value=r),"ROUGHNESS")
    if g:
        glow=node(u.MaterialExpressionVectorParameter,-490,300,parameter_name="Signal",default_value=u.LinearColor(*[v*g for v in c]))
        link(glow,"EMISSIVE_COLOR")
    assert lib.save_loaded_asset(mat,False)
    return mat


if not lib.does_asset_exist(path):
    ui = u.FbxImportUI()
    for key, value in dict(import_as_skeletal=True, import_mesh=True, import_materials=False,
                           import_textures=False, import_animations=False, create_physics_asset=False,
                           automated_import_should_detect_type=False,
                           mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH).items():
        ui.set_editor_property(key, value)
    ui.skeletal_mesh_import_data.set_editor_property("normal_import_method", u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task = u.AssetImportTask()
    task.filename = str(src / (name + ".fbx"))
    task.destination_path = dest
    task.destination_name = name
    task.factory = u.FbxFactory()
    task.automated = True
    task.replace_existing = False
    task.save = False
    task.options = ui
    tools.import_asset_tasks([task])
    model, = [obj for obj in task.get_objects() if isinstance(obj, u.SkeletalMesh)]
    skeleton = model.get_editor_property("skeleton")
    assert skeleton.get_name() == name + "_Skeleton"
    assert lib.save_loaded_asset(skeleton, False)
    slots = model.get_editor_property("materials")
    for i, slot in enumerate(slots):
        label = str(slot.get_editor_property("imported_material_slot_name"))
        slot.set_editor_property("material_interface", material(label, report["materials"][label]))
        slots[i] = slot
    model.set_editor_property("materials", slots)
    assert lib.save_loaded_asset(model, False)

model = lib.load_asset(path)
assert model.get_editor_property("skeleton").get_name() == name + "_Skeleton"
assert not model.get_editor_property("physics_asset")
slots = model.get_editor_property("materials")
assert sorted(str(s.get_editor_property("imported_material_slot_name")) for s in slots) == sorted(report["materials"])
for slot in slots:
    label = str(slot.get_editor_property("imported_material_slot_name"))
    finish = slot.get_editor_property("material_interface")
    assert finish.get_name() == "M_Grip_" + label
    assert finish.get_editor_property("used_with_skeletal_mesh")
u.log("GRIP ready")
