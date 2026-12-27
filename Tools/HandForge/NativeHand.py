"""Transfer the original actor's knuckle-to-wrist surface to its grip, in cm.

Preserve triangle loop UVs, including seams. Each patch is a clipped portion of
that side's dressed model. No mirrored glove or new color approximation.
"""
from pathlib import Path
import sys

import bmesh
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'ArmoryForge' / 'Atelier'))
from CharacterArms158 import source_for

# Centre in the local plane of the back of the hand (across, distal),
# width, length and slope towards the knuckles. Right and left independently.
LANDMARKS = {
    'Variant_Cryo': ((1.55, 3.25, 8.8, 8.4, -.14), (-2.3, 3.9, 8.7, 8.5, .05)),
    'Q3_Ranger': ((1.6, 5.95, 10.4, 8.5, -.06), (-2.1, 6.9, 10.5, 8.7, .05)),
    'Q3_Visor': ((2.6, 3.4, 10.5, 9.7, -.08), (-3.35, 3.95, 10.2, 9.5, -.12)),
    'CS_CT': ((1.1, 7.55, 8.8, 9.2, -.02), (-2.5, 7.55, 9.0, 9.0, .06)),
    'CS_T': ((3.3, 2.7, 8.3, 8.2, -.12), (-1.85, 3.2, 7.8, 8.1, .18)),
    'Q3F_Trooper': ((1.1, 6.3, 11.9, 10.3, .08), (-1., 6.8, 11.9, 10.3, -.08)),
    'UT_Commando': ((.9, 3.0, 9., 8.8, -.04), (-1.8, 3.2, 9.3, 8.9, .03)),
    'UT_Xan': ((-.04, 7.25, 7.75, 6.85, .20), (-5.25, 6.45, 8.45, 7.6, .39)),
}


def hand_space(source, side):
    """Avoid relying on adjacent digits having distinct weights on the body."""
    rig = source.find_armature()
    names = [g.name for g in source.vertex_groups]
    weights = np.zeros((len(source.data.vertices), 3))
    for v in source.data.vertices:
        for group in v.groups:
            name = names[group.group]
            if not name.endswith('_'+side.lower()):
                continue
            base = name[:-2]
            if base in ('lowerarm','hand') or base.split('_')[0] in ('thumb','index','middle','ring','pinky'):
                weights[v.index, 0] += group.weight
                if base.endswith('_03'):
                    weights[v.index, 1 if base=='thumb_03' else 2] += group.weight
    wrist = rig.matrix_world @ rig.data.bones['hand_'+side.lower()].head_local
    offsets = np.array([source.matrix_world @ v.co - wrist for v in source.data.vertices])*100.
    distal = np.average(offsets, weights=weights[:,2], axis=0)
    distal /= np.linalg.norm(distal)
    tips = offsets[weights[:,2]>.3]
    axes = (tips - tips.mean(0)) @ (np.eye(3)-np.outer(distal, distal))
    across = np.linalg.svd(axes, full_matrices=False)[2][0]
    if np.dot(np.average(offsets, weights=weights[:,1], axis=0), across)<0:
        across = -across
    normal = np.cross(distal, across)
    if side == 'L':
        normal = -normal
    return offsets @ np.stack([np.cross(-distal, normal), distal, normal]).T, weights[:,0]>.2


def sample(work, name, side):
    path = source_for(work, name)
    bpy.ops.wm.open_mainfile(filepath=str(path))
    source, = [o for o in bpy.context.scene.objects if o.type=='MESH']
    m = source.data
    assert len(m.polygons)==35000 and m.uv_layers.active
    coords, valid = hand_space(source, side)
    cx, cy, width, length, slope = LANDMARKS[name][side=='L']
    coords[:,:2] = ((coords[:,:2] - (cx,cy)) @ np.array(((1,slope),(-slope,1)))) * (
        2./np.hypot(1,slope)) / (width,length)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new('UV0')
    verts = {}
    for poly in m.polygons:
        ids = list(poly.vertices)
        if not valid[ids].all() or np.any(abs(coords[ids,:2].mean(0))>2.4):
            continue
        for i in ids:
            if i not in verts:
                verts[i] = bm.verts.new(coords[i])
        face = bm.faces.new([verts[i] for i in ids])
        for loop, corner in zip(face.loops, poly.loop_indices):
            loop[uv].uv = m.uv_layers.active.data[corner].uv
    for a,b,d in [(1,0,1),(0,1,1),(1,1,1.71),(1,-1,1.71)]:
        for sign in (-1,1):
            norm = Vector((a*sign,b*sign,0.)).normalized()
            bmesh.ops.bisect_plane(bm, geom=[*bm.verts,*bm.edges,*bm.faces],
                plane_co=norm*(d/np.hypot(a,b)),plane_no=norm,clear_outer=True,dist=.00001)
    bmesh.ops.triangulate(bm, faces=list(bm.faces))
    bmesh.ops.subdivide_edges(bm, edges=list(bm.edges), cuts=1, use_grid_fill=True)
    bmesh.ops.triangulate(bm, faces=list(bm.faces))
    bm.normal_update()
    # Keep the outward surface, including shallow relief around raised emblems.
    faces = [f for f in bm.faces if f.normal.z < -.001 and f.calc_area()>.00001]
    used = list(dict.fromkeys(v for f in faces for v in f.verts))
    index = {v:i for i,v in enumerate(used)}
    points = np.array([v.co for v in used])
    layer = np.c_[points[:, :2], np.ones(len(points))]
    base = layer @ np.linalg.lstsq(layer, points[:,2], rcond=None)[0]
    points[:,2] -= base
    data = [(tuple(index[l.vert] for l in f.loops), [tuple(l[uv].uv) for l in f.loops]) for f in faces]
    bm.free()
    return visible_sheet(points, data, path)


def visible_sheet(points, faces, path):
    """Split overlaps at their actual edges. Each tile samples only the
    foremost garment triangle. Share positions, never UVs, across seams.
    """
    from mathutils.geometry import delaunay_2d_cdt
    triangles = np.array([ids for ids, _ in faces])
    uv = np.array([coords for _, coords in faces])
    edges = sorted({tuple(sorted((a,b))) for tri in triangles.tolist()
                    for a,b in zip(tri,tri[1:]+tri[:1])})
    verts, _, cells, *_ = delaunay_2d_cdt(
        [Vector(p[:2]) for p in points], edges, [], 0, .002, False)
    dest = np.array(verts)
    source = points[triangles]
    domain = np.concatenate([source[:,:,:2], np.ones((len(source),3,1))], axis=2)
    inv = np.linalg.inv(domain)
    result = []
    height = np.full(len(dest), -np.inf)
    for cell in cells:
        ids = list(cell)
        p = np.c_[dest[ids], np.ones(3)]
        if np.linalg.det(p)>0:
            ids.reverse()
            p = p[::-1]
        if np.linalg.det(p) >= -1.e-6:
            continue
        # Occlusion is resolved in the original hand frame before wrapping.
        # Overlapping source shells make CDT face IDs ambiguous. Require
        # the complete triangle to lie in a single source atlas triangle.
        centroids = p.mean(axis=0) @ inv
        # A merged point at a thin triangle can have a large barycentric
        # error despite sub-millimetre displacement. Check in surface space.
        weights = p @ inv
        clipped = np.maximum(weights,0.)
        clipped /= clipped.sum(axis=2,keepdims=True)
        displacement = np.abs((clipped @ domain)-p).max(axis=(1,2))
        group = np.flatnonzero(displacement<.0007)
        if not len(group):
            # At near-coincident projected seams, keep the closest source
            # patch within 1 mm on each axis. The backing beyond the
            # trimmed source outline stays under the welt.
            closest = np.argmin(displacement)
            if displacement[closest]>.029:
                continue
            group = [closest]
        best = max(group, key=lambda k:centroids[k] @ source[k,:,2])
        # Preserve nonzero area on tiny triangles along a shared edge.
        # A uniform contraction preserves their shape, while clamping
        # individual corners can collapse a triangle on an atlas boundary.
        error = max(0., -weights[best].min())
        bary = (weights[best]+error)/(1.+3.*error)
        height[ids] = np.maximum(height[ids], clipped[best] @ source[best,:,2])
        result.append((ids,bary @ uv[best]))
    assert len(result)>60, (path,len(cells),len(result))
    atlas = np.array([uvs for _,uvs in result])
    assert atlas.min()>=0 and atlas.max()<=1
    longest = np.linalg.norm(atlas - np.roll(atlas,1,axis=1), axis=-1).max()
    assert longest < .025, (path, longest)
    assert np.abs(np.linalg.det(atlas[:,1:]-atlas[:,:1])).min()>1.e-13, path
    used = np.isfinite(height)
    indices = np.cumsum(used)-1
    return np.c_[dest[used],height[used]], [(indices[ids].tolist(),uvs) for ids,uvs in result], path


def attach(ob, sample_data, palm, sign):
    points, faces, path = sample_data
    # Fit to the underlying palm. Sink the cut edge through the backing,
    # keeping the native shape under a bounded displacement for clearance.
    tree = BVHTree.FromPolygons([v.co for v in ob.data.vertices], palm, all_triangles=True)
    xyz = []
    def position(u, v, depth):
        x = -3.26 + 3.05*v
        z = -15.55 + sign*3.35*u - .11*(1.-v)
        hit = tree.ray_cast(Vector((x,-sign*14.,z)), Vector((0,sign,0)))[0]
        if hit is None:
            raise ValueError((path,x,z))
        return (x, hit.y - sign*depth, z)
    for u, v, relief in points:
        edge = max(abs(u),abs(v),(abs(u)+abs(v))/1.71)
        depth = .425 + .16*np.tanh(relief*1.3)
        # Roll under the stitched perimeter so no cut faces float above it.
        t = np.clip((edge-.74)/.23,0.,1.)
        xyz.append(position(u,v,depth*(1-t)+.21*t))
    mesh = bpy.data.meshes.new('Dorsal')
    # A folded leather welt closes the edge against the glove. Parameterize
    # the perimeter explicitly so the eight corners have matching UV seams.
    rim = []
    corners = [(1,.71),(.71,1),(-.71,1),(-1,.71),(-1,-.71),(-.71,-1),(.71,-1),(1,-.71)]
    for i,(a,b) in enumerate(corners):
        c,d=corners[(i+1)%len(corners)]
        for t in np.arange(0,1,1./(3 if i%2==0 else 9)):
            rim.append((a+(c-a)*t,b+(d-b)*t))
    boundary = len(xyz)
    count = len(rim)
    profile = [(1.06,-.12),(1.07,.09),(1.045,.245),(1.018,.33),(.974,.363),
               (.944,.35),(.914,.305),(.902,.135),(.904,-.10)]
    indices = [ids for ids,_ in faces]
    tiles = [coords for _,coords in faces]
    for j,(size,depth) in enumerate(profile):
        xyz.extend(position(size*u,size*v,depth) for u,v in rim)
        if not j:
            continue
        for i in range(count):
            a = boundary + count*(j-1) + i
            b = boundary + count*(j-1) + (i+1)%count
            # In this parameterization positive UV winding faces the palm.
            for ij in (((0,0),(0,1),(1,0)),((1,0),(0,1),(1,1))):
                indices.append(tuple((b if x else a)+y*count for x,y in ij))
                tiles.append([((i+x)*.135,(j-1+y)*.04) for x,y in ij])
    mesh.from_pydata(xyz, [], indices)
    mesh.materials.append(ob.data.materials[7])
    mesh.materials.append(ob.data.materials['Leather'])
    uv = mesh.uv_layers.new(name='UV0')
    for f, coords in zip(mesh.polygons, tiles):
        f.material_index=int(f.index>=len(faces))
        f.use_smooth=True
        for corner, xy in zip(f.loop_indices, coords):
            uv.data[corner].uv = xy
    mesh.update()
    assert all(f.normal.y*sign < 0 for f in list(mesh.polygons)[:len(faces)])
    plate = bpy.data.objects.new('Dorsal', mesh)
    bpy.context.scene.collection.objects.link(plate)
    plate.vertex_groups.new(name='hand').add(list(range(len(xyz))),1.,'REPLACE')
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    plate.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.join()
    return len(faces)
