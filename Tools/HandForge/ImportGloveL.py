"""Import the original unmirrored left-hand rig (SK_Glove_L) into /Game/Rigs/Grip."""
from pathlib import Path
import json
import unreal as u

src = Path(r'C:\MA-Work\HandLab\Smooth')
dest = '/Game/Rigs/Grip'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
name = 'SK_Glove_L'
path = f'{dest}/{name}'
report = json.loads((src / 'SM_Glove_L.json').read_text())

if not lib.does_asset_exist(path):
    ui = u.FbxImportUI()
    for key, value in dict(
        import_as_skeletal=True, import_mesh=True, import_materials=False,
        import_textures=False, import_animations=False, create_physics_asset=False,
        automated_import_should_detect_type=False,
        mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH
    ).items():
        ui.set_editor_property(key, value)
    ui.skeletal_mesh_import_data.set_editor_property(
        'normal_import_method', u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    )
    task = u.AssetImportTask()
    task.filename = str(src / (name + '.fbx'))
    task.destination_path = dest
    task.destination_name = name
    task.factory = u.FbxFactory()
    task.automated = True
    task.replace_existing = False
    task.save = False
    task.options = ui
    tools.import_asset_tasks([task])
    model, = [obj for obj in task.get_objects() if isinstance(obj, u.SkeletalMesh)]
    skeleton = model.get_editor_property('skeleton')
    assert skeleton.get_name() == name + '_Skeleton'
    assert lib.save_loaded_asset(skeleton, False)
    slots = model.get_editor_property('materials')
    for i, slot in enumerate(slots):
        label = str(slot.get_editor_property('imported_material_slot_name'))
        mat = lib.load_asset(f'{dest}/M_Grip_{label}')
        assert mat is not None, f'Missing shared grip material M_Grip_{label}'
        slot.set_editor_property('material_interface', mat)
        slots[i] = slot
    model.set_editor_property('materials', slots)
    assert lib.save_loaded_asset(model, False)

model = lib.load_asset(path)
assert model is not None
assert model.get_editor_property('skeleton').get_name() == name + '_Skeleton'
slots = model.get_editor_property('materials')
assert sorted(str(s.get_editor_property('imported_material_slot_name')) for s in slots) == sorted(report['materials'])
u.log('GRIP_L_VALIDATED')
