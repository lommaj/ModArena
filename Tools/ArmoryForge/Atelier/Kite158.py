"""Build Kite r01 in background Blender with MA_ATELIER set outside Content.
Options --study (fit/lighting), --review (existing bake), --audit (existing FBX).
"""
import json
import os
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
from Pulse158 import fastener
from Vortex158 import connected

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Kite158'
STUDY = '--study' in sys.argv
ION=(.49693,.82279,1.)
GLOW='bbeaff'
SOCKETS=dict(grip_r=(1,0,-8),grip_l=(18,0,-4.5),muzzle=(35,0,3.76))
SUFFIXES=('','_Action')


def palette():
    forge.MAT_DEFS.update({
        'Vermilion': ((.799,.095,.072),.28,.296,.484,(.998,.176,.109),3.37,(2,3,1),(0,0,0),0,.056,'paint'),
        'Amber': ((1.,.599,.161),.16,.186,.28,(1.,.817,.362),1.8,(3,1,1),(.96,.249,.042),.304,.018,'glass'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Chalk': ((.858,.782,.657),.422,.272,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Chalk','Char','Coal','Satin','Vermilion','Collar'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats


def sleeve_pose(t):
    return Matrix.Translation((-4.*t,0,0))


def underframe(b):
    # Shoulder brace leaves an open window for the grip and wrist.
    from Skip158 import handle as compact
    n=len(b.v)
    compact(b)
    b.v[n:]=[(x,y,z-.5) for x,y,z in b.v[n:]]
    b.prism_xz([(-5.77,-1.849),(-5.427,-.344),(-3.802,.937),(.314,.937),
                (-.443,-1.921)],-2.197,2.197,'Char',.238,3)
    b.prism_xz([(-5.54,-1.885),(-5.36,-1.17),(-3.832,-.57),(-2.12,-.57),
                (-2.856,-1.885)],2.037,2.611,'BlackRubber',.119,2)
    b.box(4.52,0,-1.282,8.465,3.383,1.534,'Coal',.216)
    b.prism_xz([(8.531,-.541),(8.531,-5.142),(9.973,-5.142),(12.688,-3.587),
                (12.688,-.541)],-1.397,1.397,'Char',.134)

    b.prism_xz([(-14.121,3.978),(-13.721,-8.633),(-11.825,-10.362),(-3.102,-13.442),
                (-1.671,-12.236),(-10.418,-8.945),(-11.393,-7.81),(-11.323,-1.515),
                (-8.644,.369),(-2.484,.369),(-1.527,3.978)],-1.367,1.367,'Char',.237,3)
    b.prism_xz([(-14.903,3.616),(-14.267,-8.208),(-13.302,-9.271),
                (-13.269,4.205)],-1.517,1.517,'BlackRubber',.212,2)
    for i in range(18):
        b.box(-14.89+.031*i,0,3.092-.618*i,.226,2.697,.323,'Coal',.076,2)
    for s in (-1,1):
        b.prism_xz([(-14.054,4.227),(-13.368,-9.247),(-11.111,-9.842),
                    (-12.066,-8.294),(-12.066,-.328),(-7.472,3.542),
                    (-7.106,4.227)],1.219*s,1.586*s,'Chalk',.113,2)
        fastener(b,-13.096,s*1.566,2.607,.318)
        fastener(b,-12.877,s*1.566,-7.781,.279)
        b.box(-6.906,s*1.251,-11.194,6.889,.252,.468,'Satin',.078,2,(0,.345,0))

    # The first two fingers find the ribbed seat below the long bridge.
    n=len(b.v)
    b.box(20.176,0,-5.55,14.458,4.112,3.749,'Coal',.479,3)
    b.prism_xz([(12.237,-5.229),(12.237,-8.017),(14.589,-10.116),(24.181,-10.116),
                (26.348,-8.123),(26.348,-5.229)],-2.369,2.369,'BlackRubber',.369,3)
    for s in (-1,1):
        b.prism_xz([(12.71,-6.046),(12.71,-7.861),(14.689,-9.776),(24.093,-9.776),
                    (25.82,-8.031),(25.82,-6.046)],2.219*s,2.506*s,'Char',.115,2)
        for i in range(11):
            b.box(14.763+i*.952,2.491*s,-7.968,.551,.191,2.576,'Coal',.086,2,(0,-.347,0))
    for i in range(9):
        b.box(15.386+i*.973,0,-10.097,.61,4.27,.154,'Coal',.059,2)
    b.v[n:]=[(x,y,z+3.5) for x,y,z in b.v[n:]]


def spine(b):
    b.prism_xz([(-10.428,3.924),(-6.528,-.558),(6.377,-.558),(10.358,-4.381),
                (13.684,-4.381),(16.365,-.989),(30.043,-.989),(31.634,.698),
                (31.634,4.583),(31.611,5.678),(1.012,5.678),(-.867,4.126)],
               -1.861,1.861,'Char',.352,3)
    b.box(16.913,0,5.43,28.291,3.677,1.276,'DarkSteel',.286,2)
    b.prism_xz([(22.603,-.517),(33.774,-.517),(34.812,.506),(34.812,2.097),
                (28.418,2.097),(25.023,.918)],-1.842,1.842,'Coal',.267,2)
    b.box(29.327,0,5.636,8.132,3.225,1.137,'Coal',.287,2)
    for i in range(4):
        b.box(25.834+1.321*i,0,6.171,.671,3.361,.663,'Facet',.128,2,(0,.639,0))
    for x,w,r,ri,mat in [(32.563,3.553,2.265,1.599,'Coal'),(33.769,2.122,2.474,1.933,'Facet'),
                          (34.622,.756,2.231,1.783,'Satin'),(33.098,3.587,1.941,1.428,'Black')]:
        b.cyl(x,0,3.76,w,r,ri,mat,8,bevel=.084,segs=2,phase=tau/16)
    b.cyl(31.64,0,3.76,.419,1.713,0,'Black',16,bevel=.081)
    for s in (-1,1):
        # The cutout and signed triangle read through the side window.
        b.prism_xz([(-2.307,1.962),(-.698,-.476),(4.281,-.476),(7.439,-3.131),
                    (10.659,-3.131),(14.313,1.384),(31.247,1.384),(33.544,2.161),
                    (33.544,4.254),(10.963,4.254),(10.049,3.191),(2.813,3.191),
                    (1.597,4.321),(.412,4.321)],1.636*s,2.149*s,'Gunmetal',.173,2)
        b.prism_xz([(-1.873,1.937),(-.423,.019),(4.438,.019),(7.57,-2.695),
                    (10.471,-2.695),(14.169,1.825),(31.711,1.825),(33.435,2.592),
                    (33.435,4.052),(11.213,4.052),(10.286,2.781),(2.599,2.781),
                    (1.387,4.011),(.397,4.011)],2.071*s,2.393*s,'Chalk',.118,2)
        b.prism_xz([(5.316,1.947),(9.539,1.947),(9.539,-2.031)],2.329*s,2.451*s,'Coal',.041)
        b.prism_xz([(5.813,1.739),(9.267,1.739),(9.267,-1.601)],2.409*s,2.501*s,'Vermilion',.038)
        for x,z,r in [(.226,1.98,.296),(10.25,-1.72,.219),(12.145,2.897,.223),
                      (23.6,2.982,.212),(31.724,2.982,.248)]:
            fastener(b,x,2.36*s,z,r)
        b.box(6.294,1.891*s,4.158,6.731,.294,1.278,'Coal',.131,2)
        for i in range(9):
            b.box(3.993+i*.581,s*2.032,4.108,.226,.141,.756,'Black',.053,1,(0,.37,0))
        b.box(21.741,1.816*s,.755,13.62,.34,1.122,'Black',.098,2)
        for i in range(14):
            b.box(16.852+i*.768,s*2.003,.759,.42,.143,.612,'Facet',.059,1,(0,.325,0))
        b.box(-5.837,1.771*s,2.321,5.039,.271,.671,'Satin',.127,2)
    b.box(19.928,0,6.301,10.976,2.183,.881,'Coal',.212,2)
    b.box(20.104,1.552,6.148,10.853,1.768,.451,'Black',.126,2,(-.748,0,0))
    for i in range(10):
        b.box(15.6+i,1.694,6.33,.786,1.216,.204,'Ion',.059,2,(-.748,0,0))


def visor(b,a):
    # Fixed amber eye. The lighter shell telescopes over it without moving
    # the lens or the rear sightline. Both sides share the same roof.
    b.prism_xz([(.631,5.39),(2.45,7.667),(12.371,7.667),(13.612,6.891),
                (14.492,5.39)],-1.403,1.403,'Gunmetal',.279,2)
    b.box(7.42,0,6.286,13.683,3.793,.879,'Facet',.156,2)
    b.prism_xz([(-1.45,8.658),(.96,6.759),(11.617,6.759),(14.437,8.721),
                (14.437,9.82),(11.617,11.368),(1.144,11.368),(-1.45,10.179)],
               -1.761,1.761,'Coal',.348,3)
    b.cyl(.715,0,9.184,3.741,1.764,1.16,'DarkSteel',12,bevel=.161,segs=2)
    b.cyl(-1.211,0,9.184,.544,1.462,0,'Black',16,bevel=.093,segs=2)
    for s in (-1,1):
        b.prism_xz([(-1.568,8.812),(1.203,6.915),(2.464,6.915),(.791,8.986),
                    (.791,9.647),(2.827,11.212),(1.329,11.212),(-1.568,10.041)],
                   s*1.373,s*2.414,'Chalk',.209,3)
        fastener(b,.039,2.379*s,9.285,.299)
        for y,z,lenx,lz,m in [(1.738,9.107,10.443,3.934,'Facet'),
                              (1.874,9.107,9.978,3.367,'Black'),
                              (2.017,9.107,8.654,2.644,'Amber')]:
            b.box(6.727,s*y,z,lenx,.403,lz,m,.186,3)
        for x in (4.448,8.863):
            b.box(x,s*2.243,9.124,.141,.121,2.758,'Gunmetal',.045,2)
        b.box(6.741,s*2.191,9.831,7.633,.12,.121,'Chalk',.048,1)
        for i in range(12):
            b.box(4.84+i*.348,s*2.212,8.419,.125,.106,.358 if i%3==0 else .199,'Gunmetal',.042)
        b.box(7.019,s*1.772,6.836,9.178,.214,.26,'Satin',.079,2)
        a.prism_xz([(8.272,8.511),(9.842,7.026),(13.289,7.026),(14.854,8.7),
                    (14.854,9.622),(13.311,11.37),(9.873,11.37),(8.272,9.804)],
                   2.462*s,2.873*s,'Facet',.153,2)
        a.prism_xz([(8.482,8.681),(9.916,7.376),(13.108,7.376),(14.563,8.912),
                    (14.563,9.531),(13.129,10.976),(9.981,10.976),(8.482,9.687)],
                   2.832*s,3.086*s,'Satin',.093,2)
        for i in range(3):
            a.box(11.642+i*.566,s*3.064,9.11,.307,.151,1.767,'Coal',.064,2,(0,.363,0))
        a.box(11.536,s*2.688,11.374,3.041,.437,1.038,'Facet',.138,2)
    a.box(11.536,0,11.913,3.157,5.771,.672,'Char',.186,2)
    a.box(11.533,0,12.176,2.64,5.041,.348,'Satin',.117,2)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    underframe(b)
    spine(b)
    visor(b,a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),SUFFIXES)]


def meter_uv(body,write=False):
    # UV0 remains the baked atlas. Every triangle of each bar cell carries a
    # single UV1 tag, so the shader never interpolates into the next row.
    mesh = body.data
    atlas = mesh.uv_layers[0]
    if write:
        assert len(mesh.uv_layers)==1
        mesh.uv_layers.new(name='MeterRows',do_init=False)
        mesh.uv_layers.active = atlas
        atlas.active_render = True
    assert len(mesh.uv_layers)==2
    cells = set()
    tags = mesh.uv_layers[1].data
    for p in mesh.polygons:
        target = (0.,0.)
        if mesh.materials[p.material_index].name=='Ion':
            x,y,z = body.matrix_world @ p.center
            row=round(x-15.6)
            assert 0<=row<10 and y>1
            cells.add(row)
            target=((row+.5)/10,.5)
        for idx in p.loop_indices:
            if write:
                tags[idx].uv = target
            assert all(abs(a-b)<1e-5 for a,b in zip(tags[idx].uv,target)), p.index
    assert cells==set(range(10))
    return dict(cells=10,channel=1)


def camera_basis(alternate=True):
    pitch,yaw,roll=(.5,-20.,-8.) if alternate else (2.,-6.5,-10.)
    turn=Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((58.5,-19.7,-14.25)) if alternate else Vector((55.,-16.7,-12.55))
    inverse=turn.transposed()
    return inverse@(-mount)/(.945 if alternate else 1.),inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


def pose_camera(camera,alternate=False):
    eye,forward,up=camera_basis(alternate)
    camera.location=eye
    camera.rotation_euler=Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    camera.data.type='PERSP'
    camera.data.sensor_fit='HORIZONTAL'
    camera.data.sensor_width=36
    camera.data.lens=18/tan(radians(37.))



def meter_preview():
    # Reproduce charge_meter(10) on the exported UV1. This preview is built
    # after the baked .blend and FBX files have been written.
    tree=bpy.data.materials['Ion'].node_tree
    level=next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED').inputs['Emission Strength']
    uv=tree.nodes.new('ShaderNodeUVMap')
    uv.uv_map='MeterRows'
    sep=tree.nodes.new('ShaderNodeSeparateXYZ')
    tree.links.new(uv.outputs['UV'],sep.inputs[0])
    def math(op,source,scale,bias,clamp=False):
        node=tree.nodes.new('ShaderNodeMath')
        node.operation=op
        node.use_clamp=clamp
        tree.links.new(source,node.inputs[0])
        node.inputs[1].default_value=scale
        node.inputs[2].default_value=bias
        return node
    delta=math('MULTIPLY_ADD',sep.outputs[0],-10.,.5,True)
    gain=math('MULTIPLY_ADD',delta.outputs[0],2.75,.05)
    tree.links.new(gain.outputs[0],level)
    return delta.inputs[2]


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Kite studio')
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

    bar_bias=meter_preview() if len(objs[0].data.uv_layers)>1 else None
    for key,eye,target,lens,scale in [
            ('hold-start',None,None,0,None),('hold-mid',None,None,0,None),
            ('side',(8,145,-1),(8,0,-1),0,58),
            ('pickup',(-40,53,18),(8,0,-1.),40,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,57),
            ('rear',(-79,0,-1),(0,0,-1),0,57),
            ('opposite',(8,-140,-1),(8,0,-1),0,58),
            ('glance',(-48,41,16),(8,0,-3),38,None),
            ('detail',(-11,36,16),(10,0,6.),39,None),
            ('pulse',(-11,36,16),(10,0,6.),39,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = sleeve_pose(1. if active else 0.)
        if bar_bias:
            bars={'hold-start':0,'hold-mid':5,'play-pulse':1,'pulse':1}.get(key,10)
            bar_bias.default_value=bars+.5
        else:
            level.default_value=2.8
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
    if bar_bias: bar_bias.default_value=10.5
    else: level.default_value=3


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

    (pts,ts),(ap,af)=pieces
    body=BVHTree.FromPolygons(pts,ts,all_triangles=True)
    for xyz,faces in pieces:
        print('connectivity',len(faces),flush=True)
        connected(faces,xyz,BVHTree.FromPolygons(xyz,faces,all_triangles=True))
    assert abs(max(v.x for v in pts)-35.)<.001
    lip=studio.bounds([v for v in pts if v.x>34.999])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(35.,0.,3.76)[i])<.01
    for x,z in ((1,-8),(18.,-4.5),(21.,-5.)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    assert body.ray_cast(Vector((37,0,3.76)),Vector((-1,0,0)))[0].x < 32.
    gap=10.
    for j,(xyz,faces) in enumerate(pieces[1:]):
        for i in range(105):
            turn=sleeve_pose(i/104.)
            vs=[turn@v for v in xyz]
            moving=BVHTree.FromPolygons(vs,faces,all_triangles=True)
            hits=body.overlap(moving)
            assert not hits,('sleeve collision',j,i,pts[ts[hits[0][0]][0]],vs[faces[hits[0][1]][0]])
            if i%4==0:gap=min(gap,min(body.find_nearest(v)[-1] for v in vs))
    assert gap>.06,gap
    print('sleeve clearance',gap,flush=True)
    return dict(meshes=report,sleeve_vertex_clearance_cm=gap,sleeve_samples=105,lip=lip)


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
    report['meter']=meter_uv(objs[0])
    report['atlas_gap_px'] = studio.atlas_gap(objs)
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



def main():
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'KiteBaked.blend'))
        forge.configure_cycles(bpy.context.scene,samples=8,use_gpu=True)
        render([bpy.data.objects['SM_'+NAME+s] for s in SUFFIXES],ROOT/'review')
        return
    if '--audit' in sys.argv:
        audit()
        return
    folder=ROOT/('study' if STUDY else 'review')
    for d in (folder,ROOT/'fbx',ROOT/'textures'):
        d.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc=bpy.context.scene
    sc.unit_settings.system='METRIC'
    sc.unit_settings.scale_length=.01
    bpy.context.preferences.filepaths.save_version=0
    forge.configure_cycles(sc,samples=8,use_gpu=True)
    objs=make_meshes()
    source=measure(objs)
    if STUDY:
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'KiteStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'KiteSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    meter_uv(objs[0],write=True)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'KiteBaked.blend'),compress=True)
    if "--fast" not in sys.argv:render(objs,folder)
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
    print('Kite complete',flush=True)


if __name__=='__main__':
    main()
