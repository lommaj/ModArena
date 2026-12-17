"""Only creates the Rook packages, leaves the template and project settings untouched."""
from pathlib import Path
import unreal as u
import os

src=Path(u.Paths.project_saved_dir()).resolve()/"HumanForge"
dest="/Game/Rigs/Rook"
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
ed=u.MaterialEditingLibrary
skel=lib.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
phys=lib.load_asset("/Game/Characters/Mannequins/Rigs/PA_Mannequin")
assert skel and phys
def task(name,ext):
    t=u.AssetImportTask()
    t.filename=str(src/(name+ext))
    t.destination_path=dest
    t.destination_name=name
    t.automated=True
    t.replace_existing=False
    t.save=False
    return t
def import_mesh():
    refresh=os.environ.get("MODARENA_REFRESH_ROOK")=="1"
    if lib.does_asset_exist(dest+"/SK_Rook") and not refresh:return lib.load_asset(dest+"/SK_Rook")
    ui=u.FbxImportUI()
    for k,v in dict(import_as_skeletal=True,import_mesh=True,import_materials=False,import_textures=False,
                    import_animations=False,create_physics_asset=False,physics_asset=phys,
                    skeleton=skel,automated_import_should_detect_type=False,
                    mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH).items():
        ui.set_editor_property(k,v)
    data=ui.skeletal_mesh_import_data
    data.set_editor_property("normal_import_method",u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("update_skeleton_reference_pose",False)
    data.set_editor_property("import_morph_targets",False)
    t=task("SK_Rook",".fbx")
    t.replace_existing=refresh
    t.replace_existing_settings=refresh
    t.options=ui
    t.factory=u.FbxFactory()
    tools.import_asset_tasks([t])
    models=[m for m in t.get_objects() if isinstance(m,u.SkeletalMesh)]
    assert len(models)==1
    return models[0]
def texture(label):
    key="T_Rook_"+label
    if lib.does_asset_exist(dest+"/"+key):return lib.load_asset(dest+"/"+key)
    t=task(key,".png")
    tools.import_asset_tasks([t])
    ts=[v for v in t.get_objects() if isinstance(v,u.Texture2D)]
    assert len(ts)==1,key
    tx=ts[0]
    if key.endswith("_N"):
        tx.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_NORMALMAP)
        tx.set_editor_property("srgb",False)
        tx.set_editor_property("flip_green_channel",True)
    tx.set_editor_property("max_texture_size",1024 if label in ("Boots","Eyes","Brows") else 2048)
    assert lib.save_loaded_asset(tx,False)
    return tx
def material(label):
    key="M_Rook_"+label
    if lib.does_asset_exist(dest+"/"+key):return lib.load_asset(dest+"/"+key)
    mat=tools.create_asset(key,dest,u.Material,u.MaterialFactoryNew())
    def node(cls,x,y,**props):
        n=ed.create_material_expression(mat,cls,x,y)
        for k,v in props.items(): n.set_editor_property(k,v)
        return n
    def link(n,prop,pin=""):
        assert ed.connect_material_property(n,pin,getattr(u.MaterialProperty,"MP_"+prop))
    def sampler(name,y=0,normal=False):
        tx=texture(name)
        sn=node(u.MaterialExpressionTextureSampleParameter2D,-960,y,parameter_name="ClothNormal" if normal else "Fabric",texture=tx)
        sn.set_editor_property("sampler_type",u.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else u.MaterialSamplerType.SAMPLERTYPE_COLOR)
        return sn
    colors={"Harness":(.025,.034,.038),"Band":(1.,.31,.02),"Reflector":(.89,.835,.69),
            "Jacket":(2.6,1.98,1.62),"Denim":(.59,.58,.58),"Eyes":(.92,.89,.86)}
    c=colors.get(label,(1.,1.,1.))
    tint=node(u.MaterialExpressionVectorParameter,-680,-215,parameter_name="Tint",default_value=u.LinearColor(*c))
    if label in ("Harness","Band","Reflector"):
        link(tint,"BASE_COLOR")
    else:
        source=sampler("Jacket" if label=="Denim" else label)
        mix=node(u.MaterialExpressionMultiply,-300,0)
        assert ed.connect_material_expressions(source,"RGB",mix,"A")
        assert ed.connect_material_expressions(tint,"",mix,"B")
        link(mix,"BASE_COLOR")
        if label in ("Hair","Brows"):
            mat.set_editor_property("blend_mode",u.BlendMode.BLEND_MASKED)
            mat.set_editor_property("opacity_mask_clip_value",.24)
            link(source,"OPACITY_MASK","A")
        if label in ("Denim","Jacket"):
            link(sampler("Jacket_N",345,True),"NORMAL","RGB")
    if label not in ("Eyes","Skin","Boots"):mat.set_editor_property("two_sided",True)
    if label in ("Band","Reflector"):
        glow=node(u.MaterialExpressionVectorParameter,-490,300,parameter_name="Signal",default_value=u.LinearColor(*[v*.14 for v in c]))
        link(glow,"EMISSIVE_COLOR")
    rough={"Eyes":.26,"Skin":.53,"Denim":.77,"Boots":.54,"Reflector":.31}.get(label,.66)
    link(node(u.MaterialExpressionScalarParameter,-465,171,parameter_name="Rough",default_value=rough),"ROUGHNESS")
    mat.set_editor_property("used_with_skeletal_mesh",True)
    assert lib.save_loaded_asset(mat,False)
    return mat

model=import_mesh()
assert model.get_name()=="SK_Rook"
assert model.get_editor_property("skeleton")==skel
slots=model.get_editor_property("materials")
names=[str(s.get_editor_property("imported_material_slot_name")) for s in slots]
u.log("ROOK slots "+str(names))
assert sorted(names)==sorted('Skin Eyes Hair Brows Jacket Denim Boots Band Harness Reflector'.split())
for index,label in enumerate(names):
    slot=slots[index]
    slot.set_editor_property("material_interface",material(label))
    slots[index]=slot
texture("Alt")
model.set_editor_property("materials",slots)
assert all(s.get_editor_property("material_interface") for s in model.get_editor_property("materials"))
if model.get_editor_property("physics_asset")!=phys:model.set_editor_property("physics_asset",phys)
assert lib.save_loaded_asset(model,False)
u.log("ROOK saved "+model.get_path_name()+" physics="+phys.get_name()+" skeleton="+skel.get_name())
