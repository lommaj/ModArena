"""Import Blender reload parts. Run on a checkout without previous split parts."""
import unreal as u
from pathlib import Path
import os
src=Path(os.environ['MODARENA_RELOAD_DIR'])
dest="/Game/Pickups/Armory/Reloads"
assets=u.EditorAssetLibrary
tasks=[]
for name in ("Wave","Skip","Chime","Reach","SaltPrism","Spark","Veil"):
    original=assets.load_asset("/Game/Pickups/Armory/SM_"+name)
    mats={s.material_interface.get_name():s.material_interface for s in original.get_editor_property('static_materials')}
    for metal in ("Carbon","Titanium"):
        mats[metal]=assets.load_asset("/Game/Pickups/Aegis/M_Aegis_"+metal)
    bounds=[]
    for part in ('Open','Mag'):
        key='SM_'+name+'_'+part
        assert not assets.does_asset_exist(dest+'/'+key), key
        ui=u.FbxImportUI()
        for k,v in dict(import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,
                        import_animations=False,automated_import_should_detect_type=False,
                        mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():
            ui.set_editor_property(k,v)
        data=ui.static_mesh_import_data
        data.set_editor_property("normal_import_method",u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        data.set_editor_property("import_uniform_scale",100.0)
        data.set_editor_property("combine_meshes",True)
        data.set_editor_property("auto_generate_collision",False)
        data.set_editor_property("generate_lightmap_u_vs",False)
        t=u.AssetImportTask()
        t.filename=str(src/(key+'.fbx'))
        t.destination_path=dest
        t.destination_name=key
        t.automated=True
        t.replace_existing=False
        t.save=False
        t.options=ui
        t.factory=u.FbxFactory()
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
        model,=[m for m in t.get_objects() if isinstance(m,u.StaticMesh)]
        assert model.get_name()==key
        box=model.get_bounding_box()
        bounds.append(box)
        slots=model.get_editor_property("static_materials")
        names=[str(s.get_editor_property('material_slot_name')) for s in slots]
        u.log('SPLIT '+key+' '+str(box)+' '+str(names))
        for i,label in enumerate(names):
            mat=mats[label]
            assert mat
            model.set_material(i,mat)
        tasks.append(model)
    reference=original.get_bounding_box()
    for axis in 'xyz':
        for side,op in [('min',min),('max',max)]:
            a=getattr(getattr(reference,side),axis)
            b=op(getattr(getattr(box,side),axis) for box in bounds)
            assert abs(a-b)<.12,(name,axis,side,a,b)
assert len(tasks)==14
for asset in tasks:
    assert assets.save_loaded_asset(asset,False)
u.log("SPLIT verified and saved 14 meshes")
