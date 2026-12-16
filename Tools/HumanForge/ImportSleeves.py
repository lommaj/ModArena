"""Import the staged Rook sleeve variant as a sibling. Do not replace any existing package."""
from hashlib import sha256
import json
from pathlib import Path
import unreal as u

folder = Path(u.Paths.project_saved_dir()).resolve()/'HumanForge'/'Sleeves'
dest = '/Game/Rigs/Rook'
name = 'SK_RookSleeves'
path = dest+'/'+name
library = u.EditorAssetLibrary
editor = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
prototype = library.load_asset(dest+'/SK_Rook')
assert prototype and editor.get_lod_count(prototype) == 1
skeleton = prototype.get_editor_property('skeleton')
physics = prototype.get_editor_property('physics_asset')
assert skeleton and physics
report = json.loads((folder/'Report.json').read_text())
assert report['after'] == {'l':0,'r':0}
assert report['output'] == sha256((folder/'Rook.mesh').read_bytes()).hexdigest()
fbx = folder/(name+'.fbx')
assert sha256(fbx.read_bytes()).hexdigest() == (folder/(name+'.sha256')).read_text().strip().lower()
originals = prototype.get_editor_property('materials')
paints = {str(s.get_editor_property('imported_material_slot_name')):s.get_editor_property('material_interface')
          for s in originals}
assert len(paints)==10 and all(paints.values()) and paints.keys()==report['sections'].keys()
signature = 'RookSleevesProfile'


def create():
    ui = u.FbxImportUI()
    options = dict(import_as_skeletal=True, import_mesh=True, import_materials=False, import_textures=False,
                   import_animations=False, create_physics_asset=False, physics_asset=physics,
                   skeleton=skeleton, automated_import_should_detect_type=False,
                   mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH)
    for key,value in options.items():
        ui.set_editor_property(key,value)
    data = ui.skeletal_mesh_import_data
    data.set_editor_property('normal_import_method',u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property('update_skeleton_reference_pose',False)
    data.set_editor_property('import_morph_targets',False)
    task = u.AssetImportTask()
    task.filename = str(fbx)
    task.destination_path = dest
    task.destination_name = name
    task.automated = True
    task.replace_existing = False
    task.save = False
    task.options = ui
    task.factory = u.FbxFactory()
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    models = [m for m in task.get_objects() if isinstance(m,u.SkeletalMesh)]
    assert len(models)==1 and models[0]!=prototype and models[0].get_name()==name
    model = models[0]
    slots = model.get_editor_property('materials')
    for index,slot in enumerate(slots):
        key = str(slot.get_editor_property('imported_material_slot_name'))
        slot.set_editor_property('material_interface',paints[key])
        slots[index] = slot
    model.set_editor_property('materials',slots)
    if model.get_editor_property('physics_asset')!=physics:
        model.set_editor_property('physics_asset',physics)
    library.set_metadata_tag(model,signature,report['output'])
    return model


existing = library.does_asset_exist(path)
candidate = library.load_asset(path) if existing else create()
assert candidate and candidate!=prototype and library.get_metadata_tag(candidate,signature)==report['output']
assert candidate.get_editor_property('skeleton')==skeleton
assert candidate.get_editor_property('physics_asset')==physics
slots = candidate.get_editor_property('materials')
assert len(slots)==10
for slot,original in zip(slots,originals):
    for field in ('material_slot_name','imported_material_slot_name','material_interface'):
        assert slot.get_editor_property(field)==original.get_editor_property(field),field
assert editor.get_lod_count(candidate)==1
lods = getattr(editor,'list_lods',None) or getattr(editor,'list_lo_ds')
lod = lods(candidate)[0]
counts = {str(s.material_slot_name):s.num_triangles for s in editor.list_sections(candidate,0)}
u.log('SLEEVES sections '+str(counts))
assert counts==report['sections'] and lod.num_triangles==report['triangles'] and lod.num_sections==10
if not existing:
    assert library.save_loaded_asset(candidate,False)
u.log(f'SLEEVES validated {path} existing={existing} triangles={lod.num_triangles} skeleton={skeleton.get_name()} physics={physics.get_name()}')
