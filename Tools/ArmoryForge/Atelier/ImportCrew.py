"""Use isolated Crew.uproject after staging the existing Atelier finishes."""
import os,json
from pathlib import Path
import unreal as u
root=Path(os.environ['MA_ATELIER'])
assert Path(u.Paths.get_project_file_path()).name=='Crew.uproject'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
folder='/Game/Pickups/Relay/Crew'
report={}
verify=os.environ.get('MA_VERIFY')=='1'
for label,tris,keys in json.loads((root/'Crew.json').read_text()):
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
    if label in ('SM_Crew_Medic','SM_Crew_Medic_Action','SM_Crew_Weaver','SM_Crew_Weaver_Action'):
        if not verify:mesh.set_editor_property('allow_cpu_access',True)
        assert mesh.get_editor_property('allow_cpu_access')
    if not verify:assert lib.save_loaded_asset(mesh,False)
    b=mesh.get_bounding_box()
    assert 2<(b.max-b.min).length()<72
    if label.endswith('Pack'):
        assert -.01<=b.max.x<=.01 and -20.1<=b.min.x<0 and b.min.y>=-19.1 and b.max.y<=19.1 and b.min.z>=-23 and b.max.z<=23,(label,b)
    if label=='SM_Crew_Medic': assert abs(b.max.x-43)<.1
    if label=='SM_Crew_Weaver': assert abs(b.max.x-23.23)<.1
    if label=='SM_Crew_Weaver_Action':
        assert abs(b.max.x-42)<.1
        assert abs((b.max.z+b.min.z)*.5+.59)<.4
    if label.split('_')[-1] in ['Detpipe','Frag','EMP','MIRV','Conc','Napalm']:
        assert max(abs(c) for c in (*b.min.to_tuple(),*b.max.to_tuple()))<=11
        assert (b.max+b.min).length()<3.51
    assert 'Signal' in names and 'Ion' in names
    report[label]=[b.min.to_tuple(),b.max.to_tuple(),names,tris]
(root/('checked.json' if verify else 'staged.json')).write_text(json.dumps(report))
