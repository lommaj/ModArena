"""Build Bastion r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Bastion158'
STUDY = '--study' in sys.argv
ION = (.035,.80,1.)
GLOW = '35e7ff'
SOCKETS = dict(grip_r=(2,0,-9.5),grip_l=(18,0,-7),muzzle=(56.5,0,-.38))
SUPPORT = (19.6,.77,-10.65)  # Blender Y is opposite Unreal Y.
AXIS = -.38
DIAL = Matrix.Translation((1.,5.744,.88)) @ Matrix.Rotation(radians(24.),4,'Z')


def palette():
    forge.MAT_DEFS.update({
        'Clay': ((.878,.387,.129),.31,.254,.376,(.82,.69,.54),2.7,(2,4,2),(0,0,0),0,.049,'paint'),
        'Recess': ((.491,.192,.068),.49,.263,.44,(.81,.49,.27),2.52,(1,3,2),(0,0,0),0,.051,'cast'),
        'Ivory': ((1.,.882,.638),.14,.232,.38,(.78,.72,.58),2.27,(1,3,2),(0,0,0),0,.042,'paint'),
        'Shield': ((.396,.856,.964),.13,.19,.34,(.67,.88,.99),2.4,(1,3,2),(.12,.86,.984),1.4,.02,'paint'),
        'Steel': ((.496,.494,.501),.71,.201,.32,(.79,.83,.88),2.3,(1,9,4),(0,0,0),0,.052,'metal'),
        'Char': ((.226,.231,.249),.62,.26,.43,(.48,.45,.46),2.9,(1,7,3),(0,0,0),0,.071,'cast'),
        'Black': ((.077,.071,.087),.14,.46,.58,(.136,.134,.125),5,(1,2,4),(0,0,0),0,.058,'grip'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    for name in ('Ivory','Clay','Steel','Char','Recess'):
        studio.scuff(mats[name],(.59,.53,.48))
    return mats


def spin(angle):
    return (Matrix.Translation((0,0,AXIS)) @ Matrix.Rotation(radians(angle),4,'X')
            @ Matrix.Translation((0,0,-AXIS)))


def rotor(b):
    # Six indexed shoes, a single ivory time mark on the player-facing one.
    b.cyl(11.57,0,AXIS,6.51,4.736,2.207,'Char',n=48,bevel=.224,segs=3)
    for x in (8.87,14.27):
        b.cyl(x,0,AXIS,.57,4.849,3.49,'Steel',n=48,bevel=.128,segs=2)
    for i in range(6):
        t=60*i
        b.arc_band(11.57,0,AXIS,5.351,4.396,5.79,t-25,t+25,'Black',n=10,bevel=.168)
        b.arc_band(11.57,0,AXIS,5.543,5.397,6.125,t-23,t+23,'Char',n=10,bevel=.19)
        b.arc_band(11.57,0,AXIS,5.678,5.972,6.467,t-6,t+6,
                   'Ivory' if i==0 else 'Steel',n=4,bevel=.11)


def dial(b):
    # Recessed into a cheek canted towards the eye. The support cooldown
    # illuminates the ring independently of the small permanent shield.
    for h,w,r,ri,mat in [(-1.11,2.98,3.893,0,'Clay'),(.183,.725,3.439,0,'Char'),
                          (.545,.283,3.221,2.992,'Steel'),(.503,.222,3.084,0,'Black')]:
        b.cyl(*(DIAL@Vector((0,h,0))),w,r,ri,mat,n=48,axis='Y',bevel=.067,rot=(0,0,radians(24.)))
    for i in range(12):
        pts=[]
        for radius,sign in ((2.697,1),(2.036,-1)):
            for j in range(-2,3):
                t=radians(30*i+6.25*j*sign)
                pts.append((-radius*sin(t),radius*cos(t)))
        b.prism_xz(pts,.563,.716,'Ion',.042,1,DIAL)
    shield=[(0,1.095),(.983,.749),(.843,-.242),(.565,-.718),(0,-1.173),
            (-.565,-.718),(-.843,-.242),(-.983,.749)]
    b.prism_xz(shield,.565,.728,'Shield',.055,2,DIAL)
    b.prism_xz([(x*.742,z*.742) for x,z in shield],.687,.757,'Char',.024,1,DIAL)


def casting(b):
    # Undercut rear enamel, staggered dovetails and splayed upper sight.
    b.prism_xz([(-7.2,-2.186),(-7.11,.843),(-3.66,4.126),(.392,4.462),
                (4.368,4.102),(7.723,1.717),(7.875,-3.83),(-4.531,-4.548)],
               -4.276,4.276,'Char',.498,3)
    for s in (-1,1):
        b.prism_xz([(-6.91,-.912),(-6.534,.875),(-3.058,4.531),
                    (4.225,4.775),(7.498,2.271),(7.719,-2.421),
                    (5.501,-2.439),(3.885,-3.114),(-2.395,-3.114),(-4.05,-.912)],
                   2.539*s,4.618*s,'Clay',.33,3)
        b.box(-5.315,s*4.062,-1.771,3.406,1.215,.966,'Steel',.173,2)
        for x,z in [(-4.51,.648),(5.737,2.672),(6.219,-1.231)]:
            fastener(b,x,s*4.631,z,.339)
    b.box(-2.144,0,3.865,5.748,3.984,1.948,'Black',.243,3,(0,-.235,0))
    b.box(-1.919,0,4.487,3.623,3.271,.986,'Steel',.183,2,(0,-.235,0))
    # Sloped back panel and deeply recessed vents remain visible in play.
    b.box(-5.431,0,2.325,4.892,5.321,.865,'Char',.242,2,(0,-.757,0))
    for i in range(3):
        b.box(-6.113+i*.871,0,2.196+i*.831,.789,4.452,.451,'Black',.117,2,(0,-.757,0))
    b.box(-7.055,0,-.825,.841,6.566,2.165,'Recess',.231,3)
    b.box(-7.411,0,-.692,.471,5.532,1.356,'Black',.177,3)
    b.box(-7.652,0,-.681,.148,4.976,.537,'Steel',.068,2)
    dial(b)
    # Solid fixed core connects the halves through the rotating sleeve.
    b.cyl(12.,0,AXIS,12.,1.973,0,'Black',n=36,bevel=.12)
    for x in (7.536,15.635):
        b.cyl(x,0,AXIS,1.204,4.633,0,'Char',n=48,bevel=.195,segs=2)
        b.cyl(x,0,AXIS,.842,4.748,3.492,'Steel',n=48,bevel=.115)
    b.prism_xz([(4.581,3.175),(7.803,6.896),(15.375,6.896),(18.375,4.037),
                (16.622,3.105),(14.589,6.277),(8.442,6.277),(5.888,2.641)],
               -1.091,1.091,'Char',.166,2)
    b.prism_xz([(5.132,3.726),(7.935,7.091),(15.381,7.091),(17.3,5.106),
                (16.816,4.861),(15.1,6.714),(8.103,6.714),(5.451,3.209)],
               -.869,.869,'Steel',.109,2)
    # A reinforced forward shroud with exposed dark ribs, uninterrupted bore.
    for x,w,ro,ri,mat,edge in [
            (20.31,9.772,4.721,0,'Char',.24),
            (29.47,11.174,5.85,0,'Black',.393),
            (41.019,15.958,6.061,4.468,'Char',.315),
            (44.831,20.634,4.869,4.193,'Black',.116),
            (48.007,4.272,6.572,4.868,'Black',.184),
            (49.173,1.93,6.718,5.885,'Steel',.186),
            (51.732,3.402,7.439,4.793,'Char',.357),
            (54.923,3.154,7.435,4.397,'Steel',.199),
            (54.356,.491,7.478,6.963,'Char',.079),
            (55.416,1.824,5.413,4.058,'Char',.159),
            (55.231,1.667,4.243,3.962,'Black',.09)]:
        b.cyl(x,0,AXIS,w,ro,ri,mat,n=48,bevel=edge,segs=2)
    for x in (26.776,32.402,38.511,44.274):
        b.cyl(x,0,AXIS,1.714,6.481,5.37,'Char',n=40,bevel=.211,segs=2)
        b.cyl(x-.275,0,AXIS,.591,6.677,5.81,'Steel',n=40,bevel=.098)
    b.arc_band(31.44,0,AXIS,32.268,4.279,6.763,48,132,'Recess',n=22,bevel=.25)
    b.arc_band(34.872,0,AXIS,21.124,4.378,6.767,248,292,'Char',n=12,bevel=.171)
    for s in (-1,1):
        b.prism_xz([(14.982,3.59),(17.258,7.289),(22.691,7.289),(25.41,5.478),
                    (45.224,5.478),(47.516,3.344),(46.04,1.4),(32.4,1.4),
                    (29.86,.33),(23.375,.33),(21.826,1.85),(17.69,2.125)],
                   1.732*s,5.762*s,'Clay',.284,3)
        b.prism_xz([(27.141,2.136),(28.117,3.77),(40.684,3.77),(39.549,2.136)],
                   5.567*s,5.86*s,'Char',.121,2)
        for x in (18.221,25.071,43.609):
            fastener(b,x,5.773*s,3.674,.417)
        b.box(34.671,s*4.121,-4.714,21.337,3.546,2.802,'Clay',.385,3)
        b.box(34.864,s*5.747,-4.671,13.998,.651,1.303,'Recess',.19,2)
        for x in (24.413,44.228):
            fastener(b,x,5.906*s,-4.645,.385)
    b.box(33.842,0,6.441,20.824,5.178,.845,'Char',.246,2)
    for i in range(7):
        b.box(25.585+2.644*i,0,6.807,1.869,4.858,.73,'Clay',.18,2,(0,.127,0))
    b.box(19.932,0,6.797,5.614,6.182,1.536,'Clay',.292,3)
    for i in (-1,0,1):
        b.box(19.922,i*1.565,7.472,3.469,.764,.36,'Char',.138,2)


def handles(b):
    # Open knuckle guard below the drum. The raised bar continues into
    # the post. The index curls against a separate graphite lever.
    b.prism_xz([(6.831,-3.541),(8.001,-3.566),(8.063,-7.224),
                (16.86,-7.224),(16.86,-8.351),(10.817,-8.351),
                (9.543,-11.238),(8.463,-11.238),(8.29,-8.226),(7.079,-7.868)],
               -1.186,1.186,'Char',.197,2)
    b.box(13.24,0,-7.299,5.33,2.769,.53,'Steel',.151,2)
    b.prism_xz([(5.597,-4.021),(6.933,-4.021),(5.093,-8.541),
                (4.907,-9.597),(4.465,-9.597),(4.646,-8.053)],
               -.727,.727,'Steel',.141,2)
    # Separate fixed grips. The short front post seats the raised support
    # palm. The raked rubber rear grip keeps the full thumb ledge.
    b.cyl(18.,0,-5.005,1.84,2.798,0,'Clay',n=24,axis='Z',bevel=.24,segs=3,r_outer2=2.943)
    b.cyl(18.,0,-10.059,8.711,1.943,0,'Char',n=20,axis='Z',bevel=.194,segs=2)
    for i in range(5):
        b.cyl(18.,0,-6.667-i*1.51,1.47,2.17,0,'BlackRubber',n=20,axis='Z',bevel=.146,segs=2)
    b.cyl(18.,0,-14.22,.78,2.23,0,'Clay',n=20,axis='Z',bevel=.183,segs=2)
    b.cyl(18.,0,-14.57,.144,1.58,1.32,'Gunmetal',n=20,axis='Z',bevel=.046)
    # Ribbed rubber face and orange spine on the stationary pad.
    b.box(18.,0,-4.975,5.104,5.13,1.831,'Clay',.37,3)
    for s in (-1,1):
        b.box(18.,s*2.838,-5.049,4.141,.892,1.229,'Black',.241,3)
        b.box(18.,s*3.262,-5.042,3.642,.178,.513,'Steel',.067,2)
    b.prism_xz([(-5.08,-2.134),(4.44,-3.132),(6.31,-4.654),(4.812,-5.12),
                (-3.62,-5.12),(-5.08,-3.05)],-3.037,3.037,'Recess',.321,3)
    b.box(-2.154,0,-5.024,4.518,8.889,.869,'BlackRubber',.245,3)
    b.prism_xz([(1.61,-3.77),(5.94,-3.77),(4.18,-9.66),(2.99,-14.66),
                (-1.25,-14.66),(-.21,-9.)],-1.78,1.78,'Char',.42,3)
    for i in range(5):
        h=-5.87-1.745*i
        b.box(2+(h+9.)*.265,0,h,4.55,4.01,1.86,'BlackRubber',.32,3,(0,.261,0))
    b.box(.63,0,-14.6,4.77,4.12,.9,'Clay',.213,3,(0,.113,0))
    for s in (-1,1):
        b.prism_xz([(.745,-5.148),(3.37,-5.148),(1.69,-11.86),(-.66,-11.86)],
                   1.533*s,2.024*s,'Black',.187,2)
        b.prism_xz([(.017,-3.389),(6.679,-3.389),(5.261,-5.401),(.018,-5.401)],
                   1.68*s,2.39*s,'Clay',.243,3)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    casting(b)
    handles(b)
    rotor(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def camera_basis(alternate=True):
    # Stable Relay framing. Camera basis converted to Blender coordinates.
    pitch,yaw,roll = (-5.4,-14.7,-2.) if alternate else (.2,2.5,-11.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((58.8,-24.4,-12.72)) if alternate else Vector((52.,-16.2,-12.25))
    inverse=turn.transposed()
    return inverse@(-mount),inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


def pose_camera(camera,alternate=False):
    eye,forward,up=camera_basis(alternate)
    camera.location=eye
    camera.rotation_euler=Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    camera.data.type='PERSP'
    camera.data.sensor_fit='HORIZONTAL'
    camera.data.sensor_width=36
    camera.data.lens=18/tan(radians(37))


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Bastion studio')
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
            ('side',(24,145,-3),(24,0,-3),0,72),
            ('pickup',(-32,76,23),(20,0,-4.4),42,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,49),
            ('rear',(-79,0,-1),(0,0,-1),0,49),
            ('opposite',(24,-140,-3),(24,0,-3),0,72),
            ('glance',(-54,36,13),(12,0,-1),40,None),
            ('detail',(-17,45,18),(8,0,1),64,None),
            ('pulse',(-17,45,18),(8,0,1),64,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = spin(60 if active else 0.)
        level.default_value = 5.1 if active else 2.6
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
            if tri.area<=.000055 or min((pts[tri.vertices[i]]-pts[tri.vertices[i-1]]).length for i in range(3))<=.001:
                print('small',mesh.materials[tri.material_index].name,tri.area,tri.center,flush=True)
        assert shortest>.001, (obj.name,'short edge',shortest)
        min_area = min(t.area for t in mesh.loop_triangles)
        assert min_area>.000055, (obj.name,'near-zero face normal',min_area)
        assert all(t.normal.length>.98 for t in mesh.loop_triangles)
        mats = [m.name.partition('.')[0] for m in mesh.materials]
        if exported:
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
    connected(body[1],body[0],fixed)
    connected(action[1],action[0],BVHTree.FromPolygons(*action,all_triangles=True))
    gap = 10.
    for i in range(360):
        turn = spin(i)
        pts=[turn @ p for p in action[0]]
        moving=BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        hits=fixed.overlap(moving)
        if hits:
            bf,af=hits[0]
            raise AssertionError(('Collar collision',i,body[0][body[1][bf][0]],pts[action[1][af][0]]))
        if i%6==0:
            gap=min(gap,min(fixed.find_nearest(v)[-1] for v in pts))
    assert gap>.065, ('collar spacing',gap)
    front = max(v.x for v in body[0])
    lip = [v for v in body[0] if v.x>=front-.01]
    low,high = studio.bounds(lip)
    assert all(abs((low[i]+high[i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    assert max(v.x for v in action[0]) < front
    assert min(Vector((p.y,p.z-AXIS)).length for p in action[0]) > 2.17
    grips = {}
    for key, point in [('rear',SOCKETS['grip_r']), ('world',SOCKETS['grip_l']), ('local',SUPPORT)]:
        hits = []
        for ray_axis in ((0,1,0),(0,-1,0)):
            direction = Vector(ray_axis)
            hit = fixed.ray_cast(Vector(point)-direction*7,direction,10)[0]
            assert hit is not None, key
            hits.append(list(hit))
            print(key,hit,flush=True)
            seat_x = SOCKETS['grip_r' if key=='rear' else 'grip_l'][0]
            assert 1.90 < Vector((hit.x-seat_x,hit.y)).length < 2.49, (key,hit)
        grips[key] = hits
    eye,forward,up=camera_basis()
    side=forward.cross(up)
    def project(p):
        ray=p-eye
        f=640/tan(radians(37))/ray.dot(forward)
        return [640+ray.dot(side)*f,360-ray.dot(up)*f]
    mesh=objs[0].data
    panes=[body[0][i] for p in mesh.polygons if mesh.materials[p.material_index].name=='Ion'
           for i in p.vertices]
    assert len(panes)>0
    uv=np.asarray([project(p) for p in panes])
    assert uv.max(axis=0)[1]<624, uv.max(axis=0)
    muzzle=project(Vector(SOCKETS['muzzle']))
    print('play',muzzle,'ring',uv.min(axis=0),uv.max(axis=0),'gap',gap,flush=True)
    return dict(meshes=report,step_degrees=60,samples=360,
                min_sampled_gap_cm=gap,contacts=grips,lip=[low,high],tip720=muzzle,
                ring720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


def meter_uv(body,write=False):
    # Clockwise from twelve when seen from the left cheek.
    # Keep each sector constant in UV1 and leave the atlas in UV0 unchanged.
    mesh = body.data
    atlas = mesh.uv_layers[0]
    if write:
        assert len(mesh.uv_layers)==1
        mesh.uv_layers.new(name='MeterRows',do_init=False)
        mesh.uv_layers.active = atlas
        atlas.active_render = True
    assert len(mesh.uv_layers)==2
    cells = [0]*12
    tags = mesh.uv_layers[1].data
    for p in mesh.polygons:
        target = (0.,0.)
        if mesh.materials[p.material_index].name=='Ion':
            x,y,z = DIAL.inverted() @ body.matrix_world @ p.center
            pos = atan2(-x,z)*12/tau
            row = round(pos)%12
            assert abs(pos-round(pos))<.43 and .55<y<.73
            cells[row]+=1
            target = ((row+.5)/12,.5)
        for idx in p.loop_indices:
            if write:
                tags[idx].uv = target
            assert all(abs(a-b)<1e-5 for a,b in zip(tags[idx].uv,target)), p.index
    assert min(cells)>0 and len(set(cells))==1,cells
    return dict(sectors=12,triangles=cells,channel=1)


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
    report['meter'] = meter_uv(objs[0])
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'BastionBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'BastionStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'BastionSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    meter_uv(objs[0],write=True)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'BastionBaked.blend'),compress=True)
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
    print('Bastion complete',flush=True)


if __name__=='__main__':
    main()
