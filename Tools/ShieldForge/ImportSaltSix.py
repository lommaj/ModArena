"""Original Salt collectors and matching paints, sharing Aegis base finishes."""
from pathlib import Path
import unreal as u
import json
from hashlib import sha256

src=Path(u.Paths.project_saved_dir()).resolve()/"ShieldForge"/"SaltSix"
digests=json.loads((src/"Source.json").read_text())
assert len(digests)==12
dest="/Game/Pickups/Salt"
shared="/Game/Pickups/Aegis"
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
ed=u.MaterialEditingLibrary

def check_finish(mat,settings):
    rgb,metal,rough,glow=settings
    for name,value in (("Metal",metal), ("Rough",rough)):
        assert abs(ed.get_material_default_scalar_parameter_value(mat,name)-value)<.0001, (mat,name)
    for name,scale in (("Tint",1), ("Signal",glow)):
        if scale:
            color=ed.get_material_default_vector_parameter_value(mat,name)
            assert all(abs(v-ref*scale)<.0001 for v,ref in zip((color.r,color.g,color.b),rgb)), (mat,name)

def material(kind,label,settings):
    owner=kind if label in ('Ion','Signal') else 'Aegis'
    key="M_"+owner+"_"+label
    folder=shared if owner=="Aegis" else dest
    if lib.does_asset_exist(folder+"/"+key):return lib.load_asset(folder+"/"+key)
    assert owner != "Aegis", "Missing existing shared material "+key
    mat=tools.create_asset(key,dest,u.Material,u.MaterialFactoryNew())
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

def run(label):
    for file in (label+".json","SM_"+label+".fbx"):
        assert sha256((src/file).read_bytes()).hexdigest()==digests[file],file
    manifest=json.loads((src/(label+".json")).read_text())
    key=manifest["name"]
    assert key=="SM_"+label
    existing=lib.does_asset_exist(dest+"/"+key)
    if existing:
        model=lib.load_asset(dest+"/"+key)
    else:
        ui=u.FbxImportUI()
        for k,v in dict(import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,
                        import_animations=False,automated_import_should_detect_type=False,
                        mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():
            ui.set_editor_property(k,v)
        data=ui.static_mesh_import_data
        data.set_editor_property("normal_import_method",u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
        data.set_editor_property("combine_meshes",True)
        data.set_editor_property("auto_generate_collision",False)
        data.set_editor_property("generate_lightmap_u_vs",False)
        t=u.AssetImportTask()
        t.filename=str(src/(key+".fbx"))
        t.destination_path=dest
        t.destination_name=key
        t.automated=True
        t.replace_existing=False
        t.save=False
        t.options=ui
        t.factory=u.FbxFactory()
        tools.import_asset_tasks([t])
        models=[m for m in t.get_objects() if isinstance(m,u.StaticMesh)]
        assert len(models)==1
        model=models[0]
    assert model.get_name()==key
    signature=digests[key+".fbx"]
    if existing:
        assert lib.get_metadata_tag(model,"SaltSixFBX")==signature,key
    else:
        lib.set_metadata_tag(model,"SaltSixFBX",signature)
    slots=model.get_editor_property("static_materials")
    names=[str(s.get_editor_property("material_slot_name")) for s in slots]
    u.log("FORGE slots "+str(names))
    assert sorted(names)==sorted(manifest["materials"])==["Carbon","Enamel","Ion","Obsidian","Signal","Titanium"]
    box=model.get_bounding_box()
    size=box.max-box.min
    u.log("FORGE dimensions cm "+str(size))
    assert all(abs(a-b)<.1 for a,b in zip([size.x,size.y,size.z],manifest['cm']))
    changed=False
    for i,name in enumerate(names):
        finish=material(label,name,manifest["materials"][name])
        if model.get_material(i)!=finish:
            assert not existing, "Refusing to modify existing "+key
            model.set_material(i,finish)
            changed=True
        if existing and name in ("Ion","Signal"):
            check_finish(finish,manifest["materials"][name])
    assert all(model.get_material(i) for i in range(len(names)))
    if changed:
        assert lib.save_loaded_asset(model,False)
        u.log("FORGE saved "+model.get_path_name())
    else:
        u.log("FORGE unchanged "+model.get_path_name())

for finish in ("Carbon","Enamel","Obsidian","Titanium"):
    assert lib.does_asset_exist(shared+"/M_Aegis_"+finish), "Missing shared Aegis finish "+finish
for kind in ("Skip","Reach","Fold","Chime","Knot","Veil"):
    run(kind)
u.log("SALTSIX validated")
