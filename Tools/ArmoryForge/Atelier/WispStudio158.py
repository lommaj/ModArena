"""Build a two-layer portable Wisp studio from an existing Wisp bake.

Set MA_ATELIER to the original stage and MA_WISP_STUDIO to a new directory.
Run in background Blender with --python-exit-code 1 -P WispStudio158.py
then -- --verify in a separate invocation. Add --render to the latter for
matched stills. The verification step needs only the packed file and report.
"""
import hashlib
import json
import os
from math import radians
from pathlib import Path
import sys

import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
import numpy as np


OUT = Path(os.environ['MA_WISP_STUDIO']).resolve()
FILE = OUT/'WispStudio.blend'
REPORT = OUT/'WispStudio.json'
LAYERS = ('Baked', 'Procedural')
PIVOT = 'Carousel • X'
METER = 'Loaded sectors'
FPS, FIRST, STEP = 60, 31, 27
RELEASE = FIRST+5*STEP
# Primary auto-releases at six, retains the six-cell cue for .18 s and
# finishes its final .4275 s rotation even after the display goes dark.
END = RELEASE+STEP+17


def cue(frame):
    if frame < FIRST:
        return 0, 0.
    index = min(5, (frame-FIRST)//STEP)
    t = min(1., ((frame-FIRST-index*STEP)/FPS)/min(.49, .95*.45))
    return (index+1 if frame < RELEASE+.18*FPS else 0), 60.*(index+t*(2.-t))


def uv_array(mesh, layer):
    data = np.empty((len(mesh.loops), 2), dtype=np.float32)
    mesh.uv_layers[layer].data.foreach_get('uv', data.ravel())
    return data


def island_trees(obj, coords):
    # Join faces across intact mesh edges only when both UV endpoints agree.
    # Geometry parts can have coincident coordinates without sharing a chart.
    mesh = obj.data
    roots = list(range(len(mesh.polygons)))
    edges = {}

    def root(i):
        while roots[i] != i:
            roots[i] = roots[roots[i]]
            i = roots[i]
        return i

    for face in mesh.polygons:
        loops = face.loop_indices
        for a, b in zip(loops, (*loops[1:], loops[0])):
            key = (mesh.loops[a].edge_index, *sorted((tuple(coords[a]), tuple(coords[b]))))
            neighbor = edges.pop(key, None)
            if neighbor is None:
                edges[key] = face.index
            else:
                roots[root(face.index)] = root(neighbor)
    charts = {}
    for tri in mesh.loop_triangles:
        charts.setdefault(root(tri.polygon_index), []).append(tri.loops[:])
    for triangles in charts.values():
        p = coords[np.asarray(triangles).ravel()]
        pts = [Vector((x, y, 0.)) for x, y in p]
        tree = BVHTree.FromPolygons(pts, [(i,i+1,i+2) for i in range(0,len(pts),3)], all_triangles=True)
        yield (obj.name, p.min(0), p.max(0), pts, tree)


def gaps(charts):
    # For disjoint triangles the shortest separation runs from a vertex to
    # the opposite triangle. Query in both directions, including within one
    # FBX, rejecting pairs by the lower bound between their bounding boxes.
    best = [float('inf')]*2
    charts.sort(key=lambda c: c[1][0])
    for i, (name, lo, hi, pts, tree) in enumerate(charts):
        for other, low, high, verts, bvh in charts[i+1:]:
            if low[0]-hi[0] > max(best):
                break
            k = int(name != other)
            if max(low[0]-hi[0], low[1]-hi[1], lo[1]-high[1]) >= best[k]:
                continue
            best[k] = min(best[k], min(bvh.find_nearest(v)[3] for v in pts),
                          min(tree.find_nearest(v)[3] for v in verts))
    assert np.isfinite(best).all() and min(best) > 0, best
    return dict(min_gap_px=min(best), body_to_carousel_px=best[1], same_mesh_gap_px=best[0])


def coverage(parts, width, height):
    # Top-left ownership gives a shared triangle edge exactly one sample.
    # Small triangles remain in the continuous area and distance reports
    # even when they do not span any texel center.
    atlas = np.zeros((height,width), dtype=np.uint16)
    charts, per_part = [], {}
    for obj in parts:
        mesh = obj.data
        mesh.calc_loop_triangles()
        uv = uv_array(mesh, 0).astype(np.float64)*(width,height)
        assert (uv >= 0).all() and (uv <= (width,height)).all()
        charts.extend(island_trees(obj,uv))
        tris = uv[[t.loops[:] for t in mesh.loop_triangles]]
        base, peak = np.ceil(tris.min(1)-.5).astype(int), np.floor(tris.max(1)-.5).astype(int)
        u, v = tris[:,1]-tris[:,0], tris[:,2]-tris[:,0]
        area = u[:,0]*v[:,1]-u[:,1]*v[:,0]
        assert np.min(abs(area))>0, 'Degenerate UV0 face'
        before = int(atlas.sum())
        for tri,(x0,y0),(x1,y1),sign in zip(tris,base,peak,area):
            if x1 < x0 or y1 < y0:
                continue
            x = np.arange(x0,x1+1)+.5
            y = np.arange(y0,y1+1)[:,None]+.5
            inside = True
            a,b,c = tri if sign>0 else tri[::-1]
            for (ax,ay),(bx,by) in ((a,b),(b,c),(c,a)):
                dx,dy = bx-ax,by-ay
                cross = dx*(y-ay)-dy*(x-ax)
                inside = inside & (cross>=0 if dy>0 or (dy==0 and dx<0) else cross>0)
            atlas[y0:y1+1,x0:x1+1] += inside
        per_part[obj.name] = dict(area_px=float(abs(area).sum()/2), samples=int(atlas.sum())-before)
    occupied = int(np.count_nonzero(atlas))
    overlap = int(np.count_nonzero(atlas>1))
    assert not overlap, ('overlapping UV0 samples',overlap)
    edge = min(min(*lo, width-hi[0], height-hi[1]) for _,lo,hi,_,_ in charts)
    return dict(resolution=[width,height], covered_px=occupied, percent=100*occupied/atlas.size,
                overlap_px=overlap, islands=len(charts), border_px=float(edge), parts=per_part, **gaps(charts))


def meter(material, channel, tint):
    # Recreate ImportRig158.charge_meter(6) for the studio only. The six
    # repeated UV1 values are addresses, never part of the UV0 packing test.
    tree = material.node_tree
    tree.nodes.clear()
    def node(kind,x,y=0):
        n = tree.nodes.new('ShaderNode'+kind)
        n.location=(x,y)
        return n
    link = tree.links.new
    uv = node('UVMap',-1270)
    uv.uv_map = channel
    split = node('SeparateXYZ',-1060)
    link(uv.outputs[0],split.inputs[0])
    threshold = node('Math',-850)
    threshold.operation='MULTIPLY_ADD'
    link(split.outputs[0],threshold.inputs[0])
    threshold.inputs[1].default_value=6.
    threshold.inputs[2].default_value=-.5
    count=node('Value',-850,200)
    count.name=count.label=METER
    delta=node('Math',-630)
    delta.operation='SUBTRACT'
    delta.use_clamp=True
    link(count.outputs[0],delta.inputs[0])
    link(threshold.outputs[0],delta.inputs[1])
    gain=node('MapRange',-410)
    gain.inputs['To Min'].default_value=.05
    gain.inputs['To Max'].default_value=2.8
    link(delta.outputs[0],gain.inputs[0])
    main=node('BsdfPrincipled',-180,320)
    main.inputs['Base Color'].default_value=(*(v*.055 for v in tint),1.)
    main.inputs['Metallic'].default_value=.65
    main.inputs['Roughness'].default_value=.25
    main.inputs['Emission Color'].default_value=(*tint,1.)
    link(gain.outputs[0],main.inputs['Emission Strength'])
    link(main.outputs[0],node('OutputMaterial',170,320).inputs[0])
    return count.outputs[0]


def animate(scene, parts, count, axis):
    scene.render.fps=FPS
    scene.render.fps_base=1.
    scene.frame_start,scene.frame_end=1,END
    pivot=bpy.data.objects.new(PIVOT,None)
    scene.collection.objects.link(pivot)
    pivot.location=(17.38,0,axis)
    pivot.rotation_mode='XYZ'
    for action in parts:
        action.parent=pivot
        action.matrix_parent_inverse=Matrix.Translation(-pivot.location)
    for f in range(1,END+1):
        # UE uses +60 about X. The export reflects Y, so the matching
        # Blender rotation has the opposite sign at every partial turn.
        pivot.rotation_euler.x=-radians(cue(f)[1])
        pivot.keyframe_insert(data_path='rotation_euler',index=0,frame=f)
    for f in (1,*range(FIRST,RELEASE+1,STEP),RELEASE+11):
        count.default_value=cue(f)[0]
        count.keyframe_insert(data_path='default_value',frame=f)
        label='Rest' if f==1 else 'Release • 6' if f==RELEASE else 'Clear' if f>RELEASE else f'Load {cue(f)[0]}'
        scene.timeline_markers.new(label,frame=f)
    for item,interpolation in [(pivot,'LINEAR'),(count.id_data,'CONSTANT')]:
        curves=item.animation_data.action.layers[0].strips[0].channelbags[0].fcurves
        for curve in curves:
            for point in curve.keyframe_points:
                point.interpolation=interpolation
            curve.update()
    scene.frame_set(1)

def studio(scene, wisp):
    wisp.forge.configure_cycles(scene,samples=16,use_gpu=False)
    scene.cycles.use_denoising=True
    scene.world=bpy.data.worlds.new('Wisp studio')
    scene.world.color=(.044,.068,.115)
    scene.render.resolution_x,scene.render.resolution_y=1280,720
    scene.render.resolution_percentage=100
    scene.render.filepath='//renders/'
    for key,eye,size,power,rgb in [
            ('Warm key',(35,36,47),37,45000,(1.,.9,.81)), ('Rim',(27,-35,21),30,62000,(.64,.82,1.)),
            ('Tail',(-35,16,14),23,21000,(.96,.98,1.)), ('Bounce',(13,18,-48),27,13000,(.82,.93,1.)),
            ('Nose',(76,-12,9),21,18000,(.98,.83,.64))]:
        light=bpy.data.lights.new(key,'AREA')
        o=bpy.data.objects.new(key,light)
        scene.collection.objects.link(o)
        o.location=eye
        o.rotation_euler=(Vector((25,0,0))-o.location).to_track_quat('-Z','Y').to_euler()
        light.energy,light.size,light.color=power,size,rgb
    for key,eye,target,lens,scale in [
            ('Detail',(31,41,16),(17,0,-1),60,None),('Tail readout',(-79,0,-1),(0,0,-1),0,26),
            ('Profile',(18,145,-5),(18,0,-5),0,56),('Player',None,None,0,None),
            ('Overview',(-29,69,21),(16,0,-5.8),42,None)]:
        cam=bpy.data.objects.new(key,bpy.data.cameras.new(key))
        scene.collection.objects.link(cam)
        cam.data.clip_start=.1
        if eye is None:
            wisp.pose_camera(cam,True)
        else:
            wisp.forge.point_camera(cam,eye,target,lens,scale)
        scene.camera=cam
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                view=area.spaces.active
                view.overlay.show_overlays=False
                view.region_3d.view_perspective='CAMERA'
                view.shading.color_type='TEXTURE'


def digest(data):
    return hashlib.sha256(data).hexdigest()


def build():
    root=Path(os.environ['MA_ATELIER']).resolve()
    assert root != OUT and not FILE.exists(), 'Use a fresh studio destination outside the input stage'
    sys.dont_write_bytecode=True
    sys.path.insert(0,str(Path(__file__).resolve().parent))
    import Wisp158 as wisp
    baked,source=(root/f'Wisp{name}.blend' for name in ('Baked','Source'))
    bpy.ops.wm.open_mainfile(filepath=str(baked),load_ui=False)
    scene=bpy.context.scene
    scene.name='Wisp • Circuit'
    names=['SM_Wisp158','SM_Wisp158_Action']
    parts=[bpy.data.objects[n] for n in names]
    with bpy.data.libraries.load(str(source),link=False) as (_,dst):
        dst.objects=names.copy()
    originals=dst.objects
    # Appending keeps a hidden weak path back to the source library for
    # Blender's "reuse local data" feature. Make these datablocks native
    # before discarding unused originals so even a dependency scan is clean.
    for blocks in (bpy.data.meshes,bpy.data.materials,bpy.data.images):
        for block in list(blocks):
            if block.library_weak_reference:
                name=block.name
                local=block.copy()
                block.user_remap(local)
                block.use_fake_user=False
                block.name='Unused '+name
                local.name=name
    assert len(scene.view_layers)==1
    scene.view_layers[0].name=LAYERS[0]
    scene.view_layers.new(LAYERS[1])
    for label,objects in zip(LAYERS,(parts,originals)):
        group=bpy.data.collections.new(label)
        scene.collection.children.link(group)
        for o in objects:
            for old in list(o.users_collection):
                old.objects.unlink(o)
            group.objects.link(o)
    for layer in scene.view_layers:
        for label in LAYERS:
            layer.layer_collection.children[label].exclude=layer.name!=label
    for body,raw in zip(parts,originals):
        raw.name='Source '+body.name
        a,b=body.data,raw.data
        assert body.matrix_world==raw.matrix_world==Matrix.Identity(4)
        assert [tuple(v.co) for v in a.vertices]==[tuple(v.co) for v in b.vertices]
        assert [x.vertex_index for x in a.loops]==[x.vertex_index for x in b.loops]
        assert np.array_equal(uv_array(a,0),uv_array(b,0)), 'Unmatched source atlas'
    stock,raw=parts[0].data,originals[0].data
    ion=stock.materials['Ion']
    tagged=next(i for i,m in enumerate(raw.materials) if m.name.partition('.')[0]=='Ion')
    raw.materials[tagged]=ion
    if len(raw.uv_layers)==1:
        raw.uv_layers.new(name=stock.uv_layers[1].name,do_init=False)
        raw.uv_layers[1].data.foreach_set('uv',uv_array(stock,1).ravel())
        raw.uv_layers.active_index=0
        raw.uv_layers[0].active_render=True
    assert raw.uv_layers[1].name==stock.uv_layers[1].name
    sectors=wisp.meter_uv(parts[0])
    assert wisp.meter_uv(originals[0])==sectors and sectors['sectors']==6
    # The pre-export native meshes still contain quads and n-gons.
    sectors['polygons']=sectors.pop('triangles')
    sectors['triangles']=[0]*6
    for poly in stock.polygons:
        if stock.materials[poly.material_index]==ion:
            row=int(stock.uv_layers[1].data[poly.loop_start].uv.x*6)
            sectors['triangles'][row]+=poly.loop_total-2
    images=[n.image for n in stock.materials[0].node_tree.nodes if n.type=='TEX_IMAGE']
    maps={Path(img.filepath).stem:img for img in images}
    assert set(maps)=={'BaseColor','Normal','ORM','Emissive'}, list(maps)
    for name,img in maps.items():
        image=root/'textures'/(name+'.png')
        if not img.packed_file:
            img.filepath=str(image)
            img.reload()
            img.pack()
        assert img.packed_file.data==image.read_bytes(),name
    sizes={tuple(img.size) for img in images}
    assert len(sizes)==1
    atlas=coverage(parts,*sizes.pop())
    print('UV0',atlas,flush=True)
    studio(scene,wisp)
    animate(scene,(parts[1],originals[1]),meter(ion,stock.uv_layers[1].name,wisp.ION),wisp.AXIS)
    bpy.data.orphans_purge(do_recursive=True)
    packed={}
    for img in bpy.data.images:
        if img.source!='FILE':
            continue
        if not img.packed_file:
            img.pack()
        assert img.packed_file and min(img.size)>0 and img.has_data, img.name
        packed[img.name]=digest(img.packed_file.data)
        img.filepath_raw='//textures/'+Path(img.filepath).name
    scene['Guide']='Switch Baked / Procedural view layers. Choose Overview, Detail, Player, Tail readout or Profile. Scrub frames 1–210 for the primary load and release.'
    report=dict(sources={p.name:digest(p.read_bytes()) for p in (source,baked)},packed=packed,
                uv0=atlas,uv1=sectors,axis=wisp.AXIS,frames=END,fps=FPS,blender_step_deg=-60)
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(FILE),compress=True,relative_remap=False)
    REPORT.write_text(json.dumps(report,indent=2,allow_nan=False))


def verify():
    report=json.loads(REPORT.read_text())
    bpy.ops.wm.open_mainfile(filepath=str(FILE),load_ui=False)
    scene=bpy.context.scene
    assert not bpy.data.libraries
    assert not bpy.utils.blend_paths(absolute=True,packed=False), bpy.utils.blend_paths(absolute=True,packed=False)
    images={}
    for img in bpy.data.images:
        if img.source=='FILE':
            assert img.packed_file and min(img.size)>0 and img.has_data, img.name
            images[img.name]=digest(img.packed_file.data)
    assert images==report['packed']
    for layer in scene.view_layers:
        assert set(o.name for o in layer.objects if o.type=='MESH')=={
            ('Source ' if layer.name==LAYERS[1] else '')+'SM_Wisp158'+suffix for suffix in ('','_Action')}
    meter_tree=bpy.data.materials['Ion'].node_tree
    graph=bpy.context.evaluated_depsgraph_get()
    center=Matrix.Translation((0,0,report['axis']))
    reflect=Matrix.Diagonal((1.,-1.,1.,1.))
    for f in range(1,END+1):
        scene.frame_set(f)
        cells,angle=cue(f)
        actual=meter_tree.evaluated_get(graph).nodes[METER].outputs[0].default_value
        assert actual==cells,(f,cells,actual,meter_tree.nodes[METER].outputs[0].default_value)
        expected=center @ reflect @ Matrix.Rotation(radians(angle),4,'X') @ reflect @ center.inverted()
        for layer in scene.view_layers:
            layer.update()
            for obj in layer.objects:
                if obj.type!='MESH':
                    continue
                pose=expected if obj.name.endswith('_Action') else Matrix.Identity(4)
                np.testing.assert_allclose(obj.matrix_world,pose,atol=.00002,rtol=0)
    print('Reopened with no external dependencies. Both layer transforms and all six load states verified.',flush=True)
    if '--render' in sys.argv:
        scene.cycles.samples=10
        if '--gpu' in sys.argv:
            prefs=bpy.context.preferences.addons['cycles'].preferences
            prefs.compute_device_type='OPTIX'
            prefs.get_devices()
            for d in prefs.devices:
                d.use=d.type=='OPTIX'
            scene.cycles.device='GPU'
        for key,f in [('Overview',1),('Detail',FIRST+7),('Player',FIRST+60),('Tail readout',RELEASE)]:
            scene.camera=scene.objects[key]
            scene.frame_set(f)
            for label in LAYERS:
                for layer in scene.view_layers:
                    layer.use=layer.name==label
                bpy.context.window.view_layer=scene.view_layers[label]
                scene.render.filepath=str(OUT/f'{label}-{key.replace(" ","")}.png')
                bpy.ops.render.render(write_still=True)


if __name__=='__main__':
    import contextlib
    import traceback
    OUT.mkdir(exist_ok=True,parents=True)
    check='--verify' in sys.argv
    with (OUT/('verify.log' if check else 'build.log')).open('w',buffering=1) as log, contextlib.redirect_stdout(log):
        try:
            verify() if check else build()
            print('PASS')
        except Exception:
            traceback.print_exc(file=log)
            raise
