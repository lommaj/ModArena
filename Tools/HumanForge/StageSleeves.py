"""Prepare independent Rook elbow joints. Run StageSleeves.ps1 after Build.ps1.
Uses the clothed control mesh and its own Reference.fbx, without modifying either.
"""
from collections import Counter
from dataclasses import dataclass
from hashlib import sha256
import json
from math import cos, sin, atan2, radians, tau
from pathlib import Path
import traceback

import bpy
from mathutils import Vector, Quaternion
from mathutils.bvhtree import BVHTree

SOURCE = Path(__file__).resolve().parents[2] / 'Saved' / 'HumanForge'
OUTPUT = SOURCE / 'Sleeves'
LOG = OUTPUT / 'Build.log'


def log(text):
    with LOG.open('a') as stream:
        print(text, file=stream)


@dataclass
class Vertex:
    p: Vector
    n: Vector
    uv: Vector
    weights: dict


def read_original():
    bones = {r[0]: Vector(tuple(map(float, r[1:]))) for r in
             map(str.split, (SOURCE/'Pose.txt').read_text().splitlines())}
    assert len(bones) == 89
    vertices = []
    with (SOURCE/'Rook.mesh').open() as stream:
        nv, nf, slots = map(int, next(stream).split())
        labels = [next(stream).split()[0] for _ in range(slots)]
        assert labels == 'Skin Eyes Hair Brows Jacket Denim Boots Harness Band Reflector'.split()
        for _ in range(nv):
            v = next(stream).split()
            p, n, uv = (Vector(tuple(map(float, a))) for a in (v[1:4], v[4:7], v[7:9]))
            weights = dict(zip(v[10::2], map(float, v[11::2])))
            assert len(weights) == int(v[9]) and set(weights) <= bones.keys()
            vertices.append(Vertex(p,n,uv,weights))
        faces = [tuple(map(int,next(stream).split())) for _ in range(nf)]
        assert nf == 36586 and nv == 22492
    return bones, labels, vertices, faces


def key(p):
    return tuple(round(x, 4) for x in p)


def between(vertices, faces):
    result = {}
    for side in 'lr':
        distal = {'lowerarm_'+side, 'hand_'+side}
        mass = [sum(v.weights.get(b,0.) for b in distal) for v in vertices]
        result[side] = sum(max(mass[a],mass[b],mass[c]) > .0001 and
                           min(mass[a],mass[b],mass[c]) < .9999 for a,b,c,_ in faces)
    return result


def split(bones, labels, vertices, faces, side):
    upper, forearm, hand = [b+'_'+side for b in ('upperarm','lowerarm','hand')]
    center = bones[forearm]
    proximal = (center-bones[upper]).normalized()
    distal = (bones[hand]-center).normalized()
    axis = (proximal+distal).normalized()
    hinge = proximal.cross(distal).normalized()
    fabric = labels.index('Jacket')
    # Cut perpendicular to the bisector in bind space. Retain the original
    # UVs, normals and seam duplicates at each cut and beyond the elbow.
    contours = {-1:{}, 1:{}}
    distance = [(v.p-center).dot(axis) for v in vertices]
    nearby = [(v.p-center).length < 13 for v in vertices]
    boundary = {-1:-3., 1:2.5}
    retained, cache = [], {}

    def intersect(a, b, sign):
        a,b = sorted((a,b))
        if (a,b,sign) not in cache:
            t = (boundary[sign]-distance[a])/(distance[b]-distance[a])
            va,vb = vertices[a],vertices[b]
            p = va.p.lerp(vb.p,t)
            contours[sign][key(p)] = p
            row = Vertex(p,va.n.lerp(vb.n,t).normalized(),va.uv.lerp(vb.uv,t),
                         {forearm if sign>0 else upper:1.})
            cache[a,b,sign] = len(vertices)
            vertices.append(row)
        return cache[a,b,sign]

    owned = {}
    for face in faces:
        ids = face[:3]
        if face[3] != fabric or not any(nearby[i] for i in ids):
            retained.append(face)
            continue
        for sign in (-1,1):
            out = []
            for a,b in zip((ids[-1],*ids[:2]),ids):
                outside = (distance[b]-boundary[sign])*sign >= 0
                if outside != ((distance[a]-boundary[sign])*sign >= 0):
                    out.append(intersect(a,b,sign))
                if outside:
                    out.append(b)
                    assert owned.setdefault(b,sign) == sign
            for j in range(2,len(out)):
                retained.append((out[0],out[j-1],out[j],fabric))

    # Keep the hand blend and the entire shoulder. Only the weights which
    # cross this elbow are reassigned to its respective rigid sleeve.
    for i, v in enumerate(vertices[:len(distance)]):
        w = v.weights
        # The original low wrist vertices pick up the waist blend because
        # both are at hip height. Preserve only the two distal influences.
        if (forearm in w or hand in w) and ('spine_01' in w or 'pelvis' in w):
            assert distance[i] > 15.
            total = w.get(forearm,0.)+w.get(hand,0.)
            assert total > .8
            v.weights = {b:m/total for b,m in w.items() if b in (forearm,hand)}
            continue
        if i not in owned and not (upper in w and forearm in w):
            continue
        sign = owned.get(i, 1 if distance[i]>0 else -1)
        if sign < 0:
            assert hand not in w
            w[upper] = w.get(upper,0.)+w.pop(forearm,0.)
        else:
            assert w.keys() <= {upper,forearm,hand}
            w[forearm] = w.get(forearm,0.)+w.pop(upper,0.)

    def cap(sign):
        # Both parts are closed individually. The layered padded joint has
        # concentric but unequal radii, so no two matching faces are coplanar.
        bone = upper if sign < 0 else forearm
        normal = axis*(-sign)
        horizontal, vertical = hinge, normal.cross(hinge)
        points = list(contours[sign].values())
        assert len(points) >= 24
        points.sort(key=lambda p: atan2((p-center).dot(vertical),(p-center).dot(horizontal)))
        rays = [(p-center-normal*(p-center).dot(normal)).normalized() for p in points]
        n = len(points)
        ring = list(points)
        sections = []
        # Start at the exact cloth edge, gather to a raised piping seam and
        # finish with a rounded dark inset. Both sides reuse the kit's paints.
        size = 1. if sign < 0 else .94
        for height,radius,finish in (
            (-2.10,6.84,'Harness'),(-1.78,6.99,'Harness'),(-1.29,6.95,'Band'),
            (-1.08,6.69,'Harness'),(-.91,6.53,'Harness'),(0,6.57,'Harness'),
            (1.32,6.45,'Harness'),(2.37,6.11,'Harness'),(3.3,5.67,'Harness'),
            (4.12,5.10,'Harness'),(4.64,4.66,'Harness'),(4.93,4.44,'Band'),
            (5.38,3.86,'Harness'),(5.76,3.18,'Harness'),(6.10,2.35,'Harness'),
            (6.36,1.45,'Harness'),(6.43,1.10,'Band'),(6.51,.68,'Harness')):
            next_ring = [center+(normal*height+r*radius)*size for r in rays]
            for j in range(n):
                a,b,c,d = ring[j-1],ring[j],next_ring[j],next_ring[j-1]
                sections.extend(((a,b,c,finish),(a,c,d,finish)))
            ring = next_ring
        for j in range(n):
            sections.append((ring[j-1],ring[j],center+normal*(6.54*size),'Harness'))
        # Weld the new facets for smooth shading. The boundary itself has
        # separate normals for the piping and for the textured coat.
        normals = {}
        for a,b,c,_ in sections:
            face_n = (b-a).cross(c-a)
            assert face_n.length > .00001
            for p in (a,b,c):
                normals.setdefault(key(p),Vector((0,0,0)))
                normals[key(p)] += face_n.normalized()
        ids = {}
        cap_faces = []
        for a,b,c,finish in sections:
            for p in (a,b,c):
                k = key(p)
                if k in ids:
                    continue
                uv = Vector((.5+(p-center).dot(horizontal)/24,.5+(p-center).dot(vertical)/24))
                ids[k] = len(vertices)
                vertices.append(Vertex(p,normals[k].normalized(),uv,{bone:1.}))
            tri = tuple(ids[key(p)] for p in (a,b,c))
            retained.append((*tri,labels.index(finish)))
            cap_faces.append(tri)
        # Every cap edge must be paired with the opposite directed edge,
        # including the original jacket UV seam after geometric welding.
        edges = Counter()
        for a,b,c,k in retained:
            if k not in (fabric,labels.index('Harness'),labels.index('Band')):
                continue
            if (vertices[a].p-center).length > 18:
                continue
            aa,bb,cc = (key(vertices[i].p) for i in (a,b,c))
            edges.update(((aa,bb),(bb,cc),(cc,aa)))
        for tri in cap_faces:
            a,b,c = [key(vertices[i].p) for i in tri]
            for edge in ((a,b),(b,c),(c,a)):
                assert edges[edge] == edges[edge[::-1]] == 1, (side,bone,edge,edges[edge],edges[edge[::-1]])
        local = [vertices[i].p-center for i in ids.values()]
        remap = {i:j for j,i in enumerate(ids.values())}
        tree = BVHTree.FromPolygons(local, [[remap[i] for i in tri] for tri in cap_faces], all_triangles=True)
        return tree,normal,n

    first,last = cap(-1),cap(1)
    # Rotate the lower shell through 29 synthetic flexion poses. Cast a
    # fixed spherical field in the elbow frame, testing each shell's exposed
    # half-space independently. The other half may not hide missing faces.
    clearance = 100.
    casts = 0
    for bend in range(-30,111,5):
        q = Quaternion(hinge,radians(bend))
        for radial in range(48):
            angle = radial*tau/48
            for tree, direction, _ in (first,last):
                frame = q if tree is last[0] else Quaternion()
                for k in range(-8,9):
                    tilt = radians(k*10)
                    ray = axis*sin(tilt)+(hinge*cos(angle)+axis.cross(hinge)*sin(angle))*cos(tilt)
                    if ray.dot(frame @ direction)<0:
                        continue
                    _,_,face,d = tree.ray_cast(Vector((0,0,0)),frame.inverted() @ ray)
                    assert face is not None and d>5.51, (side,bend,d)
                    clearance = min(clearance,d)
                    casts += 1
    faces[:] = retained
    log(f'{side} seams {first[2]}/{last[2]}, minimum radial closure {clearance:.3f} cm, {casts} rays')
    return dict(seam_edges=[first[2],last[2]],minimum_radius_cm=round(clearance,4),rays=casts)


def main():
    bones, labels, vertices, faces = read_original()
    before = between(vertices,faces)
    assert before == dict(l=277,r=277), before
    report = {side:split(bones,labels,vertices,faces,side) for side in 'lr'}
    after = between(vertices,faces)
    assert not any(after.values()), after
    used = sorted({i for a,b,c,_ in faces for i in (a,b,c)})
    remap = {k:v for v,k in enumerate(used)}
    counts = Counter()
    with (OUTPUT/'Rook.mesh').open('w') as stream:
        print(len(used),len(faces),len(labels),file=stream)
        for label in labels:
            print(label,.5,.5,.5,file=stream)
        for i in used:
            v = vertices[i]
            assert .999 < v.n.length < 1.001
            weights = [(name,w) for name,w in sorted(v.weights.items()) if w>0]
            assert abs(sum(w for _,w in weights)-1)<.00001 and all(b in bones for b,_ in weights)
            print(weights[0][0], *(round(x,7) for x in (*v.p,*v.n,*v.uv)), len(weights),
                  *(a for pair in weights for a in pair),file=stream)
        for a,b,c,k in faces:
            p,q,r = (vertices[i].p for i in (a,b,c))
            assert (q-p).cross(r-p).length>.000001
            counts[labels[k]] += 1
            print(remap[a],remap[b],remap[c],k,file=stream)
    report.update(before=before,after=after,vertices=len(used),triangles=len(faces),sections=counts,
                  source=sha256((SOURCE/'Rook.mesh').read_bytes()).hexdigest(),
                  output=sha256((OUTPUT/'Rook.mesh').read_bytes()).hexdigest())
    (OUTPUT/'Report.json').write_text(json.dumps(report,indent=2))
    log(f'ROOK sleeves vertices={len(used)} triangles={len(faces)} crossing={before} -> {after}')


if __name__ == '__main__':
    if not bpy.app.background:
        raise RuntimeError('Use StageSleeves.ps1 in a new background process.')
    OUTPUT.mkdir(exist_ok=True)
    LOG.write_text('')
    try:
        main()
    except Exception:
        log(traceback.format_exc())
        raise
