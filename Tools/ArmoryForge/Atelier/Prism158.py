"""Build Prism r02 in background Blender with MA_ATELIER set outside Content.
Options --study (fit/lighting), --review (existing bake), --audit (existing FBX).
"""
import json
import os
from math import radians, tan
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
from SurfaceDetail158 import finish, instrument_uv

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Prism158'
STUDY = '--study' in sys.argv
ION = (.05613, .94731, 1.)
GLOW = '43f9ff'
SOCKETS = dict(grip_r=(4,0,-14.84),grip_l=(18,0,-13.37),muzzle=(62.35,0,-2.42))
SUPPORT = (24.7,.84,-12.71)  # Blender Y is opposite Unreal Y.
STROKE = 5.


def palette():
    forge.MAT_DEFS.update({
        'Indigo': ((.193,.214,.305),.37,.31,.46,(.51,.54,.63),2.65,(1,3,1),(0,0,0),0,.061,'paint'),
        'Shoulder': ((.248,.261,.372),.42,.28,.41,(.61,.64,.72),2.45,(1,2,2),(0,0,0),0,.053,'paint'),
        'Lemon': ((1.,.765,.035),.24,.19,.37,(.72,.64,.53),2.6,(1,3,2),(0,0,0),0,.062,'paint'),
        'Steel': ((.38,.387,.422),.79,.18,.38,(.76,.74,.72),1.6,(1,11,4),(0,0,0),0,.054,'metal'),
        'Char': ((.19,.19,.215),.69,.29,.44,(.48,.45,.46),2.9,(1,7,3),(0,0,0),0,.071,'cast'),
        'Black': ((.07,.067,.081),.14,.46,.58,(.136,.134,.125),5,(1,2,4),(0,0,0),0,.058,'grip'),
        'Glass': ((.037,.227,.296),.48,.1,.18,(.13,.4,.5),1,(1,1,1),(0,0,0),0,.002,'glass'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    finish(mats['Indigo'],span=26.,amount=.62)
    finish(mats['Shoulder'],enamel=True,span=25.,amount=.68,offset=(.1,.3,.9))
    finish(mats['Lemon'],enamel=True,span=16.,amount=.87)
    for name in ('Steel','Char'):
        finish(mats[name],span=20.,amount=.84)
    return mats


def stock(b):
    # An open stock. The lower diagonal dies into the heel behind the hand.
    b.prism_xz([(-17.3,-1.14),(-14.,-.63),(-1.,-.63),(1.62,-4.22),
                (-1.62,-6.46),(-13.,-16.),(-17.4,-16.),(-17.8,-14.5),
                (-14.02,-12.86),(-6.87,-5.66),(-7.28,-4.62),(-17.3,-4.62)],
                -1.93,1.93,'Char',.31,3)
    b.prism_xz([(-17.69,-.67),(-15.3,-.81),(-15.4,-11.86),(-14.25,-14.8),
                (-15.,-16.1),(-18.36,-16.1)],-2.18,2.18,'Char',.34,3)
    # Three rubber pad lands and a thin bright wear line along the cheek.
    for i in range(3):
        b.box(-17.84-.17*i,0,-3.33-i*4.98,2.1,4.64,4.92,'BlackRubber',.68,3)
    b.box(-11.67,0,-.72,6.28,2.64,.55,'Steel',.23,3)
    b.box(-11.92,0,-.405,4.82,1.93,.32,'Black',.11,2)
    for s in (-1,1):
        b.prism_xz([(-14.77,-1.02),(-6.02,-1.02),(-5.41,-1.88),(-14.77,-1.88)],
                   1.87*s,2.04*s,'Steel',.066)
        fastener(b,-16.42,s*2.16,-11.24,.46)


def handle(b):
    # The tall rear grip reaches the curled middle and ring pads. Leave
    # the lower spur open, since the index and middle knuckles almost meet.
    b.prism_xz([(.28,-4.32),(10.06,-4.32),(8.01,-10.25),(8.65,-15.38),
                (7.72,-19.74),(6.35,-20.97),(-1.73,-20.55),(-1.94,-19.48),(1.03,-10.27)],
               -2.24,2.24,'Char',.39,3)
    b.prism_xz([(-1.81,-19.15),(7.96,-19.27),(7.17,-21.24),(-2.23,-21.05)],
               -2.53,2.53,'BlackRubber',.37,3)
    for s in (-1,1):
        b.prism_xz([(1.23,-8.32),(7.25,-8.77),(7.44,-19.65),(-.98,-19.31)],
                   2.05*s,2.43*s,'Black',.164)
        for i in range(6):
            b.box(4.36-i*.186,2.45*s,-10.42-i*1.41,5.03,.28,.67,'BlackRubber',
                  .113,2,(0,.12,0))
        fastener(b,1.78,2.42*s,-18.46,.36)
    b.prism_xz([(12.4,-13.36),(14.84,-11.05),(14.16,-7.72),(14.16,-6.24),
                (13.08,-6.24),(12.56,-10.46)],-.89,.89,'Steel',.168)
    b.prism_xz([(9.21,-5.85),(10.76,-5.85),(9.41,-11.46),(9.62,-12.73),
                (8.71,-12.14),(8.67,-10.47)],-.57,.57,'Char',.144)
    # A deep stationary saddle spans both support hand positions.
    b.prism_xz([(12.67,-5.83),(34.67,-5.03),(32.36,-8.65),
                (26.12,-9.07),(25.49,-12.43),(16.31,-12.43),(13.2,-9.72)],
               -2.03,2.03,'Char',.31,3)
    b.prism_xz([(14.02,-8.34),(26.44,-8.34),(25.8,-13.14),
                (16.3,-13.14),(14.1,-11.1)],-2.26,2.26,'Black',.38,3)
    for i in range(5):
        x = 15.67+i*2.09
        b.prism_xz([(x+1.13,-9.14),(x+2.92,-9.14),(x+1.86,-13.57),(x,-13.57)],
                   -2.46,2.46,'BlackRubber',.28,3)
    # The support thumb rides a shallow cheek above the near edge only.
    b.prism_xz([(23.83,-8.37),(31.1,-8.37),(28.84,-10.91),(25.43,-10.91)],
               1.89,2.83,'Char',.22,3)
    for s in (-1,1):
        b.prism_xz([(13.62,-7.02),(34.25,-6.3),(32.44,-8.94),(15.2,-8.94)],
                   s*2.68,s*3.19,'Char',.17)


def endcap(b,x0,x1,points,mat,edge=.078):
    b.loft_x([(x0,points),(x1,points)],mat,edge,2)


def jewel(b):
    # A slanted sapphire hood faces the observer. The four separate panes
    # share a single Ion parameter. Their black muntins are genuine gaps.
    def hood(w,z):
        return [(-w,-1.01),(w,-1.01),(w,2.08),(w*.28,z),(-w*.28,z),(-w,2.08)]
    b.loft_x([(-9.15,hood(5.25,8.25)),(-6.44,hood(5.45,8.49)),
              (-3.38,hood(4.81,5.18)),(-.51,hood(4.1,2.31))],'Indigo',.167,2)
    endcap(b,-9.39,-9.04,hood(4.91,7.98),'Steel',.084)
    endcap(b,-9.56,-9.33,hood(4.70,7.78),'Black',.078)
    z0=3.74
    def diamond(w,h):
        return [(0,z0+h),(w,z0),(0,z0-h),(-w,z0)]
    endcap(b,-9.74,-9.44,diamond(3.94,4.02),'Glass',.096)
    endcap(b,-9.85,-9.64,diamond(3.71,3.84),'Char',.069)
    for y in (-1,1):
        for z in (-1,1):
            tri = [(.142*y,z0+.142*z),(3.22*y,z0+.142*z),(.142*y,z0+3.38*z)]
            b.loft_x([(-9.78,tri),(-9.981,tri),
                      (-10.12,[(.26*y,z0+.26*z),(2.77*y,z0+.26*z),(.26*y,z0+2.95*z)])],
                     'Ion',.036,1)


def receiver(b):
    studio.shell(b,[(-7.81,3.73,-4.55,1.16,.82),(-3.81,4.64,-5.35,3.46,1.15),
                    (8.29,4.61,-5.65,3.38,1.38),(14.,4.14,-6.74,2.46,1.02),
                    (19.69,3.48,-6.74,.11,.51),(35.41,3.48,-6.14,.11,.51)],
                 'Char',.12)
    # Surrounds and sloping cheeks are separate from the illuminated strike.
    for s in (-1,1):
        b.prism_xz([(-7.58,-3.52),(-1.2,2.98),(9.79,2.98),(14.23,1.81),
                    (17.27,-.47),(20.8,-.47),(20.8,-2.15),
                    (13.18,-2.15),(9.04,-5.41),(-5.87,-5.41)],
                   s*3.43,s*4.86,'Indigo',.24,2)
        b.prism_xz([(-6.97,-3.11),(-1.31,2.96),(9.66,2.96),(13.98,1.76),
                    (16.66,-.26),(13.23,-.26),(11.41,-1.27),
                    (10.24,-1.27),(8.86,-.21),(-3.65,-.21)],
                   4.66*s,4.99*s,'Shoulder',.105,2)
        b.prism_xz([(-6.8,-4.15),(8.55,-4.15),(12.17,-6.71),
                    (30.44,-6.71),(34.68,-5.19),(34.68,-6.23),
                    (32.52,-7.56),(11.49,-7.56),(8.06,-5.76),(-4.91,-5.76)],
                   s*3.02,s*3.93,'Indigo',.156)
        b.prism_xz([(9.23,-4.91),(13.45,-2.64),(34.66,-2.64),
                    (33.33,-4.55),(13.02,-4.55),(11.,-5.65)],
                   3.2*s,3.821*s,'Black',.13)
        b.prism_xz([(11.07,-4.26),(13.71,-3.09),(33.98,-3.09),
                    (33.17,-3.93),(13.89,-3.93),(11.49,-4.69)],
                   3.78*s,3.99*s,'Glass',.073)
        b.prism_xz([(12.42,-4.05),(13.99,-3.27),(33.37,-3.27),(32.94,-3.74),
                    (14.04,-3.74),(12.61,-4.26)],3.94*s,4.094*s,'Ion',.046)
        fastener(b,-4.41,4.86*s,-3.23,.389)
        fastener(b,9.28,4.86*s,-2.27,.36)
        fastener(b,30.94,3.47*s,-5.35,.367)
    studio.shell(b,[(-2.17,4.26,.17,3.14,.81),(1.34,4.35,.16,3.84,.88),
                    (9.01,4.14,.16,3.64,.78),(13.6,3.98,.16,2.92,.7),
                    (18.45,3.41,-.85,.61,.48)],'Shoulder',.12)
    b.box(5.37,0,3.75,6.51,3.68,.37,'Indigo',.14)
    for x in (3.27,4.46,5.65,6.84,8.03):
        b.box(x,0,3.924,.38,2.32,.081,'Char',.032,1)
    jewel(b)


def shaft(b,a):
    # A single fixed hexagonal shaft. The underside of the moving carriage
    # clears the two bright guide strips even at the return stop.
    shape=[(-2.15,.14),(2.15,.14),(3.01,-2.42),(2.15,-4.98),(-2.15,-4.98),(-3.01,-2.42)]
    endcap(b,18.13,61.93,shape,'Char',.14)
    endcap(b,61.87,62.16,shape,'Steel',.10)
    # Narrow proud rim leaves the front lamp recessed. Keep the geometric
    # center of the furthest lip on the existing single emission socket.
    bm=bmesh.new()
    rings=[[bm.verts.new((x,y*k,-2.42+(z+2.42)*k)) for y,z in shape]
           for x,k in ((62.06,1.),(62.35,1.),(62.35,.83),(62.06,.83))]
    for a1,a2 in zip(rings,rings[1:]+rings[:1]):
        for i in range(len(shape)):
            bm.faces.new((a1[i-1],a1[i],a2[i],a2[i-1]))
    b.add_bm(bm,'Steel',.068,2)
    endcap(b,62.10,62.20,[(y*.92,-2.42+(z+2.42)*.92) for y,z in shape],'Black',.041)
    endcap(b,62.17,62.26,[(-1.62,-3.52),(1.62,-3.52),(0,-.41)],'Glass',.04)
    endcap(b,62.235,62.309,[(-1.23,-3.28),(1.23,-3.28),(0,-1.56)],'Ion',.026)
    for s in (-1,1):
        b.box(30.64,s*1.56,.191,21.56,.42,.19,'Steel',.062,2)
        b.box(29.13,s*3.54,-1.16,12.19,.25,.52,'Steel',.071)
    # Yellow saddle over a continuous black underlayer. The wing at
    # either side leans forward over the last part of the cyan stripe.
    studio.shell(a,[(29.86,3.54,.47,1.13,.22),(30.87,4.21,.47,1.56,.47),
                    (38.27,4.21,.47,1.56,.47),(39.09,3.92,.47,1.27,.31)],'Lemon',.092)
    a.box(34.31,0,.49,8.73,3.84,.18,'Black',.07)
    for s in (-1,1):
        a.prism_xz([(30.54,1.27),(38.89,1.27),(36.45,-2.25),(27.94,-2.25)],
                   s*3.91,s*4.57,'Lemon',.185,3)
        a.prism_xz([(28.59,-1.97),(36.27,-1.97),(36.76,-1.27),(29.08,-1.27)],
                   4.50*s,4.607*s,'Lemon',.04)
        a.prism_xz([(28.56,-2.1),(31.19,.94),(33.41,.94),(30.99,-2.1)],
                   3.85*s,4.039*s,'Char',.052)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    stock(b)
    handle(b)
    receiver(b)
    shaft(b,a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def camera_basis(alternate=True):
    # Inverse of the stable 16:9 Prism view in ArenaViewModel.cpp.
    pitch,yaw,roll = (-1.2,-5.25,-9.5)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((55.75,-15.,-13.5))
    if alternate:
        # A wider reveal of the carriage, pivoted about the same muzzle.
        tip=Vector(SOCKETS['muzzle'])*.925
        target=mount+turn@tip
        turn=Matrix.Rotation(radians(11.),3,'Z') @ Matrix.Rotation(radians(2.),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
        mount=target-turn@tip
        # Unreal Tilt (-4,-5.5,5.5), Offset (4.58247,4.51666,-.44590).
    inverse = turn.transposed()
    eye = inverse @ (-mount)/.925
    return eye,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


def pose_camera(camera,alternate=False):
    eye,forward,up=camera_basis(alternate)
    camera.location=eye
    camera.rotation_euler=Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    camera.data.type='PERSP'
    camera.data.sensor_fit='HORIZONTAL'
    camera.data.sensor_width=36
    camera.data.lens=18/tan(radians(38))


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Prism studio')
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
            ('side',(22,145,-6),(22,0,-6),0,91),
            ('pickup',(-44,92,26),(19,0,-4),44,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-6),0,61),
            ('rear',(-79,0,-6),(0,0,-6),0,61),
            ('opposite',(21,-140,-6),(21,0,-6),0,91),
            ('glance',(-54,29,13),(9,0,-1),40,None),
            ('detail',(13,70,26),(25,0,-1),64,None),
            ('pulse',(13,70,26),(25,0,-1),64,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].location.x = -STROKE if active else 0
        level.default_value = 1.15 if active else 3.16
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
    objs[1].location.x = 0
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
            if tri.area<=.000055 or min((pts[tri.vertices[i]]-pts[tri.vertices[i-1]]).length for i in range(3))<=.001:
                print('small',mesh.materials[tri.material_index].name,tri.area,tri.center,flush=True)
        assert shortest>.001, (obj.name,'short edge',shortest)
        min_area = min(t.area for t in mesh.loop_triangles)
        assert min_area>.000055, (obj.name,'near-zero face normal',min_area)
        assert all(t.normal.length>.98 for t in mesh.loop_triangles)
        mats = [m.name.partition('.')[0] for m in mesh.materials]
        if exported:
            if obj == objs[0]:
                instrument_uv(obj,prism=True)
            assert len(faces)==len(mesh.polygons) and mesh.uv_layers.active
            assert all(-.001<=u<=1.001 for l in mesh.uv_layers.active.data for u in l.uv)
            expected = ['Chassis_'+NAME]+(['Ion'] if obj==objs[0] else [])
            assert sorted(mats)==expected, mats
        report[obj.name] = dict(triangles=len(faces),bounds=studio.bounds(pts),slots=mats,
                                min_edge_cm=shortest,min_area_cm2=min_area)
        print(obj.name,report[obj.name],flush=True)
        pieces.append((pts,faces))
    body,action = pieces
    fixed = BVHTree.FromPolygons(*body,all_triangles=True)
    # Both flanges are checked at the hard stops and at 0.5 mm intervals.
    lo,hi = studio.bounds(action[0])
    lo[0] -= STROKE
    gap = 10.
    for i in range(101):
        pts=[v-Vector((i*.05,0,0)) for v in action[0]]
        moving=BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        hits = fixed.overlap(moving)
        if hits:
            bf,af=hits[0]
            raise AssertionError(('Slide collision',i,body[0][body[1][bf][0]],pts[action[1][af][0]]))
        for v in pts:
            gap=min(gap,fixed.find_nearest(v)[-1])
    assert gap>.065, ('slide spacing',gap)
    front = max(v.x for v in body[0])
    lip = [v for v in body[0] if v.x>=front-.01]
    low,high = studio.bounds(lip)
    assert all(abs((low[i]+high[i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    grips = {}
    for key, point in [('rear',SOCKETS['grip_r']), ('world',SOCKETS['grip_l']), ('local',SUPPORT)]:
        hits = []
        for axis in ((0,1,0),(0,-1,0)) if key=='rear' else ((0,0,1),):
            direction = Vector(axis)
            hit = fixed.ray_cast(Vector(point)-direction*7,direction,10)[0]
            assert hit is not None, key
            hits.append(list(hit))
            print(key,hit,flush=True)
            assert (hit-Vector(point)).length<(2.65 if key=='rear' else 1), (key,hit)
        grips[key] = hits
    for x,z in [(-11.,-6.5),(-13.,-8.1),(11.37,-8.72)]:
        assert not fixed.ray_cast(Vector((x,10,z)),Vector((0,-1,0)),20)[0], (x,z)
    # The proximal four Ion panes all face the camera, separated by
    # actual negative space. Verify the two stroke stops in camera space.
    eye,forward,up=camera_basis()
    side=forward.cross(up)
    def project(p):
        ray=p-eye
        f=640/tan(radians(38))/ray.dot(forward)
        return [640+ray.dot(side)*f,360-ray.dot(up)*f]
    mesh=objs[0].data
    panes=[body[0][i] for p in mesh.polygons if mesh.materials[p.material_index].name=='Ion'
           for i in p.vertices if body[0][i].x<0]
    assert len(panes)>0
    for y in (-1.,1.):
        for h in (-1.,1.):
            ray=Vector((-9.9,y,3.74+h))-eye
            hit=fixed.ray_cast(eye,ray.normalized(),ray.length+.01)[2]
            assert hit is not None and mesh.materials[mesh.loop_triangles[hit].material_index].name=='Ion'
    uv=np.asarray([project(p) for p in panes])
    assert uv.max(axis=0)[1]<624, uv.max(axis=0)
    muzzle=project(Vector(SOCKETS['muzzle']))
    print('play',muzzle,'diamond',uv.min(axis=0),uv.max(axis=0),'slide gap',gap,flush=True)
    return dict(meshes=report,shift_cm=[-STROKE,0],samples=101,swept_box=[lo,hi],
                min_slide_vertex_gap=gap,contacts=grips,lip=[low,high],tip720=muzzle,
                diamond720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


def audit():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    objs = []
    for suffix in ('','_Action'):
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
    if '--audit' in sys.argv:
        audit()
        return
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'PrismBaked.blend'))
        forge.configure_cycles(bpy.context.scene,samples=8,use_gpu=True)
        render([bpy.data.objects['SM_'+NAME+suffix] for suffix in ('','_Action')],ROOT/'review')
        return
    folder = ROOT/('study' if STUDY else 'review')
    for d in (folder,ROOT/'fbx',ROOT/'textures'):
        d.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = .01
    bpy.context.preferences.filepaths.save_version = 0
    forge.configure_cycles(sc,samples=8,use_gpu=True)
    objs = make_meshes()
    source = measure(objs)
    if STUDY:
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'PrismStudy.blend'),compress=True)
        render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'PrismSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    instrument_uv(objs[0],prism=True,write=True)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'PrismBaked.blend'),compress=True)
    render(objs,folder)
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
    print('Prism complete',flush=True)


if __name__=='__main__':
    main()
