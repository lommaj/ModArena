"""Export only original meshes into the Blender staging directory."""
import os
from pathlib import Path
import unreal as u

dest=Path(os.environ['MODARENA_RELOAD_DIR'])
dest.mkdir(parents=True,exist_ok=True)
for name in ('Wave','Reach','Skip','Chime','SaltPrism','Spark','Veil'):
    task=u.AssetExportTask()
    task.object=u.load_asset('/Game/Pickups/Armory/SM_'+name)
    task.filename=str(dest/(name+'.fbx'))
    task.automated=True
    task.prompt=False
    task.replace_identical=True
    task.exporter=u.StaticMeshExporterFBX()
    opts=u.FbxExportOption()
    opts.set_editor_property('collision',False)
    opts.set_editor_property('level_of_detail',False)
    task.options=opts
    assert u.Exporter.run_asset_export_task(task)
