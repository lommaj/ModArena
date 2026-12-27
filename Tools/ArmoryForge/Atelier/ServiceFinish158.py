"""Offline r01 finish-only refit. Set MA_ATELIER to a separate output directory.

blender -b --factory-startup --python ServiceFinish158.py -- --name Wrench --prior <approved directory> --study
Omit --study to bake, or pass --review to rerender an existing bake.
Wrench, Injector and RailPistol each keep their own body, action, atlas and emitters.
"""
import argparse
import hashlib
import importlib
import json
import os
from pathlib import Path
import shutil
import sys

import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import HeroWeapons157 as forge
import Glacier158 as studio
from SurfaceDetail158 import finish

# Keep the reviewed source, export shell and asset receipt together. The
# receipt pins each FBX, rig.json, and the original maps including emissive.
INPUTS = {
    'Wrench': (
        'c7097296eef6b01744ce1433effb818094e96743ba5ac59f086254a8b2cacbdf',
        '5a3d40f1d6de92365d9fb3fb4e3b32df23bbf6dd5e51184fc28527858b93a5b7',
        '9a8cc9904e19b914e22584636b913ce835a416959355ea7d9e0d9cbb2344d498'),
    'Injector': (
        'f2f50aba48a3dec8cc5fbae7257ba16a9f565b4d7cfacfc2a873f389c29f4b32',
        'cca70b433964983a8033f725f7bb3ed20d4388663d532f51c56d6cc20f830b9e',
        '94e6e24bfadcd4781d33c17b870d8d1b71d8d27bcde353fc7205685334d62cb0'),
    'RailPistol': (
        '2f83032643d59a1faadf21d7c956560853ce6c620ae3695fa6c4b411f824e8e0',
        '321fb6476c819d455c4503fb6e9ba3911a53e594b4469c347ce499b8db352c51',
        '4966fd96fdbb4cf435f3c4b14ba122ec4ac0032d05dab6d2b211b074bccea1c2'),
}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def surface(tool, mat):
    name = mat.name
    if name in ('Ion', 'Glass', 'Amber', 'Scale', 'Gold'):
        return
    tree = mat.node_tree
    link = tree.links.new
    shader = next(n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED')
    # Retire the old Voronoi X scratches. The existing low frequency base
    # color and cast variation feed the new bevel-specific treatments.
    for n in tree.nodes:
        if n.type == 'TEX_VORONOI' and n.feature == 'DISTANCE_TO_EDGE':
            for wire in n.outputs['Distance'].links:
                if wire.to_node.type == 'MAP_RANGE':
                    wire.to_node.inputs['To Min'].default_value = 0.
                    wire.to_node.inputs['To Max'].default_value = 0.

    paint = name in ('Pale', 'Enamel', 'Lacquer', 'Ochre')
    dark = name in ('Black', 'Pad')
    copper = name in ('Bronze', 'Coil', 'Brass')
    if not dark:
        amount = .84 if paint else .33 if copper else .64
        finish(mat, enamel=paint, span=15.5 if paint else 13., amount=amount)
        bump = next(n for n in tree.nodes if n.type == 'BUMP')
        bump.inputs['Distance'].default_value = .034 if paint else .018

    def node(kind):
        i = len(tree.nodes)
        n = tree.nodes.new('ShaderNode'+kind)
        n.location = (-1900+220*(i%12), -1400-260*(i//12))
        return n

    def op(kind, a, b=0.):
        n = node('Math')
        n.operation = kind
        for i, v in enumerate((a, b)):
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                link(v, n.inputs[i])
        return n.outputs[0]

    def mul(a, b):
        return op('MULTIPLY', a, b)

    def remap(v, start, end, low=0., high=1.):
        n = node('MapRange')
        link(v, n.inputs[0])
        for i, k in enumerate((start, end, low, high), 1):
            n.inputs[i].default_value = k
        return n.outputs[0]

    def band(a, mid, inner, outer):
        return remap(op('ABSOLUTE', op('SUBTRACT', a, mid)), inner, outer, 1., 0.)

    def coat(key, mask, color, mode='MIX'):
        socket = shader.inputs[key]
        inp = socket.links[0].from_socket if socket.is_linked else (socket.default_value,)*3
        value = forge.make_mix_rgba(tree.nodes, tree.links, mask, inp, color, mode,
                                    loc=(990, -1500-200*(len(tree.nodes)%14)))
        link(value, socket)

    pos = next(n for n in tree.nodes if n.type == 'TEX_COORD').outputs['Object']
    def texture(scale):
        m = node('VectorMath')
        m.operation = 'MULTIPLY'
        link(pos, m.inputs[0])
        m.inputs[1].default_value = scale
        t = node('TexNoise')
        link(m.outputs[0], t.inputs['Vector'])
        t.inputs['Scale'].default_value = 1.
        t.inputs['Detail'].default_value = 3.
        return t.outputs['Fac']

    xyz = node('SeparateXYZ')
    link(pos, xyz.inputs[0])
    x, y, z = xyz.outputs[:3]
    side = op('ABSOLUTE', y)
    vec = node('SeparateXYZ')
    link(node('NewGeometry').outputs['Normal'], vec.inputs[0])
    bevel = band(op('ABSOLUTE', vec.outputs[1]), .71, .065, .275)
    grain = texture((3.4, 3.4, 3.4))
    lip = mul(bevel, remap(grain, .425, .66))
    if paint:
        # Worn contact edges over red enamel or the medic's warm overmold.
        if name == 'Pale':
            # On the long, continuous medic panel the tile's darkest chip
            # would recur at each bolt pitch. Keep its fine variation but
            # expose primer only on the actual bevels and broken returns.
            chip, = [n for n in tree.nodes if n.type == 'MAP_RANGE'
                     and abs(n.inputs['From Min'].default_value-.20) < 1.e-5
                     and abs(n.inputs['From Max'].default_value-.53) < 1.e-5]
            consumers = [wire.to_socket for wire in chip.outputs[0].links]
            broken = mul(chip.outputs[0], mul(bevel, remap(grain, .39, .64)))
            for socket in consumers:
                link(broken, socket)
            # Skew the tile so its repeat axis does not follow the bolt line.
            tile = next(n for n in tree.nodes if n.type == 'TEX_IMAGE'
                        and n.image and n.image.name.startswith('Enamel'))
            mapping = tile.inputs['Vector'].links[0].from_node
            mapping.inputs['Rotation'].default_value = (0., .205, 0.)
            mapping.inputs['Location'].default_value = (.234, .377, .681)
        if name == 'Lacquer':
            coat('Base Color', .33, (.44, .65, .74), 'MULTIPLY')
        if name == 'Ochre':
            coat('Base Color', .28, (.22, .134, .048))
            coat('Metallic', .52, (.68,)*3)
        wear = mul(bevel, remap(grain, .48, .64))
        coat('Base Color', wear, (.254, .208, .165))
        coat('Roughness', wear, (.49,)*3)
        edge = mul(bevel, remap(grain, .55, .68))
        coat('Base Color', edge, (.381, .355, .312))
        coat('Metallic', edge, (.81,)*3)
        coat('Roughness', edge, (.28,)*3)

    if dark:
        # Pick out compressed rubber on the medical pad and wrench ribs.
        if name == 'Pad':
            contact = op('MAXIMUM', remap(x, 42.61, 42.98), remap(z, -5.92, -6.31))
            coat('Base Color', contact, (.304, .069, .044))
            coat('Roughness', contact, (.397,)*3)
        elif tool == 'Wrench':
            crown = mul(band(x, 0., 3.6, 3.9), remap(side, 1.76, 1.88))
            coat('Base Color', crown, (.047, .051, .057))
            coat('Roughness', crown, (.336,)*3)
        coat('Base Color', 1., remap(grain, .31, .68, .67, 1.43), 'MULTIPLY')
        bump = next(n for n in tree.nodes if n.type == 'BUMP')
        link(grain, bump.inputs['Height'])
        bump.inputs['Strength'].default_value = .43
        bump.inputs['Distance'].default_value = .043
        return
    if copper:
        # The grip wheel and coil wraps are bright on their crowns with
        # darker oxide left in their valleys. Both are axial in X.
        radius = node('VectorMath')
        radius.operation = 'LENGTH'
        v = node('CombineXYZ')
        link(y, v.inputs[1])
        link(op('ADD', z, 4.42 if tool == 'Wrench' else -1.2), v.inputs[2])
        link(v.outputs[0], radius.inputs[0])
        inside = remap(radius.outputs['Value'], 2., 2.235, 1., 0.)
        coat('Base Color', inside, (.53, .38, .32), 'MULTIPLY')
        coat('Roughness', inside, (.39,)*3)
        return
    if not paint:
        # Vertical jaw guides, horizontal piston tracks. Keep the polished
        # bearing surfaces narrower than the adjacent cast shoulders.
        if tool == 'Wrench':
            guide = mul(band(x, 23.94, 1., 1.35), band(z, -4.8, 2.93, 3.43))
            teeth = mul(remap(x, 23.64, 24.62), band(z, -4.7, .25, .75))
            guide = op('MAXIMUM', guide, teeth)
            brush = texture((9., 9., .37))
        elif tool == 'Injector':
            guide = mul(band(x, 7.8, 4., 5.1), band(z, 7.27, 3., 3.7))
            brush = texture((.32, 8., 8.))
        else:
            guide = mul(band(x, 18., 2.3, 3.8), band(z, 1.2, 2.9, 3.4))
            brush = texture((.32, 9., 9.))
        glint = mul(guide, remap(brush, .31, .66, .08, .6))
        coat('Base Color', glint, (.336, .31, .274))
        coat('Roughness', guide, remap(brush, .32, .67, .38, .204))
        coat('Metallic', guide, (.797,)*3)
        coat('Base Color', mul(lip, .46), (.357, .346, .32))

    # Collect a thin dusty shadow immediately around the authored sockets.
    seats = {
        ('RailPistol', 'Lacquer'): ((-4.64, 1.921), (6.779, 3.226), (-1.816, 4.269)),
        ('Injector', 'Pale'): ((-4.6, 2.81), (12., 1.55), (30.9, .184)),
        ('Wrench', 'Facet'): ((18.2, -7.83), (22.759, -7.473)),
        ('Wrench', 'Collar'): ((22.759, -1.192),),
    }
    for cx, cz in seats.get((tool, name), ()):
        d = op('ADD', op('POWER', op('SUBTRACT', x, cx), 2.), op('POWER', op('SUBTRACT', z, cz), 2.))
        rim = mul(remap(d, .057, .53, .92, 0.), remap(grain, .27, .61, .64, 1.))
        coat('Base Color', rim, (.165, .107, .052), 'MULTIPLY')
        coat('Roughness', rim, (.56,)*3)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--name', choices=INPUTS, required=True)
    parser.add_argument('--prior', type=Path, required=True)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--study', action='store_true')
    mode.add_argument('--review', action='store_true')
    parser.add_argument('--fast', action='store_true', help='Skip rendering after verification')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:])
    name = args.name
    prior = args.prior.resolve()
    root = Path(os.environ['MA_ATELIER']).resolve()
    if root == prior or root.is_relative_to(prior) or prior.is_relative_to(root):
        raise ValueError('Choose a separate refit output directory')
    source, baked, manifest = name+'Source.blend', name+'Baked.blend', 'rig_verified.json'
    if tuple(digest(prior/f) for f in (source, baked, manifest)) != INPUTS[name]:
        raise ValueError(f'{name} r01 source or receipt changed')
    inputs = json.loads((prior/manifest).read_text())['inputs']
    for path, expected in inputs.items():
        if digest(prior/path).upper() != expected:
            raise ValueError(f'Changed source {path}')
    module = importlib.import_module(name+'158')
    module.ROOT = root
    studio.ROOT = root
    studio.NAME = module.NAME
    folder = root/('study' if args.study else 'review')
    for path in (folder, root/'textures', root/'fbx'):
        path.mkdir(parents=True, exist_ok=True)

    def load(path):
        bpy.ops.wm.open_mainfile(filepath=str(path))
        bpy.context.preferences.filepaths.save_version = 0
        forge.configure_cycles(bpy.context.scene, samples=8, use_gpu=True)
        return [bpy.data.objects['SM_'+module.NAME+s] for s in ('', '_Action')]

    if not args.review:
        objs = load(prior/source)
        for mat in {m for obj in objs for m in obj.data.materials}:
            surface(name, mat)
        if args.study:
            bpy.ops.wm.save_as_mainfile(filepath=str(root/(name+'Study.blend')), compress=True)
            if not args.fast:
                module.render(objs, folder)
            return
        bpy.ops.wm.save_as_mainfile(filepath=str(root/source), compress=True)
        tex = studio.bake(objs)
        for key, label in (('base_color', 'BaseColor'), ('normal', 'Normal'),
                           ('orm', 'ORM'), ('emissive', 'Emissive')):
            Path(tex[key]).replace(root/'textures'/(label+'.png'))
        # The live signal and ECG are separate from the wear pass. Keep
        # original emissive values, UV1 and FBX payloads byte-identical.
        for path in inputs:
            if path.startswith('fbx/') or path in ('rig.json', 'textures/Emissive.png'):
                shutil.copyfile(prior/path, root/path)
        objs = load(prior/baked)
        for label in ('BaseColor', 'ORM', 'Normal', 'Emissive'):
            image = bpy.data.images[label+'.png']
            image.filepath = str(root/'textures'/image.name)
            image.reload()
            assert tuple(image.size) == (2048, 2048) and not image.packed_file
        bpy.ops.wm.save_as_mainfile(filepath=str(root/baked), compress=True)

    for path, expected in inputs.items():
        if path.startswith('fbx/') or path in ('rig.json', 'textures/Emissive.png'):
            assert digest(root/path).upper() == expected
    module.audit()
    objs = load(root/baked)
    if not args.fast:
        module.render(objs, folder)


if __name__ == '__main__':
    main()
