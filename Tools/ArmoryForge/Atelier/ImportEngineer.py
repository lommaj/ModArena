"""Use isolated Engineer.uproject after staging the existing Atelier finishes."""
import os,json
from pathlib import Path
import unreal as u
root=Path(os.environ['MA_ATELIER'])
assert Path(u.Paths.get_project_file_path()).name=='Engineer.uproject'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
folder='/Game/Pickups/Relay/Workshop'
report={}
verify=os.environ.get('MA_VERIFY')=='1'
for label,tris,keys in json.loads((root/'Engineer.json').read_text()):
    path=folder+'/'+label
    if not verify:
        ui=u.FbxImportUI()
        for k,v in dict(import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,
                        import_animations=False,automated_import_should_detect_type=False,
                        mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():ui.set_editor_property(k,v)
        for k,v in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,combine_meshes=True,
                        auto_generate_collision=False,generate_lightmap_u_vs=False,transform_vertex_to_absolute=True).items():
            ui.static_mesh_import_data.set_editor_property(k,v)
        task=u.AssetImportTask()
        task.filename=str(root/'FBX'/(label+'.fbx'))
        task.destination_path=folder
        task.destination_name=label
        task.automated=True
        task.replace_existing=True
        task.save=False
        task.options=ui
        task.factory=u.FbxFactory()
        tools.import_asset_tasks([task])
    mesh=lib.load_asset(path)
    assert isinstance(mesh,u.StaticMesh),path
    names=[]
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        key=str(slot.get_editor_property('material_slot_name'))
        names.append(key)
        material='/Game/Pickups/Armory/Atelier/MI_AF_'+('RailPistol_' if key in ('Ion','Signal') else '')+key
        mat=lib.load_asset(material)
        assert mat,material
        if not verify:mesh.set_material(i,mat)
        assert mesh.get_material(i)==mat
    assert sorted(names)==keys
    if not verify:assert lib.save_loaded_asset(mesh,False)
    b=mesh.get_bounding_box()
    assert 2<(b.max-b.min).length()<150
    report[label]=[b.min.to_tuple(),b.max.to_tuple(),names,tris]
(root/('checked.json' if verify else 'staged.json')).write_text(json.dumps(report))

