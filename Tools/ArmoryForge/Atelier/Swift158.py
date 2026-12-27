"""Build Swift r03 in background Blender with MA_ATELIER set outside Content.
Options --study (fit/lighting), --review (existing bake), --audit (existing FBX).
Use --refit <approved folder> for the same atlas and byte-identical FBXs.
Use --space-cells <PT115 folder> to spread the lamps across the same recess.
"""
import hashlib
import json
import os
import shutil
from math import radians, tan, sin, cos, tau, atan2
from pathlib import Path
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import HeroWeapons157 as forge
import Glacier158 as studio
from SwiftFinish158 import surface
from Pulse158 import fastener
from Vortex158 import connected

# --refit reuses an existing UV atlas. The reviewed source and exports must
# travel together, as matching bounds and face counts cannot prove UV identity.
REFIT_INPUTS = {
    "SwiftSource.blend": "aa12d52504b4baf60f36ee1cdba534971385f5ef57f5cd8881463bf3adbf0df4",
    "fbx/SM_Swift158.fbx": "fa6ed9a2cc02463ea5dda3b5bab6196d6a838a7b45c5f77daefaeec103e48dcd",
    "fbx/SM_Swift158_Action.fbx": "5bfb841a20c5c9adb25605b016cbb252ce6946f0614b4229784ade96841bd982",
    "fbx/SM_Swift158_Right.fbx": "0a2fcc7e82d17014d8f6ddd2249dbc7ee61370d2f7520fe6bfb8735dc9f3d470",
}


def check_refit(folder):
    for name, expected in REFIT_INPUTS.items():
        if hashlib.sha256((folder / name).read_bytes()).hexdigest() != expected:
            raise ValueError(f"Swift r03 refit input changed: {name}")


ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Swift158'
STUDY = '--study' in sys.argv
ION=(1.,.34191,.03434)
GLOW='ff9e34'
SOCKETS=dict(grip_r=(1,0,-8),grip_l=(18,0,-5),muzzle=(45,0,.87))
SUFFIXES=('','_Action','_Right')


def palette():
    forge.MAT_DEFS.update({
        'Stream': ((.131,.611,.502),.298,.139,.318,(.321,.741,.657),3,(1,2,3),(0,0,0),0,.026,'paint'),
        'Fin': ((.415,.882,.722),.16,.167,.294,(.621,.988,.877),2,(1,1,1),(.114,.497,.272),.191,.023,'paint'),
        'Mint': ((.59,1.,.864),.135,.175,.226,(.792,.991,.839),2,(1,1,1),(.38,1.,.733),1.292,.014,'glass'),
        'Chalk': ((.848,.801,.696),.166,.234,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Chalk','Stream','Fin','Char','Coal','Gunmetal','DarkSteel','Black','BlackRubber'):
        surface(mats[name])
    return mats


def slide_tab(t):
    return Matrix.Translation((-2.*t,0,0))


def handle(b):
    # Common compact right glove seat, a narrower high front rest and a clear guard.
    from Skip158 import handle as compact
    compact(b)
    b.v[:]=[(x,y,z-.5) for x,y,z in b.v]
    b.prism_xz([(-5.77,-1.849),(-5.427,-.344),(-3.802,.937),(.314,.937),
                (-.443,-1.921)],-2.197,2.197,'Char',.238,3)
    b.prism_xz([(-5.54,-1.885),(-5.36,-1.17),(-3.832,-.57),(-2.12,-.57),
                (-2.856,-1.885)],2.037,2.611,'BlackRubber',.119,2)
    b.box(4.52,0,-1.282,8.465,3.383,1.534,'Coal',.216)
    b.prism_xz([(8.531,-.541),(8.531,-5.142),(9.973,-5.142),(12.688,-3.587),
                (12.688,-.541)],-1.397,1.397,'Char',.134)
    b.prism_xz([(10.,-.742),(36.,-.742),(37.12,-2.73),(33.65,-6.677),(11.92,-6.677),(9.1,-4.334)],
               -1.946,1.946,'Char',.31,3)
    b.prism_xz([(11.05,-3.89),(12.16,-7.22),(13.42,-8.84),(29.7,-8.84),
                (31.91,-7.4),(32.62,-3.89)],-2.374,2.374,'BlackRubber',.401,3)
    for s in (-1,1):
        for i in range(15):
            x=12.875+1.29*i
            b.box(x,2.36*s,-6.41,.844,.286,3.901,'Black',.127,2,(0,-.285,0))
        b.box(21.478,2.17*s,-4.537,21.84,.351,.482,'Gunmetal',.086)
    for i in range(14):
        b.box(13.77+1.172*i,0,-8.81,.753,4.166,.173,'Black',.082,2)


def fairing(b):
    # A high continuous ivory cheek swoops down toward the front pad.
    b.prism_xz([(-12.23,3.56),(-10.69,-.091),(-5.4,-.624),(-4.75,-1.39),
                (9.63,-1.39),(11.,-3.637),(34.77,-3.637),(39.83,-1.65),
                (39.83,3.595),(34.,4.036),(21.5,4.054),(10.,5.226),
                (1.185,6.823),(-8.276,5.043)],-2.704,2.704,'Coal',.428,3)
    b.prism_xz([(-11.9,3.29),(-8.65,2.54),(1.18,5.77),(13.59,4.303),
                (13.62,5.056),(1.227,7.281),(-7.883,5.362)],-2.28,2.28,'Char',.234,3)
    b.prism_xz([(-11.735,3.591),(-9.427,.263),(-5.341,.012),(-1.712,4.812),
                (-6.92,5.163)],-2.938,2.938,'Char',.243,3)
    b.box(-11.219,0,1.89,.738,4.818,3.409,'Gunmetal',.247,3,(0,-.493,0))
    b.box(-11.472,0,1.921,.47,4.186,2.918,'Coal',.196,3,(0,-.493,0))
    b.box(-11.216,0,1.117,.431,1.906,.225,'Mint',.078,2,(0,-.493,0))
    b.box(-3.473,0,6.279,6.304,3.497,.411,'Gunmetal',.178,3,(0,-.226,0))
    b.box(-3.472,0,6.481,5.417,2.841,.288,'Black',.106,3,(0,-.226,0))
    for s in (-1,1):
        for x in (-9.184,-8.377):
            b.box(x,s*2.954,2.21,.251,.135,1.58,'Mint',.061,2,(0,.428,0))
        b.box(-3.63,s*2.761,3.022,4.436,.474,1.487,'Black',.151,3,(0,-.112,0))
        b.box(-3.649,s*2.996,3.018,3.196,.246,.419,'Mint',.093,2,(0,-.112,0))
        edge=[(-1.189,5.737),(.229,7.283),(3.499,7.035),(15.928,4.758),
              (34.905,4.316),(40.591,3.462),(40.786,.892),(34.993,.177),
              (23.281,.182),(14.315,-1.262),(9.418,3.341),(4.148,4.789)]
        b.prism_xz(edge,2.012*s,3.319*s,'Gunmetal',.206,3)
        inner=[(x+.12 if x<10 else x-.12,z-.156 if i<6 else z+.156)
               for i,(x,z) in enumerate(edge)]
        b.prism_xz(inner,3.12*s,3.676*s,'Chalk',.163,3)
        sweep=[(6.462,6.257),(11.718,5.319),(21.43,1.441),(31.793,.526),
               (23.16,.452),(16.029,-.753),(11.406,3.742)]
        b.prism_xz(sweep,3.579*s,3.711*s,'Stream',.038,2)
        for x,z in ((2.841,5.917),(14.832,.479),(35.601,2.238)):
            fastener(b,x,s*3.669,z,.309)
        b.box(21.729,s*2.573,-2.305,20.456,.688,1.167,'Char',.186,3,(0,-.053,0))
        b.box(21.13,s*2.881,-2.427,16.349,.219,.413,'Black',.094,2,(0,-.053,0))
        b.box(33.513,s*2.782,-2.123,4.601,.634,1.278,'DarkSteel',.175,3)
        # Recess the amber Courier scanner in its own graphite shadow line.
        outline=[(-.119,3.785),(7.61,3.513),(10.282,1.396),(8.703,-1.553),(1.406,-1.498)]
        b.prism_xz(outline,2.393*s,3.292*s,'Gunmetal',.228,3)
        inset=[(4.99+(x-4.99)*.899,1+(z-1)*.832) for x,z in outline]
        b.prism_xz(inset,3.192*s,3.619*s,'Black',.164,3)
        b.box(5.207,3.599*s,.907,5.973,.315,2.82,'Coal',.141,3)
        b.box(5.47,s*3.728,.659,5.01,.285,1.194,'Black',.117,3)
        for j in range(6):
            b.box(7.486-j*.81,3.825*s,.618,.301,.189,.763,'Ion',.06,2)
        b.box(7.298,3.789*s,1.726,.429,.267,.361,'Ion',.095,3)
        b.box(4.214,s*3.829,1.75,2.137,.279,.658,'BlackRubber',.083,2)
        for j in range(5):
            b.box(3.417+.355*j,4.001*s,1.764,.188,.139,.437,'Char',.062,2)
        fastener(b,1.768,3.588*s,1.925,.246)


def ports(b):
    # Two parallel forward recesses. The back of the tip is closed.
    b.box(37.44,0,.603,7.095,5.336,6.282,'Coal',.921,4)
    b.box(40.201,0,.87,7.546,.464,4.031,'Char',.186,3)
    for s in (-1,1):
        for x,w,r,inside,material in (
                (37.761,5.687,2.015,0,'Coal'),(41.378,4.811,1.995,1.366,'Char'),
                (43.931,1.373,1.926,1.53,'Gunmetal'),(44.599,.802,1.855,1.492,'DarkSteel'),
                (42.808,3.71,1.56,1.272,'Black'),(40.89,1.93,1.453,0,'BlackRubber')):
            b.cyl(x,s*2.055,.87,w,r,inside,material,32,bevel=.073,segs=2)
        b.box(37.131,2.738*s,-1.887,3.718,.884,1.743,'Char',.32,3)


def tracks(b):
    # Lipped runners frame both independent dorsal tabs. Their Y ranges are
    # disjoint for the entire stroke, including simultaneous retriggers.
    b.box(21.933,0,4.124,18.179,5.564,.555,'Gunmetal',.168,3)
    b.box(21.738,0,4.388,17.565,4.756,.269,'Black',.098,3)
    for s in (-1,1):
        for y in (.176,2.235):
            b.box(21.573,s*y,4.608,17.293,.342,.416,'Char',.098,2)
        b.box(21.138,s*1.192,4.497,15.26,.683,.178,'DarkSteel',.07,2)


def fin(b,x,y):
    # The raised, backward-raked tail remains visible above the fairing.
    b.box(x,y,4.944,4.656,1.487,.512,'Char',.145,3)
    b.prism_xz([(x-2.093,5.082),(x-2.695,6.752),(x+.922,6.306),(x+2.178,5.081)],
               y-.68,y+.68,'Fin',.178,3)
    for s in (-1,1):
        b.prism_xz([(x-2.029,5.362),(x-2.334,6.305),(x+.15,5.974),(x+.736,5.415)],
                   y+.624*s,y+.725*s,'Stream',.044,2)
    for j in range(3):
        b.box(x-2.264-.081*j,y,5.628+.236*j,.158,.937,.095,'Gunmetal',.032,1,(0,-.341,0))


def make_meshes():
    body,left,right=[forge.GeoBuilder() for _ in SUFFIXES]
    handle(body)
    fairing(body)
    ports(body)
    tracks(body)
    fin(left,24.915,1.192)
    fin(right,20.405,-1.192)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((body,left,right),SUFFIXES)]


def camera_basis(alternate=True):
    pitch,yaw,roll=(-2.6,-12.6,-7.) if alternate else (2.15,-4.,-7.)
    turn=Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((56.25,-19.9,-14.1)) if alternate else Vector((56.,-19.6,-13.15))
    inverse=turn.transposed()
    return inverse@(-mount)/.98,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


def pose_camera(camera,alternate=False):
    eye,forward,up=camera_basis(alternate)
    camera.location=eye
    camera.rotation_euler=Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    camera.data.type='PERSP'
    camera.data.sensor_fit='HORIZONTAL'
    camera.data.sensor_width=36
    camera.data.lens=18/tan(radians(37.))


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Swift studio')
    sc.world.color = (.044,.068,.115)
    sc.cycles.use_denoising = True
    sc.cycles.samples = 6 if STUDY else 18
    for eye,size,power,rgb in [
            ((35,36,47),37,45000,(1.,.9,.81)), ((27,-35,21),30,62000,(.64,.82,1.)),
            ((-35,16,14),23,21000,(.96,.98,1.)), ((13,18,-48),27,13000,(.82,.93,1.)),
            ((76,-12,9),21,18000,(.98,.83,.64))]:
        bpy.ops.object.light_add(type='AREA',location=eye)
        light = bpy.context.object
        light.data.energy = power
        light.data.size = size
        light.data.color = rgb
        light.rotation_euler = (Vector((25,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam = sc.camera = bpy.context.object
    cam.data.clip_start = .1
    sc.render.resolution_percentage = 100
    sc.render.resolution_x,sc.render.resolution_y = 1280,720
    emission = next(n for n in bpy.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    level = emission.inputs['Emission Strength']

    for key,eye,target,lens,scale in [
            ('side',(16,145,-2),(16,0,-2),0,64),
            ('pickup',(-34,58,18),(17,0,-3.7),40,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,52),
            ('rear',(-79,0,-1),(0,0,-1),0,52),
            ('opposite',(16,-140,-2),(16,0,-2),0,64),
            ('glance',(-65,47,17),(14,0,-1),37,None),
            ('detail',(1,38,19),(18,0,2.8),39,None),
            ('right',(1,38,19),(18,0,2.8),39,None),
            ('pulse',(1,38,19),(18,0,2.8),39,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if "--quick" in sys.argv and key not in ("play","front","pickup","side","rear","right","pulse"):
            continue
        if STUDY and key not in ('side','play','detail','play-sun','pulse','rear','front','pickup'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = slide_tab(1. if active else 0.)
        objs[2].matrix_world=slide_tab(1. if key=='right' else 0.)
        level.default_value = 5.1 if active else 2.4
        if eye is None:
            pose_camera(cam,key!='legacy')
        else:
            forge.point_camera(cam,eye,target,lens,scale)
        if key=='play-sun':
            sc.world.color = (.47,.61,.83)
            bpy.ops.object.light_add(type='SUN')
            sun = bpy.context.object
            sun.rotation_euler = (.46,-.36,.18)
            sun.data.energy = 3.4
            sun.data.color = (1.,.86,.68)
        sc.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
    objs[1].matrix_world = Matrix.Identity(4)
    objs[2].matrix_world = Matrix.Identity(4)
    level.default_value = 3


def measure(objs,exported=False):
    report = {}
    pieces = []
    for obj in objs:
        mesh = obj.data
        mesh.calc_loop_triangles()
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bad = [e for e in bm.edges if not (e.is_manifold and e.is_contiguous)]
        assert not bad, (obj.name,len(bad),bad[0].verts[0].co)
        bm.free()
        pts = [obj.matrix_world @ v.co for v in mesh.vertices]
        faces = [tuple(t.vertices) for t in mesh.loop_triangles]
        shortest = min((pts[tri[i]]-pts[tri[i-1]]).length for tri in faces for i in range(3))
        for tri in mesh.loop_triangles:
            if tri.area<=.0001 or min((pts[tri.vertices[i]]-pts[tri.vertices[i-1]]).length for i in range(3))<=.001:
                print('small',mesh.materials[tri.material_index].name,tri.area,tri.center,flush=True)
        assert shortest>.001, (obj.name,'short edge',shortest)
        min_area = min(t.area for t in mesh.loop_triangles)
        assert min_area>.000055, (obj.name,'near-zero face normal',min_area)
        assert all(t.normal.length>.98 for t in mesh.loop_triangles)
        mats = [m.name.partition('.')[0] for m in mesh.materials]
        if exported:
            assert len(faces)==len(mesh.polygons) and mesh.uv_layers.active
            assert all(abs((mesh.uv_layers[0].data[t.loops[1]].uv-mesh.uv_layers[0].data[t.loops[0]].uv).cross(
                mesh.uv_layers[0].data[t.loops[2]].uv-mesh.uv_layers[0].data[t.loops[0]].uv))>1e-12
                       for t in mesh.loop_triangles)
            assert all(-.001<=u<=1.001 for l in mesh.uv_layers.active.data for u in l.uv)
            expected = ['Chassis_'+NAME]+(['Ion'] if obj==objs[0] else [])
            assert sorted(mats)==expected, mats
        report[obj.name] = dict(triangles=len(faces),bounds=studio.bounds(pts),slots=mats,
                                min_edge_cm=shortest,min_area_cm2=min_area)
        print(obj.name,report[obj.name],flush=True)
        pieces.append((pts,faces))

    (pts,ts),(ap,af),(mp,mf)=pieces[:3]
    body=BVHTree.FromPolygons(pts,ts,all_triangles=True)
    for xyz,faces in pieces[:3]:
        print('connectivity',len(faces),flush=True)
        connected(faces,xyz,BVHTree.FromPolygons(xyz,faces,all_triangles=True))
    assert abs(max(v.x for v in pts)-45.)<.001
    lip=studio.bounds([v for v in pts if v.x>44.999])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(45.,0.,.87)[i])<.01
    for x,z in ((1,-8),(18,-5),(28.41,-6.636)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    assert max(v.y for v in mp)<0<min(v.y for v in ap)
    gap=10.
    for j,(xyz,faces) in enumerate(pieces[1:]):
        for i in range(105):
            turn=slide_tab(i/104.)
            vs=[turn@v for v in xyz]
            moving=BVHTree.FromPolygons(vs,faces,all_triangles=True)
            hits=body.overlap(moving)
            assert not hits,('tab collision',j,i,pts[ts[hits[0][0]][0]],vs[faces[hits[0][1]][0]])
            if i%4==0:gap=min(gap,min(body.find_nearest(v)[-1] for v in vs))
    assert gap>.06,gap
    print('tab clearance',gap,flush=True)
    return dict(meshes=report,tab_gap_cm=gap,tab_samples_each=105,lip=lip)


def audit():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    objs = []
    for suffix in SUFFIXES:
        name = 'SM_'+NAME+suffix
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=str(ROOT/'fbx'/(name+'.fbx')),use_custom_normals=True)
        added = set(bpy.data.objects)-before
        assert len(added)==1
        obj = added.pop()
        assert obj.name==name and obj.type=='MESH'
        objs.append(obj)
    report = measure(objs,exported=True)
    report['atlas_gap_px'] = min(studio.atlas_gap([objs[i],objs[(i+1)%3]]) for i in range(3))
    (ROOT/'roundtrip.json').write_text(json.dumps(report,indent=2))
    return report

def bake(objs):
    # Share the validated linear -> sRGB conversion and per-object margin
    # cap from Glacier. Keep the helper's module settings intact on return.
    previous = studio.NAME
    try:
        studio.NAME = NAME
        return studio.bake(objs)
    finally:
        studio.NAME = previous



def seat_cells(mesh):
    # Use the full width of the 5.01 cm dark recess. Preserve UVs, bevels
    # and normals by moving each isolated lamp as a rigid piece.
    ion = next(i for i,m in enumerate(mesh.materials) if m.name == 'Ion')
    ids = {i for face in mesh.polygons if face.material_index == ion for i in face.vertices}
    groups = {}
    for i in ids:
        p = mesh.vertices[i].co
        if p.z > 1.25:
            continue  # separate status dot
        j = round((7.486-p.x)/.486)
        assert 0 <= j < 6 and abs(p.x-(7.486-j*.486)) < .156 and abs(abs(p.y)-3.887) < .10
        groups.setdefault((1 if p.y > 0 else -1, j), set()).add(i)
    assert len(groups) == 12 and all(len(g) == 56 for g in groups.values())
    for (side, j), indices in groups.items():
        for i in indices:
            p = mesh.vertices[i].co
            p.x -= j*(.81-.486)
            p.y -= side*.062
    mesh.update()
    print('Shifted twelve independent amber cells', len(next(iter(groups.values()))))


def space_cells(prior, folder):
    """Reuse the PT115 finish. Only the rigid amber inserts change position."""
    hashes = {
        'SwiftSource.blend': '2a76338b2a0dfd61112b417f0a67c740b3e67f3fd4a885909e28c0736b4fda42',
        'SwiftBaked.blend': '07cf08602c79d91d0c88cf23e6b88b8929764778c361ff5c87a949a15900a1a5',
        'textures/BaseColor.png': '718f70a167c248eec3758cbdcc00dd359a90de0cac4183d1e53ff9ce11a4801a',
        'textures/Emissive.png': '515e085ca2db0db4bb205f187e39e24e9e6b2f7350cb3f8ba61e7861da67c4dc',
        'textures/Normal.png': 'c45ea524cc1db9d0c3bfcca673113ba0da8c15d89c2e18f763d3d8e8898a4d79',
        'textures/ORM.png': 'f72b8f0a1cdbea9629e1713623b24fdcc1ef77c9caba24e324fb859a345f9f3a',
        **{name: digest for name, digest in REFIT_INPUTS.items() if name.endswith('.fbx')},
    }
    if prior == ROOT or '--refit' in sys.argv or STUDY:
        raise ValueError('Use --space-cells alone with a separate output folder')
    for name, digest in hashes.items():
        if hashlib.sha256((prior/name).read_bytes()).hexdigest() != digest:
            raise ValueError(f'Swift PT115 input changed: {name}')
    for name in hashes:
        if name.startswith('textures/') or name.endswith(('_Right.fbx', '_Action.fbx')):
            shutil.copyfile(prior/name, ROOT/name)
    for file in ('SwiftSource.blend', 'SwiftBaked.blend'):
        bpy.ops.wm.open_mainfile(filepath=str(prior/file))
        objs = [bpy.data.objects['SM_'+NAME+s] for s in SUFFIXES]
        seat_cells(objs[0].data)
        for image in bpy.data.images:
            if image.source == 'FILE' and not image.packed_file:
                copy = ROOT/'textures'/Path(bpy.path.abspath(image.filepath)).name
                if copy.is_file():
                    image.filepath = str(copy)
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/file), compress=True)
    source = measure(objs)
    forge.export_fbx([objs[0]], ROOT/'fbx'/(objs[0].name+'.fbx'))
    if '--fast' not in sys.argv:
        render(objs, folder)
    return source


def main():
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'SwiftBaked.blend'))
        forge.configure_cycles(bpy.context.scene,samples=8,use_gpu=True)
        render([bpy.data.objects['SM_'+NAME+s] for s in SUFFIXES],ROOT/'review')
        return
    if '--audit' in sys.argv:
        audit()
        return
    folder=ROOT/('study' if STUDY else 'review')
    for d in (folder,ROOT/'fbx',ROOT/'textures'):
        d.mkdir(parents=True,exist_ok=True)
    if '--space-cells' in sys.argv:
        prior = Path(sys.argv[sys.argv.index('--space-cells')+1]).resolve()
        write_rig(space_cells(prior, folder))
        return
    prior = Path(sys.argv[sys.argv.index('--refit')+1]).resolve() if '--refit' in sys.argv else None
    if prior:
        if prior == ROOT:
            raise ValueError('Choose a separate refit output folder')
        check_refit(prior)
        bpy.ops.wm.open_mainfile(filepath=str(prior/'SwiftSource.blend'))
    else:
        bpy.ops.wm.read_factory_settings(use_empty=True)
    sc=bpy.context.scene
    sc.unit_settings.system='METRIC'
    sc.unit_settings.scale_length=.01
    bpy.context.preferences.filepaths.save_version=0
    forge.configure_cycles(sc,samples=8,use_gpu=True)
    if prior:
        objs=[bpy.data.objects['SM_'+NAME+s] for s in SUFFIXES]
        keys=[[m.name for m in obj.data.materials] for obj in objs]
        for mat in bpy.data.materials:
            mat.name='Previous_'+mat.name
        mats=palette()
        for obj,slots in zip(objs,keys):
            for i,name in enumerate(slots):
                obj.data.materials[i]=mats[name]
    else:
        objs=make_meshes()
    source=measure(objs)
    if STUDY:
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SwiftStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    if not prior:
        forge.unwrap_combined_uv0(objs)
        # Guarantee a full moat on both sides of every island in a shared bake.
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
        bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SwiftSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        path=ROOT/'fbx'/(obj.name+'.fbx')
        if prior:
            shutil.copyfile(prior/'fbx'/path.name,path)
        else:
            forge.export_fbx([obj],path)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SwiftBaked.blend'),compress=True)
    if "--fast" not in sys.argv:render(objs,folder)
    write_rig(source)


def write_rig(source):
    result = audit()
    rig = dict(id=NAME,**SOCKETS,ion=ION)
    for key in ('triangles','bounds'):
        rig[key] = {name:entry[key] for name,entry in result['meshes'].items()}
        for name,value in rig[key].items():
            original = source['meshes'][name][key]
            if key=='triangles':
                assert original==value, name
            else:
                np.testing.assert_allclose(original,value,rtol=0,atol=.0001)
    # Unreal reflects Y on import. Mirror the
    # Blender-space Y bounds and exchange the lower and upper endpoints.
    for lower,upper in rig['bounds'].values():
        lower[1],upper[1] = -upper[1],-lower[1]
    (ROOT/'rig.json').write_text(json.dumps(rig,indent=2,allow_nan=False))
    print('Swift complete',flush=True)


if __name__=='__main__':
    main()
