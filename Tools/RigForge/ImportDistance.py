"""Opt-in editor step. Duplicate the original once, validate later calls in place."""
import hashlib
import json
from pathlib import Path
import unreal as u

folder=Path(u.Paths.project_saved_dir()).resolve()/"RigForge"/"Distance"
data=json.loads((folder/"Report.json").read_text())
levels=data["lods"]
assert data["bind_bones"]==89 and len(levels)==3
assert [entry["triangles"] for entry in levels]==[30752,18368,11584]
target_folder="/Game/Rigs/Courier"
target_name="SK_Courier_Distance"
target=target_folder+"/"+target_name
library=u.EditorAssetLibrary
editor=u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
source=library.load_asset(target_folder+"/SK_Courier")
assert source and editor.get_lod_count(source)==1,"Original Courier is required with one LOD"
assert source.get_editor_property("skeleton") and source.get_editor_property("physics_asset")
signature="CourierDistanceProfile"
materials=source.get_editor_property("materials")
assert len(materials)==7,len(materials)
expected_slots=[str(m.get_editor_property("material_slot_name")) for m in materials]
original_slots=[str(m.get_editor_property("imported_material_slot_name")) for m in materials]
paints=[library.load_asset(target_folder+"/M_Courier_"+label) for label in original_slots]
assert all(paints),original_slots
u.log("RIG distance original slots="+str(original_slots)+" bound="+
      str(sum(m.get_editor_property("material_interface") is not None for m in materials)))
assert original_slots==["Rubber","Graphite","Porcelain","Titanium","Safety","Glass","Signal"],original_slots


def inspect_level(mesh,level):
    get_rows=getattr(editor,"list_lods",None) or getattr(editor,"list_lo_ds")
    rows=get_rows(mesh)
    row=rows[level]
    expected=levels[level]
    assert row.num_triangles==expected["triangles"],(level,row.num_triangles,expected["triangles"])
    assert row.num_sections==7 and not row.is_generated,(level,row.num_sections)
    sections=editor.list_sections(mesh,level)
    actual={str(s.material_slot_name):s.num_triangles for s in sections}
    assert actual==dict(zip(expected_slots,expected["triangles_by_slot"])),(level,actual,expected_slots)
    if level:
        assert abs(row.screen_size-expected["screen_size"])<.001,(level,row.screen_size)
    u.log(f"RIG distance level={level} triangles={row.num_triangles} sections={row.num_sections} screen={row.screen_size:.3f}")


def inspect_candidate(mesh):
    assert mesh and mesh!=source and editor.get_lod_count(mesh)==3
    for prop in ("skeleton","physics_asset"):
        assert mesh.get_editor_property(prop)==source.get_editor_property(prop),prop
    assert [m.get_editor_property("material_interface") for m in mesh.get_editor_property("materials")]==paints
    for index in range(3):
        inspect_level(mesh,index)
    assert editor.get_lod_count(source)==1,"Source was unexpectedly changed"


def set_screen(mesh,index):
    # UE 5.9 exposes the editable settings in Unreal property text format.
    props=dict(editor.get_lod_properties(mesh,index))
    keys={k.replace("_","").lower():k for k in props}
    name=keys["screensize"]
    size=levels[index]["screen_size"]
    text=f"(Default={size:.6f})" if str(props[name]).startswith("(") else f"{size:.6f}"
    settings={name:text}
    if "lodhysteresis" in keys:
        settings[keys["lodhysteresis"]]="0.020000"
    editor.set_lod_properties(mesh,index,settings)


inspect_level(source,0)
paths=[]
for n in (1,2):
    fbx=folder/f"SK_Courier_LOD{n}.fbx"
    assert hashlib.sha256(fbx.read_bytes()).hexdigest()==levels[n]["fbx_sha256"],"Re-stage the distance files"
    paths.append(str(fbx))
if library.does_asset_exist(target):
    candidate=library.load_asset(target)
    assert candidate and library.get_metadata_tag(candidate,signature)==data["profile"],"Different candidate already exists. Left untouched."
    inspect_candidate(candidate)
    u.log("RIG distance verified existing "+target)
else:
    candidate=u.AssetToolsHelpers.get_asset_tools().duplicate_asset(target_name,target_folder,source)
    assert candidate and candidate.get_name()==target_name and candidate!=source
    for n,path in enumerate(paths,1):
        assert editor.import_lod(candidate,n,path)==n,f"Import failed for LOD{n}"
    slots=candidate.get_editor_property("materials")
    for index,mat in enumerate(paints):
        slot=slots[index]
        slot.set_editor_property("material_interface",mat)
        slots[index]=slot
    candidate.set_editor_property("materials",slots)
    for n in (1,2):
        set_screen(candidate,n)
    inspect_candidate(candidate)
    library.set_metadata_tag(candidate,signature,data["profile"])
    assert library.save_loaded_asset(candidate,False),"Unable to save the checked candidate"
    u.log("RIG distance saved "+target)
