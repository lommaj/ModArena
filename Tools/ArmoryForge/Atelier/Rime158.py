"""Build Rime r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Rime158'
STUDY = '--study' in sys.argv
ION=(.16827,.7913,1.)
GLOW='72e6ff'
SOCKETS=dict(grip_r=(2,0,-8.5),grip_l=(19,0,-5.5),muzzle=(46.39,0,-1.18))
SUFFIXES=('','_Action')


def palette():
    forge.MAT_DEFS.update({
        'Ice': ((.391,.766,.901),.335,.214,.381,(.841,.943,.991),4.622,(5,3,2),(0,0,0),0,.076,'paint'),
        'Yellow': ((.971,.615,.096),.28,.296,.484,(.998,.801,.213),3.37,(2,3,1),(0,0,0),0,.056,'paint'),
        'Frosted': ((.122,.391,.599),.42,.183,.44,(.685,.917,.992),6.28,(1,3,2),(.091,.428,.69),.171,.018,'glass'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Chalk': ((.916,.932,.958),.216,.296,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Chalk','Char','Coal','Satin','Yellow','Ice','Collar'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats


def sleeve_pose(t):
    return Matrix.Translation((-3.8*t,0,0))


def grips(b):
    # Separate armature contacts on two fixed pads.
    from Skip158 import handle
    n=len(b.v)
    handle(b)
    b.prism_xz([(-5.77,-1.349),(-5.427,-.874),(-3.802,-.804),(.314,-.804),
                (-.443,-1.421)],-2.197,2.197,'Char',.238,3)
    b.prism_xz([(-5.54,-1.385),(-5.36,-.935),(-3.832,-.854),(-2.12,-.854),
                (-2.856,-1.385)],2.037,2.611,'BlackRubber',.119,2)
    b.box(4.52,0,-.782,8.465,3.383,1.534,'Coal',.216)
    b.prism_xz([(8.531,-.041),(8.531,-4.642),(9.973,-4.642),(12.688,-3.087),
                (12.688,-.041)],-1.397,1.397,'Char',.134)
    b.prism_xz([(-3.927,-13.064),(8.781,-13.064),(11.38,-10.693),(11.38,-3.303),
                (10.145,-3.303),(10.145,-10.136),(8.078,-11.813),(-3.927,-11.813)],
               -1.278,1.278,'Char',.162,2)
    b.v[n:]=[(x+1.,y,z-1.) for x,y,z in b.v[n:]]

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
    b.v[n:]=[(x,y,z+2.5) for x,y,z in b.v[n:]]
    b.box(12.68,0,-3.493,2.982,3.474,3.261,'Char',.302,2)
    b.box(4.793,0,-13.452,10.483,2.633,.58,'DarkSteel',.149,2)
    b.prism_xz([(-13.713,-4.581),(-12.461,-5.619),(-10.329,-5.619),
                (-7.573,-2.149),(-3.074,-1.286),(-3.074,1.893),(-13.713,1.893)],
               -1.512,1.512,'Coal',.312,3)
    b.box(-13.762,0,-1.723,1.452,4.258,8.712,'BlackRubber',.442,3)
    b.box(-9.979,0,1.778,9.229,4.211,1.83,'Char',.554,3)
    b.box(-9.957,0,2.27,8.436,4.228,1.607,'Black',.566,3)
    for j in range(12):
        b.box(-14.436,0,-5.05+j*.598,.219,3.713,.271,'Coal',.082,2)
    for s in (-1,1):
        b.prism_xz([(-13.481,-4.988),(-11.134,-4.988),(-7.23,-.734),(-5.397,.444),
                    (-5.397,1.632),(-13.481,1.632)],1.417*s,1.911*s,'BlackRubber',.221,2)
        b.box(-11.147,1.83*s,-1.221,2.641,.343,4.657,'Coal',.145,2,(0,.327,0))
        fastener(b,-12.089,1.882*s,.761,.291)
        fastener(b,-9.719,1.872*s,-1.511,.218)


def cold_bar(b):
    # Frosted inset behind two stationary ceramic cheeks. The narrow inner
    # seam catches light under the fins without obscuring the aim point.
    b.cyl(28.324,0,-1.18,32.26,2.164,0,'Frosted',32,bevel=.144,segs=3)
    b.cyl(28.881,0,-1.18,31.07,1.721,0,'Ice',28,bevel=.139,segs=2)
    for s in (-1,1):
        b.box(28.237,2.149*s,-1.144,33.191,.202,.38,'Ice',.089,2)
        for j in range(17):
            x=15.476+j*1.662
            b.box(x,s*2.061,-.574,.324+(j%4)*.193,.164,.122,'Ice',.048,2,(0,.186+(j%3)*.17,0))
    for x,w,r,ri,m in [(44.05,2.79,3.457,2.093,'Coal'),(45.273,2.234,3.156,2.253,'Char'),
                       (45.598,1.168,2.568,2.012,'Satin'),(45.604,.911,2.16,1.655,'Frosted'),
                       (45.633,.758,1.783,1.321,'Ice'),(45.539,.773,1.494,.623,'DarkSteel')]:
        b.cyl(x,0,-1.18,w,r,ri,m,28,bevel=.097,segs=2)
    b.cyl(44.295,0,-1.18,.849,.888,0,'Frosted',28,bevel=.081,segs=2)
    for i in range(12):
        a=tau*i/12
        b.box(45.336,3.105*cos(a),-1.18+3.105*sin(a),.852,.182,.62,'Gunmetal',.078,2,(a,0,0))
    b.box(38.032,0,1.851,13.387,4.129,2.114,'Coal',.353,3)
    b.box(29.081,0,-4.462,30.903,4.298,2.444,'Coal',.232,2)
    b.box(27.683,0,2.702,32.117,4.893,1.38,'Gunmetal',.268,3)
    b.box(29.672,0,3.375,27.321,3.786,.947,'Facet',.265,2)
    for s in (-1,1):
        b.prism_xz([(11.487,2.42),(13.268,2.128),(27.476,2.128),(30.347,1.115),
                    (43.941,1.115),(45.684,1.815),(45.684,3.112),(41.931,3.112),
                    (41.056,2.603),(38.321,2.603),(37.754,3.674),(16.347,3.674),
                    (14.276,3.23),(11.487,3.393)],1.783*s,3.873*s,'Chalk',.206,3)
        b.prism_xz([(10.052,-5.298),(11.821,-6.248),(28.653,-6.248),(31.086,-5.567),
                    (42.417,-5.567),(45.718,-4.274),(45.718,-3.487),(30.157,-3.487),
                    (28.854,-4.194),(12.049,-4.194)],1.883*s,(3.849 if s>0 else 2.509)*s,'Chalk',.203,3)
        if s<0:
            b.box(36.339,-2.927,-4.56,11.773,1.801,1.904,'Chalk',.198,3)
            b.box(14.403,-2.854,-5.222,5.28,1.901,1.632,'Chalk',.172,2)
        else:
            b.box(22.974,4.158,-3.868,7.513,1.22,1.198,'Chalk',.186,3)
        b.box(14.556,s*3.748,-5.222,4.657,.357,1.204,'Coal',.133,2)
        for j in range(3):
            b.box(13.421+j*1.126,3.933*s,-5.229,.479,.138,.747,'Black',.06,1,(0,-.438,0))
        for x,z in [(41.666,-4.564),(32.46,-4.493),(35.113,2.391),(16.044,2.716)]:
            fastener(b,x,3.843*s,z,.209)
        for x in (23.873,24.38,24.887):
            b.box(x,3.881*s,2.743,.191,.124,1.413,'Satin',.046,1,(0,.452,0))
        b.prism_xz([(37.804,3.26),(38.844,4.713),(41.614,4.713),(44.199,3.051),
                    (43.081,3.051),(41.395,4.097),(39.059,4.097),(38.604,3.26)],
                   1.12*s,1.798*s,'Char',.121,2)
    b.box(40.254,0,4.45,2.637,3.366,.552,'Satin',.168,3)
    for j in range(9):
        b.box(21.831+j*1.701,0,3.861,.693,3.341,.303,'Coal',.107,2,(0,0,.154))


def receiver(b):
    b.prism_xz([(-6.758,-1.169),(-.63,-1.49),(7.839,-1.49),(10.214,-3.63),
                (12.899,-3.63),(12.899,2.492),(10.329,5.715),(4.829,5.715),
                (4.829,3.926),(-5.843,1.756)],-2.181,2.181,'Char',.324,3)
    b.box(10.976,0,-.361,3.611,6.938,7.72,'Coal',.536,3)
    b.box(10.542,0,-.366,2.738,7.498,7.032,'Facet',.443,3)
    b.box(9.139,0,4.667,5.527,5.191,2.882,'Char',.493,3)
    b.box(10.082,0,5.875,3.154,4.332,1.242,'Satin',.274,3)
    for s in (-1,1):
        b.box(9.511,3.648*s,-.388,.881,.726,6.473,'Satin',.212,2)
        b.box(8.239,3.156*s,3.394,4.061,1.147,1.274,'Coal',.214,2)
        b.box(8.464,3.624*s,3.376,3.244,.932,.893,'Yellow',.195,3)
        b.box(9.679,4.092*s,3.361,.322,.131,.487,'Black',.05,2)
        fastener(b,9.539,3.97*s,-2.967,.254)
        fastener(b,9.128,3.97*s,1.84,.235)
        b.box(2.241,2.253*s,-.469,10.739,.894,1.289,'Facet',.258,2)
        fastener(b,5.725,2.616*s,-.358,.212)
    # Three slashes on the sloped top and on either cheek.
    b.prism_xz([(-3.597,.354),(-3.597,1.855),(2.761,5.675),(5.526,5.675),
                (5.526,.354)],-2.832,2.832,'Coal',.439,3)
    b.box(.062,0,3.893,5.867,4.614,.616,'BlackRubber',.262,3,(0,-.539,0))
    for i in range(3):
        x=-1.328+i*1.453
        b.box(x,0,4.117+.6*x,.635,3.561,.242,'Ion',.097,2,(0,-.539,0))
    for s in (-1,1):
        b.prism_xz([(-2.514,.471),(-2.514,1.894),(2.632,5.098),(4.766,5.098),
                    (4.766,.471)],2.403*s,3.019*s,'Black',.225,3)
        for i in range(3):
            b.box(.434+i*.966,3.013*s,1.392+i*.753,3.578,.241,.315,'Ion',.082,3,(0,-.21,0))


def fins(a):
    # Four fins joined across the top, beneath both rails. No moving part
    # descends into the stationary mitt pad or the thumb recess.
    for i in range(4):
        x=18.34+i*3.125
        a.box(x,0,1.484,1.471,6.007,.489,'Ice',.151,2)
        for s in (-1,1):
            a.box(x,3.073*s,-.525,1.389,1.074,4.46,'Ice',.225,3)
            a.box(x,3.556*s,-.55,1.039,.418,3.622,'Frosted',.171,3)
            a.box(x,3.668*s,-.113,.672,.277,2.232,'Ice',.106,2)
    a.box(22.789,0,1.515,10.367,1.613,.497,'Facet',.154,2)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    grips(b)
    cold_bar(b)
    receiver(b)
    fins(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),SUFFIXES)]


def camera_basis(alternate=True):
    pitch,yaw,roll=(2.,-17.,-8.) if alternate else (2.,-6.5,-10.)
    turn=Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((58.5,-22.05,-13.91)) if alternate else Vector((55.,-16.7,-12.55))
    inverse=turn.transposed()
    return inverse@(-mount)/(.925 if alternate else 1.),inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('Rime studio')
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
            ('side',(16,145,-4),(16,0,-4),0,67),
            ('pickup',(-45,63,22),(15,0,-3.),40,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,57),
            ('rear',(-79,0,-1),(0,0,-1),0,57),
            ('opposite',(16,-140,-4),(16,0,-4),0,67),
            ('glance',(-48,41,16),(8,0,-3),38,None),
            ('detail',(-13,43,13),(13,0,.5),39,None),
            ('pulse',(-13,43,13),(13,0,.5),39,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = sleeve_pose(1. if active else 0.)
        level.default_value = .18 if active else 2.9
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

    (pts,ts),(ap,af)=pieces
    body=BVHTree.FromPolygons(pts,ts,all_triangles=True)
    for xyz,faces in pieces:
        print('connectivity',len(faces),flush=True)
        connected(faces,xyz,BVHTree.FromPolygons(xyz,faces,all_triangles=True))
    assert abs(max(v.x for v in pts)-46.39)<.001
    lip=studio.bounds([v for v in pts if v.x>46.389])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(46.39,0.,-1.18)[i])<.01
    for x,z in ((2,-8.5),(19.,-5.5),(21.,-6.)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    assert body.ray_cast(Vector((50,0,-1.18)),Vector((-1,0,0)))[0].x < 45.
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'RimeBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'RimeStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'RimeSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'RimeBaked.blend'),compress=True)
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
    print('Rime complete',flush=True)


if __name__=='__main__':
    main()
