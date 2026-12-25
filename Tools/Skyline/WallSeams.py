"""Cut overlapping front surfaces before UV projection. World units are cm."""
import numpy as np
from collections import defaultdict

def triangles(mesh):
    mesh.calc_loop_triangles()
    items=mesh.loop_triangles
    verts=np.empty(3*len(mesh.vertices),'f')
    mesh.vertices.foreach_get('co',verts)
    indices=np.empty(3*len(items),'i')
    items.foreach_get('vertices',indices)
    polys=np.empty(len(items),'i')
    items.foreach_get('polygon_index',polys)
    return verts.reshape(-1,3)[indices.reshape(-1,3)],polys

def candidates(t):
    # Sweep along the projected horizontal axis within parallel plane buckets.
    # Use two staggered buckets so a depth-bin boundary can't hide a seam.
    cross=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0])
    length=np.linalg.norm(cross,axis=1)
    normals=cross/np.maximum(length[:,None],1.e-12)
    main=np.argmax(abs(normals),axis=1)
    low=t.min(axis=1)
    high=t.max(axis=1)
    for axis in range(3):
        a,b=(axis+1)%3,(axis+2)%3
        ids=np.flatnonzero((length>.25)&(main==axis))
        if not ids.size:continue
        # For angled doors, include the two slopes in the bucket address.
        slopes=np.rint(normals[ids]*1000).astype('int64')
        depth=(t[ids,0]*slopes).sum(axis=1)/1000
        orientation=(slopes[:,axis]<0)*5000000+slopes[:,a]*2048+slopes[:,b]
        for offset in (0,.5):
            key=orientation*10000000+np.floor(depth*2+offset).astype('int64')
            order=np.lexsort((low[ids,a],key))
            idx=ids[order]
            group=key[order]
            start=low[idx,a]
            for lo in range(0,len(idx),16000):
                # Binary search the end of each local interval in one batch.
                # Monotonic group numbers keep unrelated planes disjoint.
                if lo==0:
                    seq=np.cumsum(np.r_[True,group[1:]!=group[:-1]])*1.e6
                    position=seq+start
                sl=slice(lo,lo+16000)
                end=np.searchsorted(position,seq[sl]+high[idx[sl],a]-.0001)
                prev=np.arange(lo+1,lo+1+len(end))
                counts=np.maximum(0,end-prev)
                i=np.repeat(prev-1,counts)
                if not len(i):continue
                j=np.arange(len(i))+np.repeat(prev+counts-np.cumsum(counts),counts)
                x,y=idx[i],idx[j]
                keep=(group[i]==group[j])&(low[x,b]<high[y,b]-.0001)&(low[y,b]<high[x,b]-.0001)
                if offset:
                    keep&=np.floor(depth[order[i]]*2)!=np.floor(depth[order[j]]*2)
                x,y=x[keep],y[keep]
                if not len(x):continue
                # Reject edge contacts, real corners and sloped intersections.
                keep=np.max(abs(normals[x]-normals[y]),axis=1)<.0003
                x,y=x[keep],y[keep]
                distances=((t[x]-t[y,0,None,:])*normals[y,None,:]).sum(axis=2)
                keep=np.max(abs(distances),axis=1)<.012
                x,y=x[keep],y[keep]
                distances=((t[y]-t[x,0,None,:])*normals[x,None,:]).sum(axis=2)
                keep=np.max(abs(distances),axis=1)<.012
                x,y=x[keep],y[keep]
                # Strict separating-axis test in projection.
                for rev in (False,True):
                    f,g=(y,x) if rev else (x,y)
                    m=t[f]
                    w=t[g]
                    sign=np.sign(normals[f,axis])[:,None]
                    keep=np.ones(len(f),bool)
                    for k in range(3):
                        edge=m[:,(k+1)%3]-m[:,k]
                        delta=w-m[:,k,None,:]
                        side=sign*(edge[:,a,None]*delta[:,:,b]-edge[:,b,None]*delta[:,:,a])
                        keep&=side.max(axis=1)>.0005
                    x,y=x[keep],y[keep]
                for u,v in zip(x.tolist(),y.tolist()):
                    yield u,v,a,b

def subtract(poly,mask,a,b):
    # Partition the subject by each half-plane. Only the final intersection
    # is discarded, so both exposed returns of a partial overlap survive.
    outside=[]
    for k in range(3):
        p=mask[k]
        q=mask[(k+1)%3]
        dx,dy=q[a]-p[a],q[b]-p[b]
        def signed(v):return dx*(v[b]-p[b])-dy*(v[a]-p[a])
        sign=1 if signed(mask[k-1])>0 else -1
        left=[]
        right=[]
        prev=poly[-1]
        f=sign*signed(prev)
        for v in poly:
            g=sign*signed(v)
            if f*g<0:
                mix=f/(f-g)
                w=tuple(prev[j]+mix*(v[j]-prev[j]) for j in range(3))
                left.append(w)
                right.append(w)
            if g>=0:left.append(v)
            if g<=0:right.append(v)
            prev,f=v,g
        if len(right)>=3:outside.append(right)
        if len(left)<3:break
        poly=left
    return outside

def area2(poly,a,b):
    p=poly[0]
    return abs(sum((v[a]-p[a])*(w[b]-p[b])-(v[b]-p[b])*(w[a]-p[a])
                   for v,w in zip(poly[1:],poly[2:])))

def cuts(t,base,poly):
    # Street owns the seam against the Nanite backdrop. Within each mesh
    # keep the last authored layer (trim over masonry). Ignore sub-mm slivers.
    masks=defaultdict(list)
    for i,j,a,b in candidates(t):
        if i<base and j<base:continue
        if i<base or (j>=base and i>j):i,j=j,i
        if j>=base and poly[i-base]==poly[j-base]:continue
        masks[i-base].append((j,a,b))
    result={}
    for i,cutters in masks.items():
        face=t[i+base].tolist()
        pieces=[face]
        for j,a,b in cutters:
            mask=t[j].tolist()
            remaining=[]
            for piece in pieces:
                parts=subtract(piece,mask,a,b)
                if area2(piece,a,b)-sum(area2(r,a,b) for r in parts)<.02:
                    remaining.append(piece)
                else:remaining.extend(r for r in parts if area2(r,a,b)>.0002)
            pieces=remaining
            if not pieces:break
        if len(pieces)!=1 or pieces[0] is not face:result[i]=pieces
    return result

def resolve(mesh,street=None,cloth_uv=None):
    import bmesh
    src,poly=triangles(mesh)
    base=0
    if street is not None:
        near,_=triangles(street)
        base=len(near)
        src=np.concatenate((near,src))
    change=cuts(src.astype('d'),base,poly)
    print(mesh.name,'trimmed',len(change),'overlapping triangles',flush=True)
    if not change:return
    # Retain the original closed-solid winding. Recalculating normals on the
    # cut surfaces can flip individual panels and make them vanish from play.
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bm.faces.ensure_lookup_table()
    bm.verts.ensure_lookup_table()
    removed=set(int(poly[i]) for i in change)
    old={i:bm.faces[i] for i in removed}
    lookup={}
    original=list(bm.verts)
    for i in np.flatnonzero(np.isin(poly,list(removed))):
        face=old[poly[i]]
        if i not in change:
            lookup.setdefault(face,[]).append([original[k] for k in mesh.loop_triangles[i].vertices])
            continue
        vertices={tuple(v.co):v for v in face.verts}
        for part in change[i]:
            loop=[]
            for xyz in part:
                coord=tuple(xyz)
                if coord not in vertices:
                    vertices[coord]=bm.verts.new(coord)
                    # A cut through a folded hem can create new vertices before
                    # UV assignment. Interpolate on the original cloth triangle.
                    if cloth_uv is not None and mesh.materials[face.material_index].name=='Wool':
                        from mathutils import Vector,geometry
                        tri=[original[k].co for k in mesh.loop_triangles[i].vertices]
                        uv=[Vector((*cloth_uv[tuple(q)],0)) for q in tri]
                        point=vertices[coord].co
                        cloth_uv[tuple(point)]=tuple(geometry.barycentric_transform(point,*tri,*uv))[:2]
                v=vertices[coord]
                if not loop or (loop[-1].co-v.co).length>.002:loop.append(v)
            if len(loop)>2 and (loop[-1].co-loop[0].co).length<.002:loop.pop()
            if len(loop)>=3:lookup.setdefault(face,[]).append(loop)
    added=[]
    for f in old.values():
        material=f.material_index
        loops=lookup.get(f,[])
        bm.faces.remove(f)
        for loop in loops:
            if len(set(loop))!=len(loop) or bm.faces.get(loop):continue
            new=bm.faces.new(loop)
            new.material_index=material
            new.smooth=False
            added.append(new)
    # Intersecting trim can leave strips thinner than a tenth of a millimetre.
    # Omit just these fragments before generating tangent-space UVs. Do not
    # weld nearby surfaces (particularly shutters and their hardware).
    if street is None:
        split=bmesh.ops.triangulate(bm,faces=[f for f in added if len(f.verts)>3])
        for f in set(added+split['faces']):
            if f.is_valid and 2*f.calc_area()<.01*max(e.calc_length() for e in f.edges):
                bm.faces.remove(f)
    bmesh.ops.delete(bm,geom=[e for e in bm.edges if not e.link_faces],context='EDGES')
    bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_edges],context='VERTS')
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()

def export_street(write):
    """Supply the same planar tangent at acute cut corners as at their neighbours."""
    # At a sub-pixel bevel tip, Mikk's angle weight can round to zero. Preserve
    # the UV projection and winding. Blender exposes loop tangents read-only,
    # so repair just those missing vectors in the triangulated FBX stream.
    from io_scene_fbx import export_fbx_bin as fbx
    emit=fbx.elem_data_single_float64_array
    checked=set()
    def emit_layer(elem,key,values):
        if key in (b'Tangents',b'Binormals'):
            checked.add(key)
            vectors=values.reshape(-1,3,3)
            missing=np.linalg.norm(vectors,axis=2)<1.e-4
            rows,cols=np.where(missing)
            if rows.size:
                assert np.all(missing.sum(axis=1)<=1),key
                vectors=vectors.copy()
                siblings=vectors[rows,(cols+1)%3]+vectors[rows,(cols+2)%3]
                lengths=np.linalg.norm(siblings,axis=1)
                assert np.all(lengths>1.99),key
                vectors[rows,cols]=siblings/lengths[:,None]
                values=vectors.reshape(values.shape)
                print('Repaired',len(rows),key,flush=True)
        return emit(elem,key,values)
    try:
        fbx.elem_data_single_float64_array=emit_layer
        write()
        assert len(checked)==2,'Expected both tangent layers'
    finally:
        fbx.elem_data_single_float64_array=emit

def audit(folder,names=('SM_SC_Riad','SM_SC_DustII')):
    from pathlib import Path
    layers=[]
    for name in names:
        xyz=np.fromfile(Path(folder)/(name+'.xyz'),dtype='<f4').reshape(-1,3,3)
        assert len(xyz)>0 and np.isfinite(xyz).all(),name
        layers.append(xyz)
    t=np.concatenate(layers).astype('d')
    collisions=[]
    for i,j,a,b in candidates(t):
        face=t[i].tolist()
        parts=subtract(face,t[j].tolist(),a,b)
        overlap=.5*(area2(face,a,b)-sum(area2(r,a,b) for r in parts))
        if overlap>1:
            collisions.append((overlap,i,j))
    print(len(t),'Unreal triangles,',len(collisions),'overlaps above 1 square cm')
    for area,i,j in sorted(collisions,reverse=True)[:5]:
        print(round(area,3),'cm2 at',t[i].mean(axis=0).round(1),i,j)
    def panel(triangle):
        ab,ac=triangle[1:]-triangle[0]
        longest=max(np.linalg.norm(ab),np.linalg.norm(ac),np.linalg.norm(ac-ab))
        return np.linalg.norm(np.cross(ab,ac))>=2*longest
    walls=[(area,i,j) for area,i,j in collisions if panel(t[i]) and panel(t[j])]
    print(len(walls),'overlaps between panels with minimum altitude 2 cm')
    return walls

if __name__=='__main__':
    import sys
    jobs=[(n,) for n in sys.argv[2:]] or [('SM_SC_Riad','SM_SC_DustII')]
    if any(audit(sys.argv[1],job) for job in jobs):
        raise SystemExit('Coincident panels in imported render geometry')

