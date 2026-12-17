"""Local authoring input only. Never stage the generated reference FBX."""
from pathlib import Path
import unreal as u

folder=Path(u.Paths.project_saved_dir()).resolve() / "RigForge"
folder.mkdir(parents=True,exist_ok=True)
mesh=u.EditorAssetLibrary.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
assert mesh
options=u.FbxExportOption()
options.level_of_detail=False
options.export_morph_targets=False
options.collision=False
task=u.AssetExportTask()
task.object=mesh
task.exporter=u.SkeletalMeshExporterFBX()
task.filename=str(folder / "Reference.fbx")
task.automated=True
task.prompt=False
task.replace_identical=True
task.options=options
assert u.Exporter.run_asset_export_task(task),str(task.errors)
u.log("RIG exported local reference "+task.filename)
