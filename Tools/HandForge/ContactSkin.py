"""Project the dressed character's own hand atlas onto the articulated grip.

Landmarks in cm in NativeHand.hand_space. Each row runs from the thumb to
the little finger. Entries are base, tip and half width of the central strip
on that digit. Do not assume the source rig separates adjacent fingers.
"""
from math import tau

import numpy as np
import NativeHand


STRIPS = {
    'Variant_Cryo': (
        ((6.65, 0.5, 11.65, 9.1, 1),
         (5.55, 7, 4.05, 16.9, 1),
         (2.85, 7.5, 1.15, 18.2, 1),
         (0.35, 7.5, -1.65, 16.8, 0.9),
         (-2.55, 7, -4.15, 13.8, 0.6)),
        ((-7.35, -0.3, -11.45, 9, 0.9),
         (-5.35, 6.9, -3.45, 17.9, 1),
         (-2.65, 6.9, -0.25, 18.6, 1),
         (0.15, 6.5, 2.75, 17.3, 0.9),
         (2.55, 5.6, 4.55, 14.4, 0.7))),

    'Q3_Ranger': (
        ((6.35, 2.5, 12.55, 10.4, 1.1),
         (6.35, 9.7, 5.15, 20.4, 1.1),
         (3.05, 10, 1.55, 21.8, 1.2),
         (-0.25, 9.8, -2.05, 20.2, 1.2),
         (-3.85, 8.9, -4.95, 17.5, 0.8)),
        ((-8.35, 4.5, -13.25, 12.1, 1.1),
         (-6.75, 10.2, -4.75, 22.1, 1.1),
         (-3.65, 10.2, -0.95, 22.7, 1.1),
         (-0.45, 9.9, 2.25, 20.9, 1),
         (2.85, 8.9, 5.05, 18.4, 0.8))),

    'Q3_Visor': (
        ((6.35, 0.1, 10.65, 8, 1),
         (5.85, 7.7, 5.75, 18.4, 1),
         (2.85, 8.6, 1.15, 19.9, 1.1),
         (-0.25, 8.3, -2.55, 18.8, 1),
         (-2.95, 7.1, -5.45, 15.3, 0.7)),
        ((-7.35, -0.4, -11.35, 9.6, 1),
         (-7.25, 7.7, -5.65, 18.9, 1),
         (-4.35, 8.3, -1.95, 20.4, 1.1),
         (-1.25, 7.7, 2.35, 19, 0.9),
         (1.25, 6.6, 5.35, 14.8, 0.7))),

    'CS_CT': (
        ((3.85, 0.8, 9.95, 8.7, 1),
         (4.45, 9.2, 3.95, 17.5, 0.9),
         (2.15, 9.5, 0.85, 18.7, 0.9),
         (-0.35, 9.4, -1.95, 16.9, 0.9),
         (-3.15, 7.9, -4.15, 14.8, 0.7)),
        ((-7.35, 1.4, -11.25, 9.8, 0.9),
         (-6.95, 8.7, -4.25, 18.2, 0.9),
         (-4.05, 9.2, -0.75, 18.9, 0.9),
         (-1.85, 8.8, 1.85, 17.6, 0.8),
         (1.05, 7.6, 3.95, 14.5, 0.7))),

    'CS_T': (
        ((8, 2.2, 11.65, 7.7, .58),
         (4.7, 8, 4.1, 15.3, .59),
         (2.25, 8.1, 1.1, 16.2, .65),
         (.05, 7.75, -1.9, 14.8, .56),
         (-2.25, 6.5, -3.65, 12, .42)),
        ((-8.8, 1.9, -11.75, 8, .58),
         (-5.25, 9.1, -4.3, 16.2, .58),
         (-2.85, 8.9, -1.1, 16.9, .66),
         (-.65, 8.4, 1.85, 15.2, .55),
         (1.98, 7.1, 3.65, 12.5, .42))),

    'Q3F_Trooper': (
        ((7.45, 2.6, 11.85, 9.6, 1.1),
         (6.25, 11, 7.55, 22.1, 1.1),
         (2.65, 12, 3.05, 23.1, 1.2),
         (-0.85, 11.7, -0.95, 22, 1.1),
         (-4.15, 10.3, -5.85, 18.7, 0.9)),
        ((-7.05, 2.7, -12.05, 11.2, 1),
         (-6.05, 11.3, -5.95, 22.6, 1.1),
         (-2.45, 11.7, -1.75, 23.3, 1.2),
         (1.05, 10.9, 2.95, 22.1, 1.1),
         (4.45, 10.1, 6.25, 18.6, 0.9))),

    'UT_Commando': (
        ((6.15, 0.8, 10.65, 8.7, 1.1),
         (4.55, 7.3, 3.65, 18.4, 1),
         (1.65, 7.7, 0.45, 19.4, 1.1),
         (-1.25, 7.7, -2.95, 17.8, 1),
         (-3.95, 6.6, -5.25, 14.9, 0.8)),
        ((-6.75, 0.9, -12.05, 10.7, 1),
         (-6.55, 9.2, -4.25, 19.4, 1),
         (-3.65, 8.6, -0.95, 20.5, 1.1),
         (-0.55, 8.4, 1.95, 17.9, 1),
         (2.25, 7.6, 4.45, 15.2, 0.8))),

    'UT_Xan': (
        ((8.7, 4.1, 11.8, 8.35, .66),
         (4.7, 10.9, 4.6, 19.2, .78),
         (1.9, 11.5, .9, 19.4, .71),
         (-1.22, 11.2, -2.45, 18.1, .72),
         (-3.8, 10, -5.45, 15.2, .57)),
        ((-9.8, 5, -8.65, 9.7, .66),
         (-6.1, 11.7, -1.9, 19.55, .75),
         (-3.55, 11.2, 1.3, 19.45, .68),
         (-1.35, 10.1, 3.85, 17.65, .6),
         (.73, 8.45, 4.5, 14.45, .52))),
}

PARTS = ('thumb', 'index', 'middle', 'ring', 'pinky', 'palm')


def unwrap(g, name, side):
    """Match each closed tube to the two faces of its source digit."""
    sign = 1 if side == 'R' else -1
    strips = STRIPS[name][side == 'L']
    coords, facing, ids = [], [], []
    for label, first, end, _ in g.labels:
        if label not in PARTS:
            continue
        n = {'thumb':20, 'palm':24}.get(label, 16)
        rows = (end-first)//(2*n)
        # connect() writes consecutive rectangular bands and two fan caps.
        start = g.faces[first][0]
        local = np.array(g.faces[first:end])-start
        lengths = np.array(g.verts[start:start+n*rows]).reshape(rows,n,3).mean(axis=1)
        along = np.r_[0.,np.cumsum(np.linalg.norm(np.diff(lengths,axis=0),axis=1))]
        along /= along[-1]
        if label=='palm':
            x,y,w,h,s = NativeHand.LANDMARKS[name][side=='L']
            axis = np.array([s,1.])/np.hypot(s,1.)
            origin = np.array([x,y]) - axis*h*.47
            extent = axis*h*.94
            width = w*.37
            if name=="UT_Xan":
                origin = np.array([-.45,4.3]) if side=="R" else np.array([-4.8,3.1])
                extent = np.array([1.9,4.3]) if side=="R" else np.array([2.8,4.85])
                width = 2.45
        else:
            x,y,u,v,width = strips[PARTS.index(label)]
            origin = np.array([x,y])
            extent = np.array([u-x,v-y])
        across = np.array([extent[1],-extent[0]])/np.linalg.norm(extent)
        angle = np.arange(n)*tau/n
        # The thumb curls back across the stem. Its outer surface is -side.
        front = (-1 if label=='thumb' else 1)*np.cos(angle)
        transverse = np.sin(angle)*sign
        longitudinal = along[:,None].repeat(n,axis=1)
        taper = np.ones(rows)
        taper[-3:]=(.92,.75,.55)
        strip = longitudinal[...,None]*extent + (taper[:,None]*transverse)[...,None]*width*across
        chart = origin + np.concatenate((strip.reshape(-1,2),[-extent*.019,extent*1.019]))
        depth = np.r_[np.tile(front,rows),0.,0.]
        faces = chart[local]
        exposed = name in ('CS_T','UT_Commando') and label!='palm'
        if exposed:
            # End the cropped glove at a complete loop. Keep interpolation
            # inside fabric or skin even where the original hem is diagonal.
            seam = 11 if label=='thumb' else 7
            mask = local.min(axis=1) >= seam*n
            lo,hi = ((.41,.82) if label=='thumb' else (.19,.66))
            if label=='pinky' and name=='CS_T':
                lo,hi = .09,.48
            length = np.r_[np.repeat(along,n),-.015,1.015][local]
            trim = np.where(mask[:,None], hi+(length-along[seam])*(1-hi)/(1-along[seam]),
                            length*lo/along[seam])
            faces += (trim-length)[...,None]*extent
        coords.append(faces)
        # The separate knuckle panel already carries the dorsal artwork.
        # Use the inside alone for its foundation and the tucked thumb.
        if label in ('palm','thumb') or exposed or name=='UT_Xan':
            facing.extend([-1.]*len(local))
        else:
            facing.extend(np.where(depth[local].sum(axis=1)>0, 1., -1.))
        ids.extend(range(first,end))
    assert len(ids) == 3552
    return ids, np.concatenate(coords), np.array(facing)


def transfer(g, source, name, side):
    coords, keep = NativeHand.hand_space(source,side)
    m = source.data
    polys = [p for p in m.polygons if keep[list(p.vertices)].all()]
    geom = coords[[p.vertices[:] for p in polys]]
    charts = np.array([[m.uv_layers.active.data[i].uv[:] for i in p.loop_indices] for p in polys])
    domain = np.concatenate((geom[:,:,:2],np.ones((*geom.shape[:2],1))),axis=2)
    areas = np.abs(np.linalg.det(np.concatenate((charts,np.ones((*charts.shape[:2],1))),axis=2)))
    use = (abs(np.linalg.det(domain))>1.e-4) & (areas>1.e-9)
    geom, charts, inverse = geom[use], charts[use], np.linalg.inv(domain[use])
    ids, points, facing = unwrap(g,name,side)
    # Pick the outward hit per loop. Preserve continuous UVs across source
    # triangles, keeping a face inside one chart at the cut or silhouette.
    probes = np.concatenate((points, points.mean(axis=1,keepdims=True)),axis=1)
    targets = np.concatenate((probes,np.ones((*probes.shape[:2],1))),axis=2)
    selection = []
    for i in range(0,len(ids),128):
        bary = targets[i:i+128,None] @ inverse
        height = (bary @ geom[:,:,2:3])[...,0]*facing[i:i+128,None,None]
        outside = np.maximum(0., -bary.min(axis=-1)-1.e-6)
        rank = np.where(outside>0.,-100.-outside,height)
        closest = rank.argmax(axis=1)
        # A missed ray at the silhouette must stay on the nearest edge in
        # centimetres. Barycentric distance favors unrelated large faces.
        missed = rank.max(axis=1)<-99.
        if missed.any():
            query = probes[i:i+128][missed]
            bases = geom[:,:,:2]
            edges = np.roll(bases,-1,axis=1)-bases
            delta = query[:,None,None,:]-bases
            amount = np.clip((delta*edges).sum(axis=-1)/(edges*edges).sum(axis=-1),0.,1.)
            error = delta - edges*amount[...,None]
            dist = (error*error).sum(axis=-1).min(axis=2)
            closest[missed] = dist.argmin(axis=1)
        selection.append(closest)
    hits = np.concatenate(selection)
    bary = (targets[:,:3,None,:] @ inverse[hits[:,:3]])[:,:,0,:]
    corners = (bary[:,:,None,:] @ charts[hits[:,:3]])[:,:,0,:]
    center = hits[:,3]
    # Detect remote islands even if all three vertices landed on a single
    # neighboring chart. A seam must never stretch across the body atlas.
    local = targets[:,:3] @ inverse[center]
    predicted = local @ charts[center]
    cut = ((np.max(abs(corners-predicted),axis=(1,2))>.0018) |
           (bary.min(axis=(1,2))<-.0001) |
           (np.ptp(corners,axis=1).max(axis=1)>.019))
    # A projected triangle with three valid corners can still bridge a
    # concave UV border. Find open edges of the actual atlas islands, then
    # test segment vs triangle on all four separating axes in the UV plane.
    edges = np.stack((charts,np.roll(charts,-1,axis=1)),axis=2).reshape(-1,2,2)
    reverse = ((edges[:,0,0]>edges[:,1,0]) |
               ((edges[:,0,0]==edges[:,1,0]) & (edges[:,0,1]>edges[:,1,1])))
    edges[reverse] = edges[reverse,::-1,:]
    edges, count = np.unique(edges,axis=0,return_counts=True)
    border = edges[count==1]
    lo,hi = border.min(axis=1),border.max(axis=1)
    for i in range(0,len(ids),128):
        uv = corners[i:i+128]
        maybe = ((uv.min(axis=1)[:,None]<hi) & (uv.max(axis=1)[:,None]>lo)).all(axis=-1)
        a,b = np.where(maybe & ~cut[i:i+128,None])
        tri,seg = uv[a],border[b]
        vectors = np.concatenate((np.roll(tri,1,axis=1)-tri,np.diff(seg,axis=1)),axis=1)
        normals = vectors[:,:,::-1]*[1.,-1.]
        u = normals @ tri.transpose(0,2,1)
        v = normals @ seg.transpose(0,2,1)
        overlap = np.minimum(u.max(axis=2)-v.min(axis=2),v.max(axis=2)-u.min(axis=2))
        cut[i+a[(overlap>1.e-15).all(axis=1)]] = True
    # At a cut, fit one oriented sample into the source face. Preserve
    # nonzero area for the end caps and grazing angles as well.
    def area(uv):
        edges = uv[:,1:]-uv[:,:1]
        return np.abs(np.linalg.det(edges))
    cut |= area(corners)<1.e-10
    t = local[cut]
    center_weights = np.maximum(t.mean(axis=1),.07)
    center_weights /= center_weights.sum(axis=1,keepdims=True)
    rel = t-t.mean(axis=1,keepdims=True)
    scale = np.minimum(1., .98*np.min(center_weights/np.maximum(-rel.min(axis=1),1.e-9),axis=1))
    adjusted = center_weights[:,None,:] + rel*scale[:,None,None]
    patch = charts[center[cut]]
    mapped = adjusted @ patch
    tiny = area(mapped)<1.e-10
    mapped[tiny] = (patch[tiny]*.5 + patch[tiny].mean(axis=1,keepdims=True)*.5)
    corners[cut] = mapped
    assert np.all((corners>=0.) & (corners<=1.)) and area(corners).min()>1.e-11
    print('Atlas',name,side,'seams',int(cut.sum()),'max span',np.ptp(corners,axis=1).max())
    return {i:dict(zip(g.faces[i],uv)) for i,uv in zip(ids,corners)}
