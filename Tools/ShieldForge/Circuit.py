"""Original Circuit sport artifacts. Run Circuit.ps1 with Blender 5.3 in background mode.
Uses the shared ShieldForge geometry, Aegis collar and FBX validation. No render or device needed.
"""
import sys
sys.dont_write_bytecode = True
import json
from math import cos, sin, radians, tau
from pathlib import Path
import traceback
import bpy
from mathutils.bvhtree import BVHTree

sys.path.insert(0, str(Path(__file__).resolve().parent))
import Forge as f
from Forge import clip, disk, slab
from Salt import both, inspect, sweep, turn
from Fixed import collar, check_fbx


def polar(radius, angle):
    return turn([(radius, 0)], angle)[0]


def loft(rings, coats):
    """Closed, flat-shaded band with individually painted facets and capped ends."""
    n = len(rings[0])
    base = len(f.vertices)
    assert n >= 3 and all(len(r) == n for r in rings)
    for ring in rings:
        f.vertices.extend(ring)

    def tri(a, b, c, paint):
        f.faces.append([a, b, c])
        f.indices.append(list(f.paints).index(paint))

    for j in range(len(rings)-1):
        p = base+j*n
        for i in range(n):
            a, b = p+i, p+(i+1)%n
            material = coats(j, i)
            tri(a, b, b+n, material)
            tri(a, b+n, a+n, material)
    end = base+(len(rings)-1)*n
    for i in range(1, n-1):
        tri(base, base+i+1, base+i, coats(0, 0))
        tri(end, end+i, end+i+1, coats(len(rings)-1, 0))


def jewel(x, z, radius, depth, sides=12, aspect=1., angle=0, apex='Ion'):
    """A double-cut stone. Color on the waist, silver bevel and bright optical table."""
    rings = []
    for scale, height in ((.44, -1), (.93, -.55), (1., -.23), (1., .21),
                          (.86, .54), (.68, .72), (.47, .90), (.42, 1.)):
        ring = turn([(radius*scale*aspect*cos(i*tau/sides),
                      radius*scale*sin(i*tau/sides)) for i in range(sides)], angle)
        rings.append([(x+u, -depth*height, z+v) for u, v in ring])

    def finish(j, i):
        if j == 4 and i % 3 == 1:
            return 'Titanium'
        return ('Ion', 'Titanium', 'Signal', 'Obsidian', 'Signal', 'Ion', 'Titanium', apex)[j]
    loft(rings, finish)


def streamer(start, stop, r0, r1, width, arc_depth, metal, wave=0., twist=0., offset=0.):
    """Ribbon winding around the core with changing depth and a soft, tapered end."""
    rings = []
    steps = max(15, int(abs(stop-start)/4))
    for j in range(steps+1):
        t = j/steps
        a = radians(start+(stop-start)*t)
        r = r0+(r1-r0)*t+wave*sin(tau*t)
        bank = radians(twist)*sin(tau*t)
        center = offset+arc_depth*sin(tau*t)
        taper = .22+.78*sin(t*tau*.5)**.58
        ring = []
        for side in range(12):
            u, v = width*cos(tau*side/12)*taper, -width*.54*sin(tau*side/12)*taper
            d = r+u*cos(bank)-v*sin(bank)
            ring.append((d*cos(a), -(center+v*cos(bank)+u*sin(bank)), d*sin(a)))
        rings.append(ring)
    loft(rings, lambda j, i: 'Ion' if i in (8, 9) else 'Titanium' if i in (5, 11) else metal)


def tracks(start, stop, width=1.86, coat='Obsidian'):
    steps = max(7, int((stop-start)/7))
    slab(sweep(6.04, 6.04+width, start, stop, steps), -2.12, 2.39, coat, .21)
    slab(sweep(6.23, 6.70, start+3, stop-3, steps), 2.28, 2.77, 'Ion', .101)
    slab(sweep(6.32, 7.02, start+5, stop-5, steps), 2.03, 2.37, 'Signal', .10, 2, -1)


def duet():
    # A pair of hovering beads at opposite phases, with interleaved wake lines.
    for a in (16, 196):
        tracks(a-96, a+64, 1.47)
        streamer(a-121, a-11, 7.42, 11.48, 1.17, .75, 'Signal', twist=23)
        streamer(a-92, a-19, 8.36, 12.7, .49, -.49, 'Enamel', offset=1.49)
        x, z = polar(10.91, a)
        jewel(x, z, 3.32, 3.68, 18)
        for i in (-1, 1):
            slab(turn(clip(7.37, 1.91*i, 1.87, 1.37, .34), a), -2.36, 2.71, 'Enamel', .26)
        x, z = polar(10.06, a+29)
        jewel(x, z, .98, 1.29, 8)


def loop():
    # Two folding paths track each other around a broad return loop.
    tracks(-64, 45, 1.63)
    tracks(137, 241, 1.63)
    streamer(-68, 239, 9.19, 9.02, 2.04, 1.56, 'Signal', 1.12, 44)
    streamer(94, 318, 11.57, 8.92, .88, -1.18, 'Enamel', -.77, -18, 1.14)
    streamer(-25, 107, 12.25, 9.77, .4, .73, 'Titanium', .38, 15)
    for i in range(3):
        a = i*10+181
        slab(turn(clip(10.49, 0, 4.26, 1.06, .27, -.23), a), -2.03, 3.01, 'Obsidian', .23)
        slab(turn(clip(10.47, 0, 3.48, .42, .15, -.23), a), 2.9, 3.32, 'Ion', .09)
    jewel(8.33, -3.44, 1.92, 3.55, 10)


def vault():
    # A small sun crossing a long enamel arch. The dotted arc is asymmetrical.
    tracks(-59, 46, 2.09, 'Signal')
    tracks(134, 239, 2.09, 'Signal')
    both([(5.67,-5.84),(8.16,-4.96),(12.75,1.46),(12.29,2.64),
          (9.13,2.12),(6.74,-.21)], -1.87, 2.97, 'Obsidian', .31, 3)
    both(clip(10.16, .74, 4.04, 1.15, .35, .39), 2.88, 3.46, 'Signal', .19)
    slab(sweep(6.86, 8.6, 8, 172, 25), -1.74, 2.18, 'Enamel', .26, 3)
    slab(sweep(7.2, 7.78, 15, 165, 24), 2.1, 2.56, 'Ion', .12)
    jewel(0, 10.03, 3.37, 3.58, 20)
    for a in (23, 36, 49, 62, 118, 133, 151):
        x, z = polar(10.27, a)
        if a < 90:
            jewel(x, z, .51+.009*a, 1.13, 8)
        else:
            slab(turn(clip(10.61, 0, 2.79, .84, .29), a), -.84, 1.71, 'Signal', .24, 3)
            slab(turn(clip(10.61, 0, 1.93, .4, .15), a), 1.64, 1.98, 'Ion', .089)


def chorus():
    # Three independent scalloped sound chambers, each with a recessed gleaming cone.
    tracks(-59, 54, 1.65)
    tracks(126, 239, 1.65)
    for a in (-9, 90, 189):
        x, z = polar(9.98, a)
        for r, lo, hi, paint, n in ((4.06,-2.57,2.55,'Obsidian',8),(3.7,-2.92,2.95,'Signal',8),
                                    (3.16,2.84,3.21,'Enamel',16),(2.81,3.11,3.5,'Carbon',16),
                                    (2.3,3.38,3.77,'Ion',16),(1.83,3.66,4.07,'Obsidian',16),
                                    (1.37,3.93,4.32,'Titanium',12),(.84,4.17,4.61,'Ion',12)):
            slab(disk(x,z,r,n,radians(a+22.5)), lo,hi,paint,.12)
        slab(disk(x,z,2.38,12), 2.89, 3.28, 'Ion', .14, 2, -1)
        for s in (-1,1):
            slab(turn(clip(8.14, 3.09*s, 2.18, 1.17, .37, .42*s), a), -2.65, 3.46, 'Titanium', .2)
    for a in (43,137):
        slab(turn(clip(7.21, 0, 2.34, 7.65, .49), a), -1.9, 2.28, 'Signal', .26)
        for j in (-1,0,1):
            slab(turn(clip(7.21, 1.13*j, 1.56, .57, .16), a), 2.24, 2.63, 'Ion', .13)


def needle():
    # Thin violet aperture in an elongated, stepped diamond.
    for a in (0,90,180,270):
        tracks(a-43, a+43, 1.53, 'Titanium')
        slab(turn(clip(7.29, 0, 2.63, .68, .23), a), 2.41, 3.08, 'Carbon', .16)
        slab(turn(clip(6.55, 0, 1.64, .34, .13), a), 2.96, 3.36, 'Ion', .092)
    both([(2.84,-7.77),(5.49,-6.37),(10.35,-1.06),(10.35,1.06),
          (1.22,12.22),(.63,10.26),(7.34,.51),(7.34,-.51)],
         -2.09, 2.51, 'Signal', .21, 3)
    both([(1.32,10.83),(1.22,13.29),(8.99,3.79),(9.14,2.03)],
         -1.82, 2.97, 'Enamel', .19)
    both([(1.93,10.12),(2.14,10.94),(8.68,2.96),(8.84,1.91)],
         2.87, 3.24, 'Ion', .096)
    both(clip(9.31,0,3.74,3.31,.84,.7854), -2.44, 3.46, 'Obsidian', .25)
    both(clip(9.51,0,2.13,2.13,.27,.7854), 3.37, 3.88, 'Titanium', .14)
    both(clip(9.51,0,1.31,1.31,.19,.7854), 3.75, 4.1, 'Ion', .1)
    jewel(0, 10.21, 1.59, 3.57, 4, 2.28, 90)


def nexus():
    # The orbiting game orb sits between opposing blue crescent conductors.
    for a in (0,180):
        tracks(a-65, a+65, 2.44)
        slab(sweep(7.42, 10.12, a-52, a+52, 16), -2.58, 3.29, 'Signal', .31, 3)
        slab(sweep(8.09, 9.42, a-41, a+41, 14), 3.1, 3.76, 'Titanium', .25)
        slab(sweep(8.42, 9.08, a-38, a+38, 14), 3.62, 4.12, 'Ion', .134)
        for k in range(-1,2):
            slab(turn(clip(11.36, 0, 2.56-.63*abs(k), 1.62, .34), a+k*12),
                 -1.02,1.58,'Enamel',.27,3)
        for s in (-1,1):
            x, z = polar(10.04, a+47*s)
            jewel(x, z, 2.27, 4.24, 10)
            slab(turn(clip(7.69,0,3.57,1.34,.36),a+59*s),-2.83,3.35,'Enamel',.26)
    streamer(57,123,8.29,8.29,.97,.86,'Titanium', twist=17)
    jewel(0, 10.49, 1.62, 1.99, 6)


def bloom():
    # Lime cluster with long, alternating facets and dark gaskets between petals.
    for a in (-21, 16, 53, 90, 127, 164, 201):
        high = a in (16, 90, 164)
        tracks(a-18, a+18, 1.77)
        slab(turn([(6.94,-.87),(8.63,-2.69),(10.39,-1.61),(11.13,0),
                   (10.39,1.61),(8.63,2.69),(6.94,.87)], a),
             -1.85, 1.83, 'Obsidian', .19)
        x, z = polar(10.53 if high else 9.38, a)
        jewel(x, z, 2.41 if high else 1.94, 3.41 if high else 2.89,
              6, 1.46 if high else 1.52, a, 'Enamel' if high else 'Ion')
        slab(turn(clip(7.04,0,1.41,3.01,.38), a), 2.18, 2.91, 'Signal', .19)
        slab(turn(clip(7.04,0,.54,1.98,.22), a), 2.78, 3.23, 'Ion', .14)
    for a in (-2,35,72,108,145,182):
        x, z = polar(11.13, a)
        jewel(x,z,.82,1.46,5,1.38,a)


def wisp():
    # A wandering silver star with long offset trails and detached pin lights.
    tracks(-59, 25, 1.52)
    tracks(129, 236, 1.56)
    streamer(-48, 151, 7.54, 10.2, 1.55, 1.43, 'Enamel', .89, 31)
    streamer(-28, 147, 8.1, 12.77, 1.03, -1.16, 'Signal', -.91, 16, 1.14)
    streamer(-16, 116, 10.14, 12.64, .49, 1.27, 'Titanium', .98, -27)
    x, z = polar(10.77, 152)
    jewel(x,z,2.83,3.66,10,1.23,62)
    for i in range(4):
        x, z = polar(10.18-i*.25, 186+i*14)
        jewel(x,z,1.27-.16*i,1.83-.25*i,8)
    for i in range(3):
        a = -28+i*11
        slab(turn(clip(9.3,0,4.12,1.28,.48,.22),a),-2.06,2.62,'Signal',.24)
        slab(turn(clip(9.3,0,2.96,.48,.19,.22),a),2.48,2.98,'Ion',.12)


def crown():
    # Raised gold battlements with deep inset jewels, below an elliptical halo.
    tracks(-61, 55, 2.16)
    tracks(125, 241, 2.16)
    both([(4.51,-6.37),(8.67,-5.38),(12.41,6.45),(10.74,8.91),
          (8.84,4.13),(7.21,5.12),(6.47,2.39),(6.92,-2.97)],
         -2.53, 2.71, 'Signal', .31, 3)
    both([(5.19,-6.54),(9.92,-4.37),(11.53,.68),(8.35,-.68),(7.09,-3.87)],
         -2.96, 3.4, 'Obsidian', .28)
    for i in range(3):
        both(clip(8.51+.36*i,-3.84+i*.93,2.32,.5,.17,.31),3.25,3.79,'Ion',.13)
    for side in (-1,1):
        jewel(side*9.74,3.28,1.81,3.66,6,1.63,side*74)
    slab(sweep(6.34, 8.33, 23, 157, 20),-1.4,2.34,'Titanium',.23)
    slab(sweep(6.65, 7.37, 27, 153, 20),2.2,2.75,'Ion',.12)
    for x in (-4.61,0,4.61):
        z = 7.89 if x else 8.59
        slab(clip(x,z,3.27,4.18,.91),-1.88,3.01,'Obsidian',.29)
        slab(clip(x,z,2.31,2.31,.27,.7854),2.91,3.61,'Enamel',.17)
        slab(clip(x,z,1.52,1.52,.22,.7854),3.49,3.95,'Ion',.12)
    for hi, lo, paint, shift in ((.91,-.91,'Signal',0),(1.27,.78,'Ion',.21)):
        for a in (0,180):
            arc = sweep(8.46, 10.11, a+2, a+178, 26)
            slab([(x,12.05+z*.16+shift) for x,z in arc],lo,hi,paint,.1)


forms = [
    ('Duet',   [.018,.39,.34], [.025,1.,.73], duet),
    ('Loop',   [.64,.024,.17], [1.,.072,.31], loop),
    ('Vault',  [.89,.39,.021], [1.,.62,.065], vault),
    ('Chorus', [.86,.099,.018],[1.,.225,.026], chorus),
    ('Needle', [.31,.068,.64], [.61,.18,1.], needle),
    ('Nexus',  [.025,.31,.71], [.028,.76,1.], nexus),
    ('Bloom',  [.14,.53,.047], [.41,1.,.042], bloom),
    ('Wisp',   [.29,.48,.75],  [.56,.78,1.], wisp),
    ('Crown',  [.62,.24,.031], [1.,.43,.038], crown),
]


def silhouette(ob):
    # Sample only the playing piece above the common collar. Check that the
    # luminous inlay is visible from the player's side, independent of tint.
    data = ob.data
    tree = BVHTree.FromPolygons(f.vertices, f.faces, all_triangles=True)
    hit = set()
    light = 0
    for y in range(-43,44):
        for z in range(-18,43):
            _, _, face, _ = tree.ray_cast((-9, y/3, z/3), (1,0,0))
            if face is not None:
                hit.add((y,z))
                if data.materials[data.polygons[face].material_index].name == 'Ion':
                    light += 1
    assert light > 36, (ob.name, light)
    f.say(f'{ob.name} projected face {len(hit)} samples, {light} luminous')
    return hit


def export(ob):
    # Keep the angular facets intentional and give UE a full tangent basis,
    # including the very small bevel triangles at the end of the arcs.
    mesh = ob.data
    mesh.calc_tangents(uvmap='UV0')
    for face in mesh.polygons:
        if any(mesh.loops[i].tangent.length < .99 for i in face.loop_indices):
            raise ValueError(('Bad tangent',face.area,[tuple(mesh.vertices[k].co) for k in face.vertices]))
    mesh.free_tangents()
    assert len(f.faces) < 30000
    manifest = dict(name=f.key, materials=f.paints, triangles=len(f.faces), cm=list(ob.dimensions))
    (f.out/(f.key[3:]+'.json')).write_text(json.dumps(manifest, indent=2))
    bpy.ops.export_scene.fbx(
        filepath=str(f.out/(f.key+'.fbx')), use_selection=True, apply_unit_scale=True,
        use_mesh_modifiers=True, add_leaf_bones=False, bake_anim=False, axis_forward='-Y',
        axis_up='Z', mesh_smooth_type='FACE', use_tspace=True)
    f.say(f'Geometry {len(f.vertices)} vertices {len(f.faces)} triangles, extents {tuple(ob.dimensions)} cm')
    check_fbx()


def build(label, coat, glow, shape):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    bpy.context.preferences.filepaths.save_version = 0
    f.key = 'SM_'+label
    f.vertices.clear()
    f.faces.clear()
    f.indices.clear()
    f.paints['Ion'] = (glow,.1,.19,3.2)
    f.paints['Signal'] = (coat,.32,.28,0)
    collar()
    shape()
    f.vertices[:] = [(y,-x,z) for x,y,z in f.vertices]
    ob = f.assemble()
    inspect(ob)
    audit = f.bmesh.new()
    audit.from_mesh(ob.data)
    assert all(e.is_manifold and e.is_contiguous for e in audit.edges)
    audit.free()
    hit = silhouette(ob)
    export(ob)
    bpy.ops.wm.save_as_mainfile(filepath=str(f.out/(label+'.blend')))
    return hit


if __name__ == '__main__':
    if not bpy.app.background:
        raise RuntimeError('Circuit only runs in a fresh Blender background session.')
    f.out = f.out/'Circuit'
    f.out.mkdir(exist_ok=True)
    f.log = f.out/'Build.log'
    f.log.write_text('')
    try:
        masks = {row[0]:build(*row) for row in forms}
        overlap, x, y = max((len(a & b)/len(a | b), x, y)
                            for x,a in masks.items() for y,b in masks.items() if x < y)
        f.say(f'Maximum silhouette overlap {overlap:.3f} ({x}, {y})')
        assert overlap < .85
        f.say('CIRCUIT ready')
    except Exception:
        f.say(traceback.format_exc())
        raise
