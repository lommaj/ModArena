"""Unreal commandlet for InstallRig158.ps1. Run once to import and again to audit on disk."""
import json
import math
import os
from pathlib import Path
import shutil
import stat

import unreal as u


# UE cm, ArenaGripPose::Contacts and ArenaViewModel.cpp's bore endpoints.
# GripL is the world attachment, distinct from the local support pose.
EQUIPMENT = {'CrewConc158', 'Grapple158', 'CrewNapalm158', 'SaltC4158', 'CrewDetpipe158', 'CrewMIRV158', 'SaltFlash158', 'CrewEMP158', 'SaltSmoke158'}
CONTACTS = {
    'Incendiary158': ((3, 0, -9.5), (20, 0, -7.5), (46, 0, .2)),
    'Rime158': ((2, 0, -8.5), (19, 0, -5.5), (46.39, 0, -1.18)),
    'Surge158': ((2, 0, -8.5), (19, 0, -5.5), (47.19, 0, -1.18)),
    **{prop: (None, None, None) for prop in EQUIPMENT},
    'Pulse158': ((4, 0, -10.6), (23, 0, -5), (48.81, 0, -1.86)),
    'Glacier158': ((3, 0, -13.73), (22, 0, -12.26), (65.12, 0, -1.31)),
    'Prism158': ((4, 0, -14.84), (18, 0, -13.37), (62.35, 0, -2.42)),
    'Vortex158': ((6, 0, -9.5), (21, 0, -9.5), (41.76, 0, -0.81)),
    'Comet158': ((2, 0, -9.5), (17, 0, -10), (43.5, 0, -1.61)),
    'Arc158': ((0, 0, -9.5), (14, 0, -10), (54.5, 0, -1.41)),
    'Eclipse158': ((-3, 0, -8.5), (12, 0, -8), (46, 0, -0.14)),
    'Flux158': ((-2, 0, -6), None, (28, 0, -3.84)),
    'Translocator158': ((0, 0, -6.5), (4, -1.5, -7.5), (26, 0, .5)),
    'ImpactHammer158': ((2, 0, -9), (18, 0, -6.5), (42, 0, 0)),
    'Minigun158': ((2, 0, -9.5), (21, 0, -7), (62, 0, -1)),
    'Duet158': ((0, 0, -6.5), (4, -1.5, -7.5), (23.5, 0, 1.61)),
    'Knot158': ((0, 0, -5), None, (22, 0, 5)),
    'Wrench158': ((0, 0, -5), None, (32, 0, 0)),
    'Injector158': ((1, 0, -8), (18, 0, -5), (43, 0, 1.15)),
    'Mender158': ((1, 0, -8), (18, 0, -5), (43, 0, 1.15)),
    'RailPistol158': ((0, 0, -6.5), (4, -1.5, -7.5), (27, 0, 1.2)),
    'Swift158': ((1, 0, -8), (18, 0, -5), (45, 0, .87)),
    'Anchor158': ((4, 0, -9.5), (20, 0, -8), (32.63, 0, .11)),
    'Weaver158': ((2, 0, -9.5), (34, -15, -2), (58.05, 0, -.59)),
    'Tranquilizer158': ((0, 0, -6.5), (4, -1.5, -7.5), (25, 0, 1.4)),
    'Flamethrower158': ((2, 0, -9.5), (19, 0, -7), (51, 0, 0)),
    'Kite158': ((1, 0, -8), (18, 0, -4.5), (35, 0, 3.76)),
    'Bastion158': ((2, 0, -9.5), (18, 0, -7), (56.5, 0, -.38)),
    'Chime158': ((1, 0, -8), (19, 0, -4.5), (40, .24, 1.63)),
    'Veil158': ((0, 0, -6.5), (4, -1.5, -7.5), (28.5, 0, .60)),
    'Skip158': ((1, 0, -7.5), (14, 0, -4.5), (33, .72, 1.645)),
    'Reach158': ((2, 0, -8.5), (23, 0, -5), (60.5, 0, .23)),
    'M4A1S158': ((2, 0, -8.5), (22, 0, -4.5), (61, 0, 2.8)),
    'Deagle158': ((0, 0, -6.5), (4, -1.5, -7.5), (24.5, 0, 2.8)),
    'Fold158': ((0, 0, -7.5), (19, 0, -4.5), (41.5, .49, .66)),
    'Vault158': ((2, 0, -9), (17, 0, -7), (40.5, 0, -1.62)),
    'Wisp158': ((3, 0, -9.5), (19, 0, -7.5), (41, 0, -.59)),
    'Chorus158': ((2, 0, -9), (19, 0, -6.5), (46.5, 0, -2.22)),
}


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def vector(value, label):
    require(isinstance(value, list) and len(value) == 3 and
            all(type(v) in (int, float) and math.isfinite(v) for v in value), f'Invalid {label}: {value}')
    return tuple(value)


def read_rig(path, expected_id):
    """The same UE-space manifest is audited independently in each Unreal process."""
    for item in (*reversed(path.parents), path):
        require(not (item.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT), f'Linked path {item}')
    rig = json.loads(path.read_text(encoding='utf-8-sig'))
    name = rig['id']
    require(name in CONTACTS and name == expected_id, f'Unexpected rig id {name}')
    for key, expected in zip(('grip_r', 'grip_l', 'muzzle'), CONTACTS[name]):
        if expected is None:
            require(all(k.lower() != key for k in rig), f'{name} must not have {key}')
            continue
        rig[key] = vector(rig[key], key)
        require(rig[key] == expected, f'{name}.{key} expected {expected}, got {rig[key]}')
    rig['ion'] = vector(rig['ion'], 'ion')
    if name == 'Translocator158':
        rig['action_ion'] = vector(rig['action_ion'], 'action_ion')
        require(rig['action_ion'][2] == 1 and rig['action_ion'][0] < .1 and
                rig['ion'][0] == 1 and rig['ion'][2] < .1, 'Expected cyan disc and amber cradle')
    else:
        require('action_ion' not in rig, 'Unexpected separate action emission')
    require(min(rig['ion']) >= 0 and max(rig['ion']) > 0, 'Ion needs a nonzero linear RGB color')
    if name == 'Pulse158':
        require(rig['ion'][0] == 1, 'Pulse uses Signal.r as the meter level')
    if name == 'Wisp158':
        require(tuple(rig['ion']) == (1, .27, .035), 'Wisp needs an amber load meter')
    names = {f'SM_{name}'}
    if name == 'Grapple158':
        names.update(('SM_Grapple158_Shoe', 'SM_Grapple158_Cable'))
    if name not in EQUIPMENT:
        names.add(f'SM_{name}_Action')
    if name in ('Chime158', 'Veil158', 'Skip158', 'Reach158', 'M4A1S158', 'Deagle158'):
        names.update((f'SM_{name}_Open', f'SM_{name}_Mag'))
    if name == 'Arc158':
        names.add('SM_Arc158_Needle')
    if name == 'Mender158':
        names.add('SM_Mender158_Lower')
    if name == 'Swift158':
        names.add('SM_Swift158_Right')
    for field in ('bounds', 'triangles'):
        require(isinstance(rig[field], dict) and set(rig[field]) == names, f'Invalid {field} keys, expected {names}')
    for label in names:
        count = rig['triangles'][label]
        require(type(count) is int and count > 0, f'{label} invalid triangle count {count}')
        bounds = rig['bounds'][label]
        require(isinstance(bounds, list) and len(bounds) == 2, f'{label} expected [min, max] bounds')
        lo, hi = (vector(v, label + ' bounds') for v in bounds)
        require(all(a < b for a, b in zip(lo, hi)), f'{label} invalid bounds {bounds}')
        if label == 'SM_Grapple158_Cable':
            require(abs(lo[0]+50) <= .05 and abs(hi[0]-50) <= .05 and
                    all(.95 <= hi[i] - lo[i] <= 1.5 for i in (1, 2)), 'Expected centered cable along X')
        elif name in EQUIPMENT:
            require(all(1 <= b - a <= 60 for a, b in zip(lo, hi)), f'{label} invalid prop scale')
        else:
            check_tip(label, hi[0], rig['muzzle'][0])
    return rig


def check_tip(label, front, muzzle):
    if label in ('SM_Chime158_Mag', 'SM_Veil158_Mag', 'SM_Skip158_Mag', 'SM_Reach158_Mag', 'SM_M4A1S158_Mag', 'SM_Deagle158_Mag'):
        require(front < muzzle, 'Magazine ahead of muzzle')
        return
    if label == 'SM_Wisp158_Action':
        require(front < muzzle, f'Wisp carousel must stay behind the fixed nose at X={muzzle} cm')
        return
    if label in ('SM_Translocator158_Action', 'SM_ImpactHammer158_Action', 'SM_Minigun158_Action'):
        require(abs(front - muzzle) <= .05, f'{label} moving tip at X={front} cm')
        return
    if label in ('SM_Translocator158', 'SM_ImpactHammer158', 'SM_Minigun158'):
        require(front < muzzle, f'{label} must end behind the moving tip')
        return
    # Flux contacts the target with its moving rim, ahead of the fixed fork.
    if label == 'SM_Flux158_Action':
        require(muzzle - .05 <= front <= muzzle + .05, f'Flux wheel edge at X={front} cm')
        return
    if label == 'SM_Flux158':
        require(front <= muzzle, f'Flux body extends past contact at X={muzzle} cm')
        return
    # Arc discharges between two round electrode tips. Only a single
    # stalk is authored. Its reflected partner is instantiated in game.
    if label == 'SM_Arc158_Action':
        require(abs(front - (muzzle + 1.54)) <= .05, f'Arc electrode edge at X={front} cm')
        return
    if label in ('SM_Arc158', 'SM_Arc158_Needle'):
        require(front < muzzle, f'{label} extends past electrode center')
        return
    # Allow FBX rounding, but no forward extension past the muzzle by either mesh.
    if label in ('SM_Mender158_Lower', 'SM_Swift158_Right'):
        require(front < muzzle, f'{label} must stay behind the fixed tip')
        return
    require(front <= muzzle + 0.05 and (label.endswith('_Action') or abs(front - muzzle) <= 0.05),
            f'{label} tip at X={front} cm, expected muzzle at X={muzzle} cm')


stage = Path(os.environ['MA_RIG_STAGE']).absolute()
ready = (stage / os.environ['MA_RIG_READY']).resolve()
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.get_project_file_path())).resolve()
require(ready.parent == stage and project == ready / 'Armory.uproject', f'Wrong project: {project}')
rig = read_rig(stage / 'rig.json', os.environ['MA_RIG_ID'])
rig_id = rig['id']
verify = os.environ['MA_RIG_VERIFY'] == '1'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
ed = u.MaterialEditingLibrary
# Headless commandlets do not populate the editor subsystem collection.
# These mesh helpers operate entirely on the supplied asset.
sm = u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
armory = '/Game/Pickups/Armory'
atelier = armory + '/Atelier'
surfaces = atelier + '/' + rig_id
chassis = 'Chassis_' + rig_id
sockets = {socket: rig[key] for socket, key in (('GripR', 'grip_r'), ('GripL', 'grip_l'), ('Muzzle', 'muzzle'))
           if key in rig}


def save(obj):
    require(lib.save_loaded_asset(obj, False), f'Could not save {obj}')


def asset(package, expected):
    obj = lib.load_asset(package)
    require(isinstance(obj, expected), f'Expected {expected} at {package}')
    return obj


def ingest(source, package, options=None):
    require(not lib.does_asset_exist(package), f'Expected fresh stage for {package}')
    task = u.AssetImportTask()
    task.filename = str(source)
    task.destination_path, task.destination_name = package.rsplit('/', 1)
    task.automated = True
    task.replace_existing = False
    task.save = False
    if options:
        task.factory = u.FbxFactory()
        task.options = options
    tools.import_asset_tasks([task])
    require(lib.does_asset_exist(package), f'Failed to import {source} to {package}')


def texture(name, compression, srgb):
    label = f'T_{rig_id}_{name}'
    package = surfaces + '/' + label
    if not verify:
        # Interchange can derive the asset name from the source filename.
        source = ready / 'Sources' / (label + '.png')
        source.parent.mkdir(exist_ok=True)
        shutil.copyfile(stage / 'textures' / (name + '.png'), source)
        ingest(source, package)
    tex = asset(package, u.Texture2D)
    settings = dict(compression_settings=compression, srgb=srgb, lod_group=u.TextureGroup.TEXTUREGROUP_WEAPON)
    if name == 'Normal':
        settings['flip_green_channel'] = False
    if not verify:
        for key, value in settings.items():
            tex.set_editor_property(key, value)
        save(tex)
    for key, value in settings.items():
        require(tex.get_editor_property(key) == value, f'{label} incorrect {key}')
    return tex


def charge_meter(sectors):
    """UV1 selects a cassette row on Pulse or a charge sector on Vault and Wisp."""
    name = f'M_AF_{rig_id}_Meter'
    package = surfaces + '/' + name
    # Tail gauges use (i+.5)/N clockwise and Signal.r = 0..N occupied sectors.
    # Pulse uses UV1.x = (row + .5) / 7, bottom first.
    # Fade the next row over .625 signal units. At 2.0 two rows are on,
    # the pickup at 3.75 shows five, and a 5.5 shot lights all seven.
    red = dict(r=True, g=False, b=False, a=False)
    graph = [
        # key, expression, canvas X/Y, ordered input pins, editor properties
        ('tint', 'VectorParameter', -680, -460, {}, dict(parameter_name='Tint', default_value=u.LinearColor(*rgb, 1))),
        ('base', 'Multiply', -300, -460, {'A': 'tint'}, dict(const_b=.055)),
        ('metal', 'ScalarParameter', -300, -310, {}, dict(parameter_name='Metal', default_value=.65)),
        ('rough', 'ScalarParameter', -300, -170, {}, dict(parameter_name='Rough', default_value=.25)),
        ('signal', 'VectorParameter', -1660, 10, {}, dict(parameter_name='Signal', default_value=u.LinearColor(*rgb, 1))),
        ('level', 'ComponentMask', -1390, 180, {'': 'signal'}, red),
        ('height', 'Multiply', -1020, 180, {'A': 'level'}, dict(const_b=1. if sectors else 1.6)),
        ('uv', 'TextureCoordinate', -1660, 410, {}, dict(coordinate_index=1)),
        ('row', 'ComponentMask', -1390, 410, {'': 'uv'}, red),
        ('index', 'Multiply', -1210, 410, {'A': 'row'}, dict(const_b=float(sectors or 7))),
        ('threshold', 'Add', -1020, 410, {'A': 'index'}, dict(const_b=-.5 if sectors else .75)),
        ('delta', 'Subtract', -810, 240, {'A': 'height', 'B': 'threshold'}, {}),
        ('fade', 'Saturate', -620, 240, {'': 'delta'}, {}),
        ('gain', 'LinearInterpolate', -440, 240, {'Alpha': 'fade'},
         dict(const_a=.05, const_b=2.8) if sectors else dict(const_a=.018, const_b=1.)),
        ('light', 'Multiply', -210, 60, {'A': 'tint' if sectors else 'signal', 'B': 'gain'}, {}),
    ]
    outputs = dict(BASE_COLOR='base', METALLIC='metal', ROUGHNESS='rough', EMISSIVE_COLOR='light')
    return checked_graph(name, graph, outputs)


def instrument():
    # Keep the charge signal live. UV1 controls only the display optics and
    # remains independent of the chassis atlas and the mechanism's timing.
    prism = rig_id == 'Prism158'
    graph = [
        ('tint', 'VectorParameter', -760, -510, {}, dict(parameter_name='Tint', default_value=u.LinearColor(*rgb, 1))),
        ('base', 'Multiply', -320, -510, {'A':'tint'}, dict(const_b=.035 if prism else .18)),
        ('metal', 'ScalarParameter', -320, -320, {}, dict(parameter_name='Metal', default_value=.65)),
        ('rough', 'ScalarParameter', -320, -180, {}, dict(parameter_name='Rough', default_value=.25)),
        ('signal', 'VectorParameter', -630, 20, {}, dict(parameter_name='Signal', default_value=u.LinearColor(*rgb, 1))),
        ('uv', 'TextureCoordinate', -1800, 360, {}, dict(coordinate_index=1)),
    ]
    if prism:
        # A single uniform Signal still powers the four facets and both rails.
        # Attenuate the blue glass more strongly on its outer bevels.
        graph.extend([
            ('transmission', 'ComponentMask', -1300, 330, {'':'uv'}, dict(r=True,g=False,b=False,a=False)),
            ('root', 'LinearInterpolate', -960, 330, {'Alpha':'transmission'}, dict(const_a=.42, const_b=1.)),
            ('gain', 'Multiply', -630, 330, {'A':'transmission','B':'root'}, {}),
        ])
    else:
        # Arc's convex glass darkens around its brass seat. Evaluate the
        # ellipse per pixel so it crosses the gauge triangulation smoothly.
        graph.extend([
            ('center', 'Subtract', -1500, 360, {'A':'uv'}, dict(const_b=.5)),
            ('radius', 'DotProduct', -1300, 330, {'A':'center','B':'center'}, {}),
            ('falloff', 'Multiply', -1100, 330, {'A':'radius'}, dict(const_b=-2.35)),
            ('offset', 'Add', -870, 330, {'A':'falloff'}, dict(const_b=.91)),
            ('gain', 'Saturate', -630, 330, {'':'offset'}, {}),
        ])
    graph.append(('light', 'Multiply', -270, 65, {'A':'signal','B':'gain'}, {}))
    return checked_graph(f'M_AF_{rig_id}_Optics',graph,
                         dict(BASE_COLOR='base', METALLIC='metal', ROUGHNESS='rough', EMISSIVE_COLOR='light'))


def utility_tile():
    # The local owner drives RGB = ready, spent, blocked. The unowned
    # pickup and spectator view use a nominal icon, never private charges.
    graph = []

    def node(key, kind, x, y, pins=None, **params):
        graph.append((key, kind, x, y, pins or {}, params))
        return key

    def mask(key, source, channel, x, y):
        return node(key, 'ComponentMask', x, y, {'': source},
                    r=channel == 0, g=channel == 1, b=channel == 2, a=False)

    def band(key, distance, radius, y):
        # One-pixel transition at a 20px tile.
        node(key+'Edge', 'Multiply', -1000, y, {'A': distance}, const_b=-20.)
        node(key+'Ramp', 'Add', -800, y, {'A': key+'Edge'}, const_b=radius*20.+.5)
        return node(key, 'Saturate', -600, y, {'': key+'Ramp'})

    node('tint', 'VectorParameter', -680, -720, parameter_name='Tint', default_value=u.LinearColor(*rgb, 1))
    node('base', 'Multiply', 620, -720, {'A': 'tint'}, const_b=.018)
    node('metal', 'ScalarParameter', 620, -570, parameter_name='Metal', default_value=.15)
    node('rough', 'ScalarParameter', 620, -420, parameter_name='Rough', default_value=.32)
    node('signal', 'VectorParameter', -1340, -530, parameter_name='Signal', default_value=u.LinearColor(1, 0, 0, 1))
    mask('ready', 'signal', 0, -990, -530)
    mask('spent', 'signal', 1, -990, -390)
    mask('blocked', 'signal', 2, -990, -250)
    node('uv', 'TextureCoordinate', -2570, 200, coordinate_index=1)
    mask('u', 'uv', 0, -2370, 140)
    if rig_id == 'Injector158':
        # Geometry carries two ECG paths on UV1. R selects idle, G selects
        # contact and B follows the crest. Mid-row lamps remain constant.
        mask('v', 'uv', 1, -2370, 380)
        for i, (key, center) in enumerate((('flat', .25), ('lamp', .5), ('beat', .75))):
            y = 90 + 230*i
            node(key+'Offset', 'Add', -2090, y, {'A': 'v'}, const_b=-center)
            node(key+'Dist', 'Abs', -1850, y, {'': key+'Offset'})
            band(key, key+'Dist', .08, y)
        node('idle', 'Multiply', -300, -180, {'A': 'flat', 'B': 'ready'})
        node('delta', 'Subtract', -2040, 870, {'A': 'u', 'B': 'blocked'})
        node('dist', 'Abs', -1840, 870, {'': 'delta'})
        band('peak', 'dist', .106, 870)
        node('boost', 'Add', -410, 820, {'A': 'peak'}, const_b=.82)
        node('on', 'Multiply', -370, 520, {'A': 'beat', 'B': 'spent'})
        node('trace', 'Multiply', -120, 500, {'A': 'on', 'B': 'boost'})
        node('paths', 'Add', 120, 100, {'A': 'idle', 'B': 'trace'})
        node('panel', 'Add', 330, 160, {'A': 'paths', 'B': 'lamp'})
        node('display', 'Multiply', 540, -40, {'A': 'tint', 'B': 'panel'})
        node('light', 'Multiply', 740, -40, {'A': 'display'}, const_b=1.7)
        return checked_graph(f'M_AF_{rig_id}_Utility', graph,
                             dict(BASE_COLOR='base', METALLIC='metal', ROUGHNESS='rough', EMISSIVE_COLOR='light'))
    if rig_id == 'Chime158':
        mask('v', 'uv', 1, -2370, 380)
        for i, c in enumerate(('u', 'v')):
            node(c+'Offset', 'Add', -2140, i*240, {'A': c}, const_b=-.5)
            node(c+'Dist', 'Abs', -1950, i*240, {'': c+'Offset'})
        node('thin', 'Min', -1720, 40, {'A': 'uDist', 'B': 'vDist'})
        node('wide', 'Max', -1720, 230, {'A': 'uDist', 'B': 'vDist'})
        band('bar', 'thin', .09, 0)
        band('bounds', 'wide', .34, 190)
        node('icon', 'Multiply', -360, 60, {'A': 'bar', 'B': 'bounds'})
        node('diff', 'Subtract', -1690, 440, {'A': 'u', 'B': 'v'})
        node('diag', 'Abs', -1450, 440, {'': 'diff'})
        band('slash', 'diag', .083, 430)
        node('extra', 'Multiply', -360, 370, {'A': 'slash', 'B': 'bounds'})
    else:
        # Veil has geometry for its arrow and blocked hatches.
        node('offset', 'Add', -1960, 120, {'A': 'u'}, const_b=-.25)
        band('icon', 'offset', .25, 120)
        node('extra', 'OneMinus', -360, 370, {'': 'icon'})
    node('dim', 'Multiply', -720, -380, {'A': 'spent'}, const_b=.09)
    node('available', 'Add', -450, -410, {'A': 'ready', 'B': 'dim'})
    node('symbol', 'Multiply', -120, -260, {'A': 'icon', 'B': 'available'})
    node('cool', 'Multiply', 120, -260, {'A': 'tint', 'B': 'symbol'})
    node('alert', 'Constant3Vector', -120, 550, constant=u.LinearColor(1, .22, .035, 1))
    node('mark', 'Multiply', -100, 290, {'A': 'extra', 'B': 'spent' if rig_id == 'Chime158' else 'blocked'})
    node('warn', 'Multiply', -100, 90, {'A': 'icon', 'B': 'blocked'})
    node('amber', 'Max', 100, 150, {'A': 'mark', 'B': 'warn'})
    node('hot', 'Multiply', 320, 140, {'A': 'alert', 'B': 'amber'})
    node('display', 'Add', 540, -40, {'A': 'cool', 'B': 'hot'})
    node('light', 'Multiply', 740, -40, {'A': 'display'}, const_b=2.4)
    return checked_graph(f'M_AF_{rig_id}_Utility', graph,
                         dict(BASE_COLOR='base', METALLIC='metal', ROUGHNESS='rough', EMISSIVE_COLOR='light'))


def field_paint():
    # The identification stripe is pigment. Signal stays connected for
    # compatibility with the shared dynamic trim, with zero light output.
    graph = [
        ('tint', 'VectorParameter', -500, -300, {}, dict(parameter_name='Tint', default_value=u.LinearColor(*rgb, 1))),
        ('metal', 'ScalarParameter', -500, -140, {}, dict(parameter_name='Metal', default_value=.05)),
        ('rough', 'ScalarParameter', -500, 0, {}, dict(parameter_name='Rough', default_value=.68)),
        ('signal', 'VectorParameter', -750, 160, {}, dict(parameter_name='Signal', default_value=u.LinearColor(0, 0, 0, 1))),
        ('off', 'Multiply', -430, 160, {'A': 'signal'}, dict(const_b=0.)),
    ]
    return checked_graph('M_AF_Knot158_Paint', graph,
                         dict(BASE_COLOR='tint', METALLIC='metal', ROUGHNESS='rough', EMISSIVE_COLOR='off'))


def checked_graph(name, graph, outputs):
    package = surfaces + '/' + name
    if not verify:
        mat = tools.create_asset(name, surfaces, u.Material, u.MaterialFactoryNew())
        require(mat, f'Could not create {package}')
        nodes = {}
        for key, kind, x, y, inputs, settings in graph:
            node = ed.create_material_expression(mat, getattr(u, 'MaterialExpression' + kind), x, y)
            require(node, f'Could not create meter node {key}')
            for attr, value in settings.items():
                node.set_editor_property(attr, value)
            for pin, source in inputs.items():
                require(ed.connect_material_expressions(nodes[source], '', node, pin), f'Meter connection {key}.{pin}')
            nodes[key] = node
        for prop, key in outputs.items():
            require(ed.connect_material_property(nodes[key], '', getattr(u.MaterialProperty, 'MP_' + prop)), prop)
        # Do not request renderer shader compilation from the -nullrhi commandlet.
        save(mat)

    # Re-read the graph from its output pins, including in the separate verify process.
    mat = asset(package, u.Material)
    actual = {key: ed.get_material_property_input_node(mat, getattr(u.MaterialProperty, 'MP_' + prop))
              for prop, key in outputs.items()}
    for key, kind, _, _, inputs, settings in reversed(graph):
        node = actual.get(key)
        require(isinstance(node, getattr(u, 'MaterialExpression' + kind)), f'Missing meter node {key}')
        for attr, expected in settings.items():
            if attr == 'default_value':  # instance() verifies the effective parameter values
                continue
            value = node.get_editor_property(attr)
            if isinstance(expected, u.LinearColor):
                match = all(math.isclose(getattr(value, c), getattr(expected, c), abs_tol=1e-5) for c in 'rgba')
            else:
                match = str(value) == expected if isinstance(expected, str) else math.isclose(value, expected, abs_tol=1e-5)
            require(match, f'Meter node {key}.{attr} is {value}, expected {expected}')
        links = [n for n in ed.get_inputs_for_material_expression(mat, node) if n]
        require(len(links) == len(inputs), f'Incorrect meter input count at {key}')
        for source, link in zip(inputs.values(), links):
            require(actual.setdefault(source, link) == link, f'Disconnected meter input {source}')
    return mat


def instance(name, parent, textures, scalars, colors):
    if not verify:
        mi = tools.create_asset(name, surfaces, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        require(mi, f'Could not create {name}')
        ed.set_material_instance_parent(mi, parent)
        for key, tex in textures.items():
            require(ed.set_material_instance_texture_parameter_value(mi, key, tex), f'{name}.{key}')
        for key, value in scalars.items():
            require(ed.set_material_instance_scalar_parameter_value(mi, key, value), f'{name}.{key}')
        for key, rgba in colors.items():
            require(ed.set_material_instance_vector_parameter_value(mi, key, u.LinearColor(*rgba)), f'{name}.{key}')
        save(mi)
    mi = asset(surfaces + '/' + name, u.MaterialInstanceConstant)
    require(mi.get_editor_property('parent') == parent, f'Wrong parent for {name}')
    for key, tex in textures.items():
        require(ed.get_material_instance_texture_parameter_value(mi, key) == tex, f'{name}.{key}')
    for key, value in scalars.items():
        require(math.isclose(ed.get_material_instance_scalar_parameter_value(mi, key), value, abs_tol=1e-5), f'{name}.{key}')
    for key, rgba in colors.items():
        color = ed.get_material_instance_vector_parameter_value(mi, key)
        for actual, wanted in zip((color.r, color.g, color.b, color.a), rgba):
            require(math.isclose(actual, wanted, abs_tol=1e-5), f'{name}.{key}')
    return mi


def mesh_import(source, package):
    ui = u.FbxImportUI()
    for key, value in dict(import_as_skeletal=False, import_mesh=True, import_materials=False,
                           import_textures=False, import_animations=False, automated_import_should_detect_type=False,
                           mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():
        ui.set_editor_property(key, value)
    for key, value in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                           combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False,
                           transform_vertex_to_absolute=True).items():
        ui.static_mesh_import_data.set_editor_property(key, value)
    ingest(source, package, ui)


def check_bounds(mesh, label):
    box = mesh.get_bounding_box()
    actual = [box.min.to_tuple(), box.max.to_tuple()]
    expected = rig['bounds'][label]
    if rig_id not in EQUIPMENT:
        check_tip(label, actual[1][0], rig['muzzle'][0])
    # FBX conversion can round sub-millimeter bevels. Inputs are already UE cm.
    for corner, target in zip(actual, expected):
        require(all(abs(a - b) <= 0.05 for a, b in zip(corner, target)),
                f'{label} bounds in cm {actual}, expected {expected}')
    return actual


def part(suffix, materials):
    label = 'SM_' + rig_id + suffix
    package = armory + ('/Reloads/' if suffix in ('_Open', '_Mag') else '/Actions/' if suffix else '/') + label
    if not verify:
        mesh_import(stage / 'fbx' / (label + '.fbx'), package)
    mesh = asset(package, u.StaticMesh)
    if rig_id in ('Flux158', 'Knot158', 'Wrench158'):
        require(not mesh.find_socket('GripL'), f'{label} unexpected support socket')
    slots = [str(slot.get_editor_property('material_slot_name')) for slot in mesh.get_editor_property('static_materials')]
    require(sorted(slots) == sorted(materials), f'{label} unexpected slots {slots}')
    if not verify:
        mesh.set_editor_property('allow_cpu_access', True)
        for index, slot in enumerate(slots):
            mesh.set_material(index, materials[slot])
        for lod in range(mesh.get_num_lods()):
            for section in range(mesh.get_num_sections(lod)):
                if sm.is_section_collision_enabled(mesh, lod, section):
                    sm.enable_section_collision(mesh, False, lod, section)
        if not suffix:
            for name, xyz in sockets.items():
                require(not mesh.find_socket(name), f'Unexpected FBX socket {name}')
                socket = u.StaticMeshSocket(outer=mesh)
                socket.set_editor_property('socket_name', name)
                socket.set_editor_property('relative_location', u.Vector(*xyz))
                mesh.add_socket(socket)
        save(mesh)
    require(mesh.get_editor_property('allow_cpu_access'), f'{label} CPU access')
    for index, slot in enumerate(slots):
        require(mesh.get_material(index) == materials[slot], f'{label} wrong material for {slot}')
    require(sm.get_simple_collision_count(mesh) == 0 and sm.get_convex_collision_count(mesh) == 0,
            f'{label} collision geometry')
    lods = []
    for lod in range(mesh.get_num_lods()):
        sections = mesh.get_num_sections(lod)
        triangles = mesh.get_num_triangles(lod)
        vertices = mesh.get_num_vertices(lod)
        channels = mesh.get_num_tex_coords(lod)
        require(min(sections, triangles, vertices, channels) > 0, f'{label} empty LOD or missing UVs at LOD {lod}')
        for section in range(sections):
            require(not sm.is_section_collision_enabled(mesh, lod, section), f'{label} collision {lod}:{section}')
        lods.append(dict(triangles=triangles, vertices=vertices, uv_channels=channels, sections=sections))
    require(lods and lods[0]['sections'] == len(slots), f'{label} LOD0 material sections')
    if label in ('SM_Arc158', 'SM_Prism158', 'SM_Pulse158', 'SM_Vault158', 'SM_Wisp158', 'SM_Injector158', 'SM_Bastion158', 'SM_Kite158', 'SM_Weaver158', 'SM_Surge158') or (utility and 'Ion' in materials):
        require(lods[0]['uv_channels'] >= 2, 'Meter requires UV1 on the receiver')
    target = rig['triangles'][label]
    require(lods[0]['triangles'] == target, f"{label} LOD0 has {lods[0]['triangles']} triangles, expected {target}")
    found = {}
    if not suffix:
        for name, xyz in sockets.items():
            socket = mesh.find_socket(name)
            require(socket, f'{label} missing {name}')
            found[name] = socket.get_editor_property('relative_location').to_tuple()
            require(all(abs(a - b) <= 1e-4 for a, b in zip(found[name], xyz)),
                    f'{label} {name} misplaced: {found[name]}, expected {xyz}')
    return dict(bounds_cm=check_bounds(mesh, label), slots=slots, lods=lods, sockets=found)


def rig_parent(name):
    # The repeated braid is instanced. Save usage on dedicated parents in
    # staging, without changing the common parents used by the rest of the game.
    base = asset(atelier + '/M_AF_' + name, u.Material)
    if rig_id != 'Grapple158':
        return base
    label = f'M_AF_Grapple158_{name}'
    key = 'used_with_instanced_static_meshes'
    if not verify:
        local = tools.duplicate_asset(label, surfaces, base)
        require(local, f'Cannot stage {label}')
        local.set_editor_property(key, True)
        # The staging commandlet has no RHI. Verify the saved flag after
        # reloading and exercise shader compilation in the rendered game.
        save(local)
    local = asset(surfaces + '/' + label, u.Material)
    require(local.get_editor_property(key), f'{label} lacks instanced mesh usage')
    return local


tc = u.TextureCompressionSettings
maps = dict(BaseColor=texture('BaseColor', tc.TC_DEFAULT, True),
            ORM=texture('ORM', tc.TC_MASKS, False),
            Normal=texture('Normal', tc.TC_NORMALMAP, False),
            Emissive=texture('Emissive', tc.TC_DEFAULT, True))
# Glacier's extra ice branches are a discharge cue. Pickups, dropped
# weapons and a resting collector must keep only the baked frost fringe.
hero = instance(f'MI_AF_Hero_{rig_id}', rig_parent('HeroPBR'), maps,
                dict(EmissiveScale=0.0 if rig_id == 'Glacier158' else 3.0), {})
rgb = rig['ion']
sectors = {'Vault158': 5, 'Wisp158': 6, 'Bastion158': 12, 'Kite158': 10, 'Weaver158': 8, 'Surge158': 3}.get(rig_id, 0)
meter = sectors > 0 or rig_id == 'Pulse158'
optics = rig_id in ('Arc158','Prism158')
parent = instrument() if optics else charge_meter(sectors) if meter else rig_parent('Light')
pickup = .1 if rig_id in ('SaltSmoke158', 'SaltFlash158') else .5 if rig_id in EQUIPMENT else 3. if sectors else 3.75 if meter else 2.6
signal = (pickup, 0, 0, 1) if sectors else (*(v * pickup for v in rgb), 1)
paint = rig_id == 'Knot158'
utility = rig_id in ('Chime158', 'Veil158')
if utility or rig_id == 'Injector158':
    parent = utility_tile()
    signal = (1, 0, 0, 1)
if paint:
    parent = field_paint()
    signal = (0, 0, 0, 1)
ion = instance(f'MI_AF_{rig_id}_Ion', parent, {}, dict(Metal=.05, Rough=.68) if paint else dict(Metal=0.65, Rough=0.25),
               dict(Tint=(*rgb, 1), Signal=signal))
action_slots = {chassis: hero}
if rig_id == 'Translocator158':
    beacon = rig['action_ion']
    action_slots['Ion'] = instance(f'MI_AF_{rig_id}_Beacon', parent, {}, dict(Metal=0.65, Rough=0.25),
                                   dict(Tint=(*beacon, 1), Signal=(*(v * pickup for v in beacon), 1)))
body_slots = {chassis: hero, 'Ion': ion}
if rig_id == 'Flamethrower158':
    blast = vector(rig['blast_ion'], 'blast_ion')
    require(tuple(blast) == (.126, .807, 1), 'Expected cyan air glyph')
    body_slots['IonBlast'] = instance(f'MI_AF_{rig_id}_Blast', parent, {}, dict(Metal=.65, Rough=.25),
                                      dict(Tint=(*blast, 1), Signal=(0, 0, 0, 1)))
if rig_id == 'Chorus158':
    body_slots['IonLower'] = ion
meshes = {f'SM_{rig_id}': part('', body_slots)}
if rig_id == 'Grapple158':
    meshes['SM_Grapple158_Cable'] = part('_Cable', body_slots)
    meshes['SM_Grapple158_Shoe'] = part('_Shoe', action_slots)
if rig_id not in EQUIPMENT:
    meshes[f'SM_{rig_id}_Action'] = part('_Action', action_slots)
if utility or rig_id in ('Skip158', 'Reach158', 'M4A1S158', 'Deagle158'):
    meshes[f'SM_{rig_id}_Open'] = part('_Open', body_slots)
    meshes[f'SM_{rig_id}_Mag'] = part('_Mag', {chassis: hero})
    require(meshes[f'SM_{rig_id}']['lods'][0]['triangles'] ==
            sum(meshes[f'SM_{rig_id}_{suffix}']['lods'][0]['triangles'] for suffix in ('Open', 'Mag')),
            'Reload faces must partition the stock')
if rig_id == 'Arc158':
    meshes['SM_Arc158_Needle'] = part('_Needle', {chassis: hero})
if rig_id == 'Mender158':
    meshes['SM_Mender158_Lower'] = part('_Lower', {chassis: hero})
if rig_id == 'Swift158':
    meshes['SM_Swift158_Right'] = part('_Right', {chassis: hero})
report = dict(id=rig_id, ion=rgb, meshes=meshes, lod0_triangles=sum(m['lods'][0]['triangles'] for m in meshes.values()))
if rig_id == 'Translocator158':
    report['action_ion'] = rig['action_ion']
if optics:
    report['optics'] = dict(parent=parent.get_name(), uv_channel=1)
if meter:
    report['meter'] = dict(parent=parent.get_name(), uv_channel=1, rows=sectors or 7, pickup_signal=pickup)
path = ready / ('rig_checked.json' if verify else 'rig_staged.json')
path.write_text(json.dumps(report, indent=2, sort_keys=True, allow_nan=False), encoding='utf-8')
