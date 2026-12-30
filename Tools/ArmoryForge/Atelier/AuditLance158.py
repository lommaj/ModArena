"""Audit Lance A2's exported FBX in a clean background Blender process.

blender -b --factory-startup --python-exit-code 1 --python AuditLance158.py -- C:/MA-Work/Art158 --report

The stage may also come from MA_ATELIER. Without --report the audit only
prints results. No .blend, mesh, or project content is saved.
"""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import sys

import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

STROKE = 1.4  # Local X decreases on recoil. All measurements are in cm.


def bounds(points):
    return tuple(tuple(round(op(v[axis] for v in points), 4) for axis in range(3))
                 for op in (min, max))


class Part:
    def __init__(self, stage, suffix):
        path = stage / 'fbx' / ('SM_LanceSleeve' + suffix + '.fbx')
        if not path.is_file():
            raise FileNotFoundError(path)
        self.filename = path.name
        self.sha256 = hashlib.sha256(path.read_bytes()).hexdigest()
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=str(path), use_custom_normals=True)
        added = set(bpy.data.objects) - before
        if len(added) != 1 or next(iter(added)).type != 'MESH':
            raise ValueError(f'Expected exactly one mesh in {path}')
        obj = added.pop()
        self.vertices = [obj.matrix_world @ v.co for v in obj.data.vertices]
        self.faces = [tuple(p.vertices) for p in obj.data.polygons]
        if not self.faces or any(len(f) != 3 for f in self.faces):
            raise ValueError(f'Expected triangulated FBX in {path}')
        self.tree = BVHTree.FromPolygons(self.vertices, self.faces, all_triangles=True)
        self.bounds = bounds(self.vertices)

    def island_labels(self, templates):
        # Match whole connected solids. A forearm, cuff or receiver triangle
        # passing through the grip region must never inherit an exception.
        root = list(range(len(self.vertices)))

        def find(i):
            while root[i] != i:
                root[i] = root[root[i]]
                i = root[i]
            return i

        for a, b, c in self.faces:
            root[find(b)] = find(c)
            root[find(a)] = find(c)
        groups = {}
        for i, v in enumerate(self.vertices):
            groups.setdefault(find(i), []).append(v)
        names = {}
        used = set()
        for index, verts in groups.items():
            lo, hi = bounds(verts)
            center = (Vector(lo) + Vector(hi)) / 2
            size = Vector(hi) - Vector(lo)
            for label, pos, extent in templates:
                if (center - Vector(pos)).length < .01 and (size - Vector(extent)).length < .02:
                    if label in used:
                        raise ValueError(f'Duplicated grip component {label}')
                    used.add(label)
                    names[index] = label
                    break
        return [names.get(find(f[0])) for f in self.faces]


def grip_contacts(body, arm, errors):
    # Only these A2 solids are inside the receiver. Record every accepted pair.
    grip = [('shaft', (3, 0, 0), (2.74, 2.74, 12.7)),
            ('top stop', (3, 0, 4.91), (3.3, 3.48, 1.65))]
    for j in range(-4, 5):
        grip.append((f'ring {j}', (3, 0, j), (2.9, 2.9, .26)))
    hand = [('palm', (1.06, -1.49, 0), (5.08, 3.96, 8.2)),
            ('thumb', (1.35, 1.65, 2.39), (3.99, 2.06, 2.978))]
    for j in range(4):
        z = -2.95 + 1.91 * j
        hand.append((f'finger {j}', (4.93, -.27, z), (1.77, 4.22, 1.85)))
        hand.append((f'tip {j}', (3.85, 1.81, z), (2.96, 1.65, 1.79)))
    fixed = body.island_labels(grip)
    worn = arm.island_labels(hand)
    allowed = Counter()
    unexpected = []
    for i, j in body.tree.overlap(arm.tree):
        if fixed[i] and worn[j] and (fixed[i] != 'top stop' or worn[j] == 'palm'):
            allowed[f'{fixed[i]} / {worn[j]}'] += 1
        else:
            unexpected.append((i, j))
    if not allowed['shaft / palm']:
        errors.append('Missing seated palm contact at grip X=3')
    if unexpected:
        errors.append(f'Unexpected body/arm contacts {len(unexpected)}, first triangle IDs {unexpected[0]}')
    return dict(hidden_grip_triangle_pairs=sum(allowed.values()), hidden_grip_by_solid=allowed,
                unexpected_body_arm_pairs=len(unexpected))


def swept_tree(jaws):
    # Every edge traces a quad during linear motion. Include both end caps
    # and all edge sweeps so contacts between the sampled poses are checked.
    n = len(jaws.vertices)
    delta = Vector((STROKE, 0, 0))
    vertices = jaws.vertices + [v - delta for v in jaws.vertices]
    faces = jaws.faces + [tuple(i + n for i in f) for f in jaws.faces]
    edges = set()
    for a, b, c in jaws.faces:
        for i, j in ((a, b), (b, c), (c, a)):
            edges.add((min(i, j), max(i, j)))
    for i, j in sorted(edges):
        if vertices[i].y == vertices[j].y and vertices[i].z == vertices[j].z:
            continue
        faces.extend(((i, j, j+n), (i, j+n, i+n)))
    return BVHTree.FromPolygons(vertices, faces, all_triangles=True)


def audit(stage):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    body, jaws, arm = (Part(stage, s) for s in ('', '_Action', '_Arm'))
    errors = []
    report = dict(errors=errors, stroke_cm=STROKE, bounds_cm=dict(
        body=body.bounds, jaws=jaws.bounds, arm=arm.bounds))
    report['fbx_sha256'] = {p.filename: p.sha256 for p in (body, jaws, arm)}
    report.update(grip_contacts(body, arm, errors))
    # Measure the exported cloth behind the cuff, allowing for folds and seams.
    centers = {}
    for x in range(-42, -21):
        ring = [v for v in arm.vertices if abs(v.x - x) < .01]
        if len(ring) < 36:
            errors.append(f'Missing forearm cross section at {x} cm')
            continue
        lo, hi = bounds(ring)
        centers[x] = (Vector(lo[1:]) + Vector(hi[1:])).length / 2
    report['sleeve_sections'] = len(centers)
    report['sleeve_center_error_cm'] = round(max(centers.values(), default=0), 4)
    if report['sleeve_center_error_cm'] > .75:
        errors.append(f'Forearm bends off the bore axis at {max(centers, key=centers.get)} cm')
    low, high = jaws.bounds
    if abs(low[0] - 21) > .01 or abs(high[0] - 46) > .01 or low[2] < -6.101:
        errors.append('Jaw envelope differs from the A2 clearance diagram')
    if abs(body.bounds[1][0] - 46) > .01 or arm.bounds[0][0] > -41.99:
        errors.append('Incorrect barrel tip or incomplete sleeve')
    sweep = swept_tree(jaws)
    for name, part in (('body', body), ('arm', arm)):
        hits = part.tree.overlap(sweep)
        report[f'{name}_sweep_pairs'] = len(hits)
        if hits:
            errors.append(f'{name} intersects swept jaws, first fixed/sweep triangle IDs {hits[0]}')
    report['pose_pairs'] = {}
    for step in range(round(STROKE * 10) + 1):
        d = step / 10
        vertices = [v - Vector((d, 0, 0)) for v in jaws.vertices]
        tree = BVHTree.FromPolygons(vertices, jaws.faces, all_triangles=True)
        counts = dict(body=len(body.tree.overlap(tree)), arm=len(arm.tree.overlap(tree)))
        report['pose_pairs'][f'{d:.1f}'] = counts
        if any(counts.values()) and not (report['body_sweep_pairs'] or report['arm_sweep_pairs']):
            errors.append(f'Contact at {d:.1f} cm between swept boundaries')
    report['passed'] = not errors
    return report


def audit_winding(stage, result):
    """Check exported byte values in the same color space as the Unreal sampler."""
    import numpy as np
    image = bpy.data.images.load(str(stage / 'textures' / 'Emissive.png'), check_existing=False)
    try:
        if tuple(image.size) != (4096, 4096) or image.is_float:
            raise ValueError('Expected the 4K byte emission atlas')
        image.colorspace_settings.name = 'Non-Color'
        rgba = np.empty((4096, 4096, 4), dtype=np.float32)
        image.pixels.foreach_get(rgba.reshape(-1))
        # The receiver occupies the left 68%. Exclude the cold blue rail and
        # cyan gauges by hue. Measure many texels to ignore isolated outliers.
        rgb = rgba[:, :int(4096*.68), :3]
        warm = rgb[(rgb[:,:,0] > .1) & (rgb[:,:,0] > 1.35*rgb[:,:,1]) & (rgb[:,:,1] > rgb[:,:,2])]
        if len(warm) < 512:
            raise ValueError('No measurable warm winding')
        encoded = np.median(warm[np.argsort(warm[:,0])[-128:]], axis=0)
        decoded = 3*np.where(encoded <= .04045, encoded/12.92, ((encoded+.055)/1.055)**2.4)
        # Ignore the atlas boundary. Arm UVs have a .007 inset.
        arm_peak = float(rgba[int(.505*4096):, int(.685*4096):, :3].max())
        result['winding'] = dict(peak_rgb8=np.rint(255*encoded).astype(int).tolist(),
                                 peak_linear=decoded.tolist(), arm_peak=arm_peak)
        if not np.allclose(decoded, [1.22, .3538, .061], rtol=.08, atol=.004):
            result['errors'].append('Copper emission differs from the authored crown after sRGB decode')
        if arm_peak > 0:
            result['errors'].append('Light in the sleeve UV region')
        result['passed'] = not result['errors']
    finally:
        bpy.data.images.remove(image)


def main():
    if not bpy.app.background:
        raise RuntimeError('Run in a fresh background Blender process')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', nargs='?', default=os.environ.get('MA_ATELIER'), type=Path)
    parser.add_argument('--report', action='store_true', help='Write lance_audit.json in the stage')
    parser.add_argument('--finish', action='store_true', help='Verify the PT98 winding and non-emitting cloth')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
    if not args.stage:
        parser.error('Provide the folder containing fbx/ or set MA_ATELIER')
    result = audit(args.stage)
    if args.finish:
        audit_winding(args.stage, result)
    text = json.dumps(result, indent=2, sort_keys=True, allow_nan=False)
    print(text, flush=True)
    if args.report:
        (args.stage / 'lance_audit.json').write_text(text + '\n', encoding='utf-8')
    if result['errors']:
        raise RuntimeError('Lance clearance failed: ' + ' | '.join(result['errors']))


if __name__ == '__main__':
    main()
