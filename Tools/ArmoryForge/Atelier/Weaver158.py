"""Build Weaver r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Weaver158'
STUDY = '--study' in sys.argv
ION = (.6,.116,1.)
GLOW = 'cb60ff'
SOCKETS = dict(grip_r=(2,0,-9.5),grip_l=(34,-15,-2),muzzle=(58.05,0,-.59))
SUPPORT = (35.6,15.77,-1.65)  # Blender Y is opposite Unreal Y.
AXIS = -.59
DIAL = Matrix.Translation((6.,6.835,-2.697)) @ Matrix.Rotation(radians(16.),4,'Z')


def palette():
    forge.MAT_DEFS.update({
        'Vane': ((1.,.696,.137),.31,.254,.376,(.82,.69,.54),2.7,(2,4,2),(0,0,0),0,.049,'paint'),
        'Recess': (( .157,.204,.284),.49,.263,.44,(.81,.49,.27),2.52,(1,3,2),(0,0,0),0,.051,'cast'),
        'Ivory': ((.91,.853,.746),.14,.232,.38,(.78,.72,.58),2.27,(1,3,2),(0,0,0),0,.042,'paint'),
        'Steel': ((.496,.494,.501),.71,.201,.32,(.79,.83,.88),2.3,(1,9,4),(0,0,0),0,.052,'metal'),
        'Char': ((.284,.319,.376),.62,.26,.43,(.48,.45,.46),2.9,(1,7,3),(0,0,0),0,.071,'cast'),
        'Black': ((.077,.071,.087),.14,.46,.58,(.136,.134,.125),5,(1,2,4),(0,0,0),0,.058,'grip'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    for name in ('Ivory','Vane','Steel','Char','Recess'):
        studio.scuff(mats[name],(.59,.53,.48))
    return mats


def spin(angle):
    return (Matrix.Translation((0,0,AXIS)) @ Matrix.Rotation(radians(angle),4,'X')
            @ Matrix.Translation((0,0,-AXIS)))



def rotor(b):
    # One bronze-yellow witness vane between the two fixed steel rims.
    b.cyl(24.61,0,AXIS,9.572,8.076,4.296,'Black',n=48,bevel=.233,segs=3)
    for x in (20.494,28.741):
        b.cyl(x,0,AXIS,1.013,8.629,7.254,'Char',n=48,bevel=.217,segs=3)
    for i in range(12):
        t=30*i+18
        b.arc_band(24.613,0,AXIS,7.539,7.793,9.196,t-12.7,t+12.7,
                   'Vane' if not i else 'Recess',n=7,bevel=.216)
        b.arc_band(24.613,0,AXIS,7.141,8.942,9.254,t-11.4,t+11.4,
                   'Vane' if not i else 'Char',n=6,bevel=.129)


def panel(b):
    # The violet sector and stamped shield sit together on the ivory cheek.
    def plate(outline,a,c,mat,r):
        b.prism_xz(outline,a,c,mat,r,2,DIAL)
    outline=[(-7.39,2.151),(-6.721,5.744),(-5.571,7.197),(5.068,7.197),
             (7.858,4.269),(7.858,-.976),(6.628,-2.229),(-3.471,-2.229),
             (-4.776,-1.014),(-6.681,-1.014)]
    plate(outline,-6.09,.031,'Recess',.316)
    plate([(x*.947,2.45+(z-2.45)*.939) for x,z in outline],-.354,.372,'Ivory',.219)
    plate([(-1.,2.128),(-.67,5.756),(4.71,5.756),(6.486,4.329),(6.649,2.128)],
          .286,.552,'Steel',.117)
    plate([(-.738,2.387),(-.484,5.527),(4.53,5.527),(6.191,4.205),(6.302,2.387)],
          .472,.612,'Black',.065)
    for i in range(8):
        pts=[]
        for radius in (4.985,3.043):
            for j in (-1,1) if radius>4 else (1,-1):
                t=radians(34.-i*7.4+2.55*j)
                pts.append((2.135+radius*sin(t),radius*cos(t)))
        plate(pts,.568,.739,'Ion',.04)
    for h in (.14,1.226):
        plate([(-.736,h),(-.587,h+.72),(5.977,h+.72),(5.818,h)],.283,.451,'Recess',.073)
        plate([(-.42,h+.149),(-.339,h+.543),(5.546,h+.543),(5.43,h+.149)],.428,.526,'Black',.036)
    shield=[(0,1.647),(.731,1.336),(1.579,1.257),(1.447,-.339),
            (1.16,-1.022),(0,-2.004),(-1.16,-1.022),(-1.447,-.339),(-1.579,1.257),(-.731,1.336)]
    for f,y1,y2,mat in ((1.,.267,.464,'Black'),(.675,.413,.506,'Steel')):
        plate([(x*f-3.955,z*f+3.291) for x,z in shield],y1,y2,mat,.04)
    for x,z in ((-5.678,1.052),(-5.345,5.57),(5.918,-.851),(3.336,6.414)):
        for r,y,mat in ((.359,.37,'Char'),(.213,.451,'Gunmetal'),(.102,.54,'Black')):
            b.cyl(*(DIAL@Vector((x,y,z))),.194,r,0,mat,n=8,axis='Y',bevel=.024,rot=(0,0,radians(16.)))


def casting(b):
    # Curved rear gearbox, with an arched carry frame over the moving drum.
    b.prism_xz([(-6.73,-2.186),(-6.73,1.39),(-4.6,4.488),(.644,4.919),
                (7.163,4.451),(12.962,2.184),(12.597,-3.83),(-4.531,-4.548)],
               -4.276,4.276,'Recess',.537,3)
    b.box(-6.36,0,-.346,1.878,7.939,4.469,'Char',.56,3)
    b.box(-7.005,0,-.395,.916,6.294,3.259,'Black',.309,2)
    for i in range(3):
        b.box(-7.483,0,-1.178+.823*i,.292,4.837,.337,'Recess',.113,2)
    b.box(-3.297,0,3.788,6.468,6.724,.992,'Recess',.293,3,(0,-.427,0))
    b.box(-3.953,0,3.813,4.091,3.128,.794,'Char',.319,3,(0,-.427,0))
    b.cyl(12.19,0,AXIS,13.297,6.579,0,'Recess',n=32,bevel=.712,segs=4)
    for x,w,r,mat in ((16.066,3.619,7.318,'Char'),(18.197,2.55,8.927,'Recess'),
                      (18.063,.481,9.018,'Steel'),(24.976,16.349,3.882,'Black'),
                      (31.189,2.953,9.095,'Recess'),(31.948,.492,9.146,'Steel'),
                      (33.565,2.317,7.35,'Char')):
        b.cyl(x,0,AXIS,w,r,0,mat,n=48,bevel=.158,segs=2)
    for s in (-1,1):
        b.prism_xz([(-3.729,2.48),(-1.628,5.457),(3.483,6.206),(13.911,6.206),
                    (16.047,3.53),(16.047,-2.731),(12.223,-4.497),(8.784,-4.497),
                    (6.029,-2.66),(-2.173,-2.66)],1.39*s,4.899*s,'Recess',.269,3)
        b.box(7.19,4.376*s,4.664,10.479,1.833,1.496,'Char',.216,3)
        b.box(7.19,5.227*s,4.685,7.486,.476,.644,'Black',.174,2)
        b.box(7.19,5.368*s,4.732,5.103,.397,.226,'Steel',.087,2)
        for x in (2.45,11.92):fastener(b,x,s*5.279,4.617,.324)
    panel(b)
    for i in range(6):
        b.box(6.512+i*1.472,-5.643,-1.197,.831,2.446,4.936,'Char',.188,2,(0,.359,0))
    arch=[(-.812,4.364),(2.898,7.108),(8.667,7.108),(13.931,11.509),(29.828,11.509),
          (34.146,6.518),(32.306,5.994),(29.202,9.855),(14.428,9.855),(9.073,5.374),(3.197,5.374)]
    b.prism_xz(arch,-1.957,1.957,'Recess',.326,3)
    b.box(20.94,0,11.327,13.34,3.397,.581,'Char',.233,3)
    b.box(20.614,0,9.961,8.72,2.951,.552,'BlackRubber',.193,3)
    b.box(20.614,.836,9.685,4.268,.87,.217,'Brass',.086,2)
    for s in (-1,1):
        for x,z in ((3.9,6.273),(14.38,10.696),(27.071,10.696)):
            fastener(b,x,1.931*s,z,.368)
    # Center recess and six offset ports. Both ports and ribs stay fixed as
    # the interior rotor coasts, keeping a physical top emitter at +3.91.
    for x,w,r,ri,mat,edge in [(38.036,10.388,5.851,0,'Black',.296),
                              (47.912,12.633,5.722,1.998,'Char',.226),
                              (49.71,16.68,2.513,2.059,'Recess',.117),
                              (49.211,16.553,2.162,1.912,'Black',.084),
                              (55.911,2.722,6.037,5.018,'Recess',.163),
                              (56.917,.573,6.098,5.62,'Steel',.098)]:
        b.cyl(x,0,AXIS,w,r,ri,mat,n=36,bevel=edge,segs=2)
    for i in range(6):
        t=radians(60*i)
        y,z=3.91*sin(t),AXIS+3.91*cos(t)
        b.cyl(55.935,y,z,3.954,1.574,1.23,'Gunmetal',n=24,bevel=.102)
        b.cyl(54.136,y,z,.613,1.308,0,'BlackRubber',n=24,bevel=.057)
        b.cyl(55.811,y,z,3.663,1.312,1.102,'Black',n=24,bevel=.065)
    for i in range(6):
        x=36.393+i*3.173
        for a in (5.,185.):
            b.arc_band(x,0,AXIS,2.896,5.236,6.491,a,a+170,'Recess',n=21,bevel=.203)
            b.arc_band(x+.997,0,AXIS,.502,6.231,6.559,a+2,a+168,'Char',n=19,bevel=.093)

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
    # The grip loop is entirely on the player's left, clear of all emitters.
    # Its fixed bracket fastens to the front collar beyond the rotating cage.
    start=len(b.v)
    b.cyl(34,15,3.995,1.84,2.798,0,'Recess',n=24,axis='Z',bevel=.24,segs=3,r_outer2=2.943)
    b.cyl(34,15,-2.91,12.681,1.943,0,'Char',n=20,axis='Z',bevel=.194,segs=2)
    for i in range(8):
        b.cyl(34,15,2.333-i*1.51,1.47,2.17,0,'BlackRubber',n=20,axis='Z',bevel=.146,segs=2)
    b.cyl(34,15,-9.153,1.094,2.23,0,'Brass',n=20,axis='Z',bevel=.183,segs=2)
    b.box(34,15,4.025,5.104,5.13,1.831,'Recess',.37,3)
    for s in (-1,1):
        b.box(34,15+s*2.838,3.951,4.141,.892,1.229,'Black',.241,3)
        b.box(34,15+s*3.262,3.958,3.642,.178,.513,'Brass',.067,2)
    b.box(33.616,9.878,4.933,3.029,11.644,1.921,'Recess',.312,3)
    b.box(33.654,9.895,5.778,.84,10.722,.546,'Char',.134,2)
    b.box(34.267,15,-10.236,4.069,4.432,2.115,'Recess',.326,3)
    b.box(33.539,9.546,-9.544,3.677,11.557,1.818,'Recess',.289,3,(-.235,0,0))
    b.box(33.557,5.109,-7.114,3.721,3.469,4.27,'Recess',.331,3,(-.369,0,0))
    fastener(b,34.593,17.186,-10.337,.409)
    # Relieve the lower palm side of the rubber and kick the bracket heel inboard.
    for i in range(start,len(b.v)):
        x,y,z=b.v[i]
        cut=min(1.,max(0.,(-z-4.7)/3.9))
        b.v[i]=(x,y-2.63*cut*min(1.,max(0.,(y-13.74)/3.26)),z)
    b.prism_xz([(-5.08,-2.134),(4.44,-3.132),(6.31,-4.654),(4.812,-5.12),
                (-3.62,-5.12),(-5.08,-3.05)],-3.037,3.037,'Recess',.321,3)
    b.box(-2.154,0,-5.024,4.518,8.889,.869,'BlackRubber',.245,3)
    b.prism_xz([(1.61,-3.77),(5.94,-3.77),(4.18,-9.66),(2.99,-14.66),
                (-1.25,-14.66),(-.21,-9.)],-1.78,1.78,'Char',.42,3)
    for i in range(5):
        h=-5.87-1.745*i
        b.box(2+(h+9.)*.265,0,h,4.55,4.01,1.86,'BlackRubber',.32,3,(0,.261,0))
    b.box(.63,0,-14.6,4.77,4.12,.9,'Brass',.213,3,(0,.113,0))
    for s in (-1,1):
        b.prism_xz([(.745,-5.148),(3.37,-5.148),(1.69,-11.86),(-.66,-11.86)],
                   1.533*s,2.024*s,'Black',.187,2)
        b.prism_xz([(.017,-3.389),(6.679,-3.389),(5.261,-5.401),(.018,-5.401)],
                   1.68*s,2.39*s,'Brass',.243,3)



def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    casting(b)
    handles(b)
    rotor(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def camera_basis(alternate=True):
    # Stable Relay framing. Camera basis converted to Blender coordinates.
    pitch,yaw,roll = (-3.8,-13.,-2.) if alternate else (-.5,-4.,-11.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((58.8,-24.4,-15.5)) if alternate else Vector((52.,-16.2,-12.25))
    inverse=turn.transposed()
    return inverse@(-mount)/.92,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('Weaver studio')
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
            ('side',(25.5,145,-1.5),(25.5,0,-1.5),0,76),
            ('pickup',(-39,86,29),(21,3,-2),42,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,4,-1.5),(0,4,-1.5),0,55),
            ('rear',(-79,4,-1.5),(0,4,-1.5),0,55),
            ('opposite',(24,-140,-3),(24,0,-3),0,72),
            ('glance',(-54,36,13),(12,0,-1),40,None),
            ('detail',(-17,57,24),(14,1,1),46,None),
            ('pulse',(-17,57,24),(14,1,1),46,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if '--quick' in sys.argv and key not in ('play','front','pickup','side'):
            continue
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = spin(44 if active else 0.)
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
            uv = mesh.uv_layers[0].data
            for t in mesh.loop_triangles:
                a,b,c = (uv[i].uv for i in t.loops)
                assert abs((b-a).cross(c-a))>1.e-12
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
    # From the front, verify both open recesses and a clear line to each.
    for z in (AXIS,AXIS+3.91):
        tip=fixed.ray_cast(Vector((100,0,z)),Vector((-1,0,0)))[0]
        assert tip and 42.<tip.x<54.5,(z,tip)
    grips = {}
    for key, point in [('rear',SOCKETS['grip_r']), ('world',SOCKETS['grip_l']), ('local',SUPPORT)]:
        hits = []
        for ray_axis in ((0,1,0),(0,-1,0)):
            direction = Vector(ray_axis)
            hit = fixed.ray_cast(Vector((point[0],abs(point[1]),point[2]))-direction*7,direction,10)[0]
            assert hit is not None, key
            hits.append(list(hit))
            print(key,hit,flush=True)
            seat_x = SOCKETS['grip_r' if key=='rear' else 'grip_l'][0]
            assert 1.90 < Vector((hit.x-seat_x,hit.y-(0 if key=="rear" else 15))).length < 2.49, (key,hit)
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
    assert uv.max(axis=0)[1]<666, uv.max(axis=0)
    muzzle=project(Vector(SOCKETS['muzzle']))
    print('play',muzzle,'sector',uv.min(axis=0),uv.max(axis=0),'gap',gap,flush=True)
    return dict(meshes=report,step_degrees=1,samples=360,
                min_sampled_gap_cm=gap,contacts=grips,lip=[low,high],tip720=muzzle,
                sector720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


def meter_uv(body,write=False):
    # The arc fills left to right as seen from the player's left rear.
    # Keep each sector constant in UV1 and leave the atlas in UV0 unchanged.
    mesh = body.data
    atlas = mesh.uv_layers[0]
    if write:
        assert len(mesh.uv_layers)==1
        mesh.uv_layers.new(name='MeterRows',do_init=False)
        mesh.uv_layers.active = atlas
        atlas.active_render = True
    assert len(mesh.uv_layers)==2
    cells = [0]*8
    tags = mesh.uv_layers[1].data
    for p in mesh.polygons:
        target = (0.,0.)
        if mesh.materials[p.material_index].name=='Ion':
            x,y,z = DIAL.inverted() @ body.matrix_world @ p.center
            pos = (34.-atan2(x-2.135,z)*360./tau)/7.4
            row = round(pos)
            assert abs(pos-round(pos))<.43 and .55<y<.75 and 0<=row<8
            cells[row]+=1
            target = ((row+.5)/8,.5)
        for idx in p.loop_indices:
            if write:
                tags[idx].uv = target
            assert all(abs(a-b)<1e-5 for a,b in zip(tags[idx].uv,target)), p.index
    assert min(cells)>0 and len(set(cells))==1,cells
    return dict(sectors=8,triangles=cells,channel=1)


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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'WeaverBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'WeaverStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'WeaverSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    meter_uv(objs[0],write=True)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'WeaverBaked.blend'),compress=True)
    if '--fast' not in sys.argv:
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
    print('Weaver complete',flush=True)


if __name__=='__main__':
    main()
