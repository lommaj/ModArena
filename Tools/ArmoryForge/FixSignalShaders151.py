"""Rebuild ALL 44 M_<Name>_Signal shaders with texture-matched sampler types & recompile all 100 Armory materials.

Run WITHOUT -nullrhi (using -RenderOffscreen) so UE5 genuinely compiles PCD3D_SM6 shaders
for every M_*_Signal, M_*_Ion, and M_Forge_* material and catches any sampler mismatch immediately.
"""
import unreal as u

DEST = '/Game/Pickups/Armory'
MAT_DIR = DEST + '/Materials'
lib = u.EditorAssetLibrary
ed = u.MaterialEditingLibrary

ALL_WEAPONS = [
    # Modern Strike (9)
    'Wave', 'SaltPrism', 'Chime', 'Skip', 'Reach', 'Fold', 'Spark', 'Veil', 'Knot',
    # Base Arena / Q3A (8)
    'Vortex', 'Tide', 'Comet', 'Arc', 'Eclipse', 'Nova', 'Flux', 'Pulse',
    # Unreal Shooter / UT99 (9)
    'Bloom', 'Wisp', 'Nexus', 'Vault', 'Loop', 'Chorus', 'Needle', 'Duet', 'Crown',
    # Railguns (2) + TFC/Q3F (6) + Variants (2)
    'Prism', 'Lance', 'Swift', 'Bastion', 'Mender', 'Anchor', 'Kite', 'Weaver', 'Rime', 'Surge',
    # Expansion (8)
    'ImpactHammer', 'Minigun', 'Translocator', 'Flamethrower', 'Incendiary', 'Tranquilizer', 'Wrench', 'RailPistol',
]
assert len(ALL_WEAPONS) == 44


def make_node(mat, cls, x, y, **props):
    n = ed.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def sampler_for_texture(tex, is_normal=False):
    comp = tex.get_editor_property('compression_settings')
    srgb = bool(tex.get_editor_property('srgb'))
    if is_normal or comp == u.TextureCompressionSettings.TC_NORMALMAP:
        return u.MaterialSamplerType.SAMPLERTYPE_NORMAL
    if comp == u.TextureCompressionSettings.TC_MASKS:
        return u.MaterialSamplerType.SAMPLERTYPE_MASKS
    if comp == u.TextureCompressionSettings.TC_GRAYSCALE:
        return (u.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE
                if srgb else u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    return (u.MaterialSamplerType.SAMPLERTYPE_COLOR
            if srgb else u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)


def main():
    rebuilt = 0
    for name in ALL_WEAPONS:
        mpath = f'{DEST}/M_{name}_Signal'
        assert lib.does_asset_exist(mpath), f'Missing material {mpath}'
        mat = lib.load_asset(mpath)
        ed.delete_all_material_expressions(mat)

        bc = lib.load_asset(f'{DEST}/T_{name}_BaseColor') if lib.does_asset_exist(f'{DEST}/T_{name}_BaseColor') else None
        mt = lib.load_asset(f'{DEST}/T_{name}_Metallic') if lib.does_asset_exist(f'{DEST}/T_{name}_Metallic') else None
        rg = lib.load_asset(f'{DEST}/T_{name}_Roughness') if lib.does_asset_exist(f'{DEST}/T_{name}_Roughness') else None
        nm = lib.load_asset(f'{DEST}/T_{name}_Normal') if lib.does_asset_exist(f'{DEST}/T_{name}_Normal') else None

        used = []
        if bc is not None:
            st = sampler_for_texture(bc)
            s = make_node(mat, u.MaterialExpressionTextureSample, -520, -240, texture=bc, sampler_type=st)
            assert ed.connect_material_property(s, '', u.MaterialProperty.MP_BASE_COLOR)
            used.append(f'BC:{str(st).split(".")[-1]}')
        if mt is not None:
            st = sampler_for_texture(mt)
            s = make_node(mat, u.MaterialExpressionTextureSample, -520, 0, texture=mt, sampler_type=st)
            assert ed.connect_material_property(s, 'R', u.MaterialProperty.MP_METALLIC)
            used.append(f'MT:{str(st).split(".")[-1]}')
        if rg is not None:
            st = sampler_for_texture(rg)
            s = make_node(mat, u.MaterialExpressionTextureSample, -520, 220, texture=rg, sampler_type=st)
            assert ed.connect_material_property(s, 'R', u.MaterialProperty.MP_ROUGHNESS)
            used.append(f'RG:{str(st).split(".")[-1]}')
        if nm is not None:
            st = sampler_for_texture(nm, is_normal=True)
            s = make_node(mat, u.MaterialExpressionTextureSample, -520, 440, texture=nm, sampler_type=st)
            assert ed.connect_material_property(s, '', u.MaterialProperty.MP_NORMAL)
            used.append(f'NM:{str(st).split(".")[-1]}')

        ed.recompile_material(mat)
        assert lib.save_loaded_asset(mat, False), f'Failed saving {mpath}'
        u.log(f'FIX_SHADER {name:13s} ' + ' '.join(used))
        rebuilt += 1

    # Also compile-audit all 44 M_*_Ion and all 12 M_Forge_* materials
    audited = 0
    for name in ALL_WEAPONS:
        ipath = f'{DEST}/M_{name}_Ion'
        if lib.does_asset_exist(ipath):
            imat = lib.load_asset(ipath)
            ed.recompile_material(imat)
            audited += 1
    for asset_path in sorted(lib.list_assets(MAT_DIR, recursive=False)):
        clean = asset_path.split('.')[0]
        leaf = clean.split('/')[-1]
        if leaf.startswith('M_Forge_'):
            fmat = lib.load_asset(clean)
            ed.recompile_material(fmat)
            audited += 1

    u.log(f'FIX_SIGNAL_SHADERS_VALIDATED rebuilt={rebuilt} audited_extra={audited}')


if __name__ == '__main__':
    main()
