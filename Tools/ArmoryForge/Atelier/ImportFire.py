"""Import Combustion.py's original atlas in the isolated UE staging project."""
import os
from pathlib import Path
import unreal as u
assert Path(u.Paths.get_project_file_path()).name=='Armory.uproject'
root=Path(os.environ['MA_ATELIER'])
dest='/Game/Effects/Pyro'
lib=u.EditorAssetLibrary
ed=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
task=u.AssetImportTask()
task.filename=str(root/'T_RelayFlame.tga')
task.destination_path=dest
task.automated=True
task.replace_existing=True
tools.import_asset_tasks([task])
tex=lib.load_asset(dest+'/T_RelayFlame')
tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_DEFAULT)
tex.set_editor_property('srgb',True)
assert lib.save_loaded_asset(tex,False)
mat=tools.create_asset('M_RelayFlame',dest,u.Material,u.MaterialFactoryNew())
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('two_sided',True)
def node(cls,x,y,**args):
    n=ed.create_material_expression(mat,cls,x,y)
    for k,v in args.items():n.set_editor_property(k,v)
    return n
def wire(src,pin,dst,channel):
    assert ed.connect_material_expressions(src,pin,dst,channel)
sample=node(u.MaterialExpressionTextureSample,-980,-90,texture=tex)
vertex=node(u.MaterialExpressionVertexColor,-980,320)
rgb=node(u.MaterialExpressionMultiply,-630,-90)
opacity=node(u.MaterialExpressionMultiply,-630,210)
hdr=node(u.MaterialExpressionMultiply,-300,-90,const_b=5.8)
soft=node(u.MaterialExpressionDepthFade,-300,210,fade_distance_default=5.)
for src in (sample,vertex):
    channel='A' if src==sample else 'B'
    wire(src,'',rgb,channel)
    wire(src,'A',opacity,channel)
wire(rgb,'',hdr,'A')
wire(opacity,'',soft,'')
assert ed.connect_material_property(hdr,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
assert ed.connect_material_property(soft,'',u.MaterialProperty.MP_OPACITY)
assert lib.save_loaded_asset(mat,False)

