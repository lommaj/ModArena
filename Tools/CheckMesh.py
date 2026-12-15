import unreal as u
mesh=u.EditorAssetLibrary.load_asset('/Game/Foundry/SM_Panel')
assert mesh.get_editor_property('nanite_settings').get_editor_property('enabled')
mat=u.EditorAssetLibrary.load_asset('/Game/Foundry/M_Alloy')
assert mat.get_editor_property('used_with_nanite')
u.log('PROBE Nanite mesh and material flags verified')
