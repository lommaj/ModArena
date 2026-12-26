"""Build Surge r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Surge158'
STUDY = '--study' in sys.argv
ION = (1.,.05781,.25415)
GLOW = 'ff448a'
SOCKETS = dict(grip_r=(2,0,-8.5),grip_l=(19,0,-5.5),muzzle=(47.19,0,-1.18))
SUPPORT = (28.41,1.112,-8.996)
AXIS = -1.18
DIAL = Matrix.Translation((-5.46,0,-.63)) @ Matrix.Rotation(radians(90.),4,'Z')


def palette():
    forge.MAT_DEFS.update({
        'Vane': ((.983,.168,.605),.235,.171,.285,(.82,.69,.54),2.7,(2,4,2),(0,0,0),0,.049,'paint'),
        'Recess': (( .157,.204,.284),.49,.263,.44,(.81,.49,.27),2.52,(1,3,2),(0,0,0),0,.051,'cast'),
        'Ivory': ((.87,.827,.758),.58,.234,.36,(.78,.72,.58),2.27,(1,3,2),(0,0,0),0,.042,'paint'),
        'Plum': ((.332,.162,.299),.407,.155,.28,(.89,.78,.81),2.5,(1,2,3),(0,0,0),0,.051,'paint'),
        'Steel': ((.655,.641,.613),.71,.201,.32,(.79,.83,.88),2.3,(1,9,4),(0,0,0),0,.052,'metal'),
        'Char': ((.284,.319,.376),.62,.26,.43,(.48,.45,.46),2.9,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.146,.154,.18),.164,.416,.562,(.14,.18,.15),5.,(1,1,4),(0,0,0),0,.068,'grip'),
        'Black': ((.077,.071,.087),.14,.46,.58,(.136,.134,.125),5,(1,2,4),(0,0,0),0,.058,'grip'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    for name in ('Plum','Ivory','Vane','Steel','Char','Recess'):
        studio.scuff(mats[name],(.59,.53,.48))
    return mats


def spin(angle):
    return (Matrix.Translation((0,0,AXIS)) @ Matrix.Rotation(radians(angle),4,'X')
            @ Matrix.Translation((0,0,-AXIS)))



def rotor(b):
    # Four enamel coils and a single interrupted titanium witness across
    # them. Its axial offset makes the 45-degree step visible at a glance.
    b.cyl(21.7,0,AXIS,7.46,3.506,2.246,'Black',n=36,bevel=.107,segs=1)
    for x in (18.433,24.967):
        b.cyl(x,0,AXIS,.756,3.912,3.194,'Char',n=36,bevel=.11,segs=1)
    for i in range(4):
        x=19.58+1.408*i
        b.cyl(x,0,AXIS,1.306,3.757,3.347,'Recess',n=36,bevel=.086,segs=1)
        b.cyl(x,0,AXIS,.969,3.921,3.492,'Vane',n=36,bevel=.126,segs=1)
        for t in range(0,360,90):
            b.arc_band(x,0,AXIS,.602,3.824,3.951,t+32,t+94,'Vane',n=7,bevel=.034)
    b.arc_band(21.684,0,AXIS,6.84,3.447,4.054,11.,25.,'Black',n=5,bevel=.071)
    b.arc_band(21.321,0,AXIS,5.35,3.989,4.127,14.,22.,'Ivory',n=4,bevel=.049)
    b.arc_band(24.61,0,AXIS,.534,3.989,4.127,14.,22.,'Ivory',n=4,bevel=.049)


def panel(b):
    # An inset badge on the rear ceramic heel, readable over the knuckles.
    outline=[(-3.338,-.844),(-1.229,2.696),(1.229,2.696),(3.338,-.844),
             (2.844,-2.348),(-2.844,-2.348)]
    for scale,d0,d1,mat,r in [(1.,-3.731,.012,'Char',.306),(.904,-.284,.216,'Black',.192),
                              (.824,.094,.391,'Steel',.126),(.789,.246,.477,'Black',.079),
                              (.718,.363,.606 ,'Plum',.089)]:
        b.prism_xz([(x*scale,z*scale) for x,z in outline],d0,d1,mat,r,3,DIAL)
    for h in (-1.05,0,1.05):
        b.prism_xz([(-1.053,h-.181),(0,h+.433),(1.053,h-.181),
                    (1.053,h-.417),(0,h+.105),(-1.053,h-.417)],.562,.731,'Ion',.053,2,DIAL)


def casting(b):
    # Ceramic receiver with rolled shoulders and a recessed graphite sill.
    b.prism_xz([(-4.915,.783),(-.939,2.947),(11.216,3.604),(15.692,1.489),
                (16.583,-2.541),(11.481,-4.002),(-2.928,-4.002)],
               -3.011,3.011,'Recess',.739,4)
    for s in (-1,1):
        b.prism_xz([(-4.29,.061),(-.581,2.721),(10.846,3.103),(13.791,1.048),
                    (11.892,-.976),(-2.657,-1.624)],1.861*s,3.719*s,'Plum',.742,5)
        b.prism_xz([(-1.667,-1.166),(12.044,-.524),(15.414,1.827),(16.181,1.45),
                    (12.408,-1.769),(-.954,-2.413)],2.684*s,3.733*s,'Char',.213,3)
        b.prism_xz([(9.231,-.986),(10.952,-.902),(11.739,-.482),(9.889,-.547)],
                   3.656*s,3.826*s,'Vane',.062,2)
        fastener(b,.551,3.744*s,-1.747,.254)
        fastener(b,8.48,3.718*s,-1.192,.232)
    b.prism_xz([(-4.935,1.414),(-.182,3.389),(4.34,3.713),(5.955,4.427),
                (16.882,4.427),(18.69,3.641),(17.715,3.641),(17.715,2.164),
                (2.473,1.604),(-4.935,.159)],-1.12,1.12,'Char',.294,3)
    b.box(11.335,0,4.351,10.148,1.817,.386,'Black',.164,3)
    b.box(11.335,0,4.519,9.594,.963,.238,'Vane',.096,3)
    panel(b)
    # A fixed spindle carries the bearing while the side windows stay open.
    b.cyl(21.986,0,AXIS,18.773,1.962,0,'Black',n=36,bevel=.22,segs=2)
    b.cyl(15.117,0,AXIS,5.37,3.946,0,'Char',n=48,bevel=.262,segs=3)
    b.cyl(16.966,0,AXIS,1.186,4.073,3.657,'Recess',n=36,bevel=.145,segs=1)
    b.cyl(33.332,0,AXIS,15.356,3.639,0,'Recess',n=48,bevel=.244,segs=3)
    for x in (26.483,31.55,36.132,40.308):
        b.cyl(x,0,AXIS,1.287,3.847,3.363,'Black',n=36,bevel=.164,segs=1)
    b.cyl(43.591,0,AXIS,6.846,4.019,1.812,'Plum',n=48,r_outer2=2.926,bevel=.285,segs=3)
    b.cyl(46.814,0,AXIS,.752,2.906,1.576,'Char',n=48,bevel=.162,segs=3)
    b.cyl(43.799,0,AXIS,6.43,1.955,1.489,'Black',n=36,bevel=.092,segs=1)
    b.cyl(46.957,0,AXIS,.311,2.019,1.728,'Steel',n=36,bevel=.081,segs=1)
    b.prism_xz([(14.151,2.019),(16.49,3.988),(24.716,3.988),(28.529,2.891),
                (40.696,2.891),(41.758,1.53),(29.758,1.011),(25.557,3.127),
                (17.883,3.127),(15.637,1.143)],-2.795,2.795,'Plum',.23,3)
    b.box(34.426,0,2.962,11.534,1.393,.292,'Char',.135,2)
    b.box(34.433,0,3.117,10.79,.717,.175,'Vane',.071,2)
    for s in (-1,1):
        # Short brushed wings rise over each open window. Three vents
        # and a restrained registration stripe break up their solid planes.
        b.prism_xz([(11.757,-.807),(15.228,2.286),(16.858,3.996),(24.997,3.996),
                    (28.246,1.942),(40.398,1.942),(42.347,-.112),(27.741,-.112),
                    (24.891,2.038),(17.217,2.038),(12.413,-1.491)],
                   3.314*s,4.441*s,'Steel',.207,3)
        b.prism_xz([(12.876,-2.148),(16.469,-4.958),(16.469,-5.674),(25.184,-5.674),
                    (28.011,-4.344),(40.378,-4.344),(41.991,-2.349),(27.696,-2.349),
                    (24.471,-4.193),(17.059,-4.193),(15.758,-2.148)],
                   3.438*s,4.141*s,'Steel',.194,3)
        b.prism_xz([(7.356,-2.136),(9.393,-4.621),(14.568,-4.621),(12.882,-2.136)],
                   2.12*s,3.868*s,'Steel',.224,3)
        for i in range(3):
            b.box(9.885+i*1.14,s*3.851,-3.349,.513,.159,1.49,'Black',.077,2,(0,-.53,0))
            for h,angle,w in [(.937,.678,4.419),(-3.258,-.678,4.134)]:
                b.box(32.273+i*2.904,s*w,h,.671,.163,1.161,'Black',.073,2,(0,angle,0))
        for x in (30.126,34.012):
            b.box(x,3.624*s,-1.931,1.901,.294,.296,'Vane',.093,2)
        for x,z in ((17.995,3.046),(24.531,3.046),(28.491,1.033),(39.477,.758)):
            fastener(b,x,4.43*s,z,.303)


def handles(b):
    # The carbine grip sits beneath a short raised ceramic heel.
    from Skip158 import handle
    n=len(b.v)
    handle(b)
    b.box(1.114,0,-4.232,3.461,3.926,.877,'Char',.212,3)
    b.prism_xz([(-5.77,-1.349),(-5.427,-.874),(-3.802,-.804),(.314,-.804),
                (-.443,-1.421)],-2.197,2.197,'Char',.238,3)
    b.prism_xz([(-5.54,-1.385),(-5.36,-.935),(-3.832,-.854),(-2.12,-.854),
                (-2.856,-1.385)],2.037,2.611,'BlackRubber',.119,2)
    b.box(4.52,0,-.782,8.465,3.383,1.534,'Coal',.216)
    b.prism_xz([(8.531,-.041),(8.531,-4.642),(9.973,-4.642),(12.688,-3.087),
                (12.688,-.041)],-1.397,1.397,'Char',.134)
    b.v[n:]=[(x+1.,y,z-4.45) for x,y,z in b.v[n:]]
    b.box(6.207,0,-4.34,14.528,4.279,1.581,'Plum',.354,3)
    b.box(-2.19,0,-4.486,5.84,4.886,1.721,'Recess',.387,3)
    # Seat the palm under the fixed bridge, forward of the exposed coil.
    b.box(14.011,0,-4.348,7.234,4.134,3.338,'Recess',.49,3)
    b.box(23.827,0,-5.941,15.861,4.19,1.068,'Char',.274,3)
    n=len(b.v)
    b.box(20.176,0,-6.11,14.458,4.112,3.749,'Black',.479,3)
    b.prism_xz([(12.237,-5.229),(12.237,-8.017),(14.589,-10.116),(24.181,-10.116),
                (26.348,-8.123),(26.348,-5.229)],-2.369,2.369,'BlackRubber',.369,3)
    for s in (-1,1):
        b.prism_xz([(12.71,-6.046),(12.71,-7.861),(14.689,-9.776),(24.093,-9.776),
                    (25.82,-8.031),(25.82,-6.046)],2.219*s,2.506*s,'Char',.115,2)
        for i in range(11):
            b.box(14.763+i*.952,2.491*s,-7.968,.551,.191,2.576,'Black',.086,2,(0,-.347,0))
    for i in range(9):
        b.box(15.386+i*.973,0,-10.097,.61,4.27,.154,'Black',.059,2)
    b.v[n:]=[(x+6.,y,z-1.3) for x,y,z in b.v[n:]]
    b.box(29.49,4.271,-3.509,4.79,.619,1.467,'Recess',.217,3)
    b.box(29.479,4.528,-3.498,4.255,.191,.841,'BlackRubber',.089,2)
    b.box(25.67,-2.561,-10.884,3.451,.423,.826,'BlackRubber',.156,2)
    b.box(32.112,0,-4.786,5.941,3.832,1.921,'Char',.285,3)

def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    casting(b)
    handles(b)
    rotor(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def camera_basis(alternate=True):
    # Stable Conduit framing. Camera basis converted to Blender coordinates.
    pitch,yaw,roll = (-2.,-15.,-7.) if alternate else (-.5,-4.,-11.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((58.8,-24.4,-12.95)) if alternate else Vector((52.,-16.2,-12.25))
    inverse=turn.transposed()
    return inverse@(-mount)/.985,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('Surge studio')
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
            ('side',(20.5,145,-3.5),(20.5,0,-3.5),0,61),
            ('pickup',(-39,74,24),(18,0,-4),46,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6.1),(0,0,-6.1),0,46),
            ('rear',(-79,0,-6.1),(0,0,-6.1),0,46),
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
        objs[1].matrix_world = spin(-45 if active else 0.)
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
    for i in range(181):
        turn = spin(-i*.25)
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
    assert min(Vector((p.y,p.z-AXIS)).length for p in action[0]) > 1.85
    # A clear view down the fixed throat.
    tip=fixed.ray_cast(Vector((100,0,AXIS)),Vector((-1,0,0)))[0]
    assert tip and 39.<tip.x<45.,tip
    grips = {}
    for key, point in [('rear',SOCKETS['grip_r']), ('world',SOCKETS['grip_l']), ('local',SUPPORT)]:
        hits = []
        for ray_axis in ((0,1,0),(0,-1,0)):
            direction = Vector(ray_axis)
            hit = fixed.ray_cast(Vector((point[0],0,point[2]))-direction*3.2,direction,6.4)[0]
            assert hit is not None, key
            hits.append(list(hit))
            print(key,hit,flush=True)
            assert 1.90 < abs(hit.y) < 3.14, (key,hit)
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
    return dict(meshes=report,step_degrees=-.25,samples=181,
                min_sampled_gap_cm=gap,contacts=grips,lip=[low,high],tip720=muzzle,
                sector720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


def meter_uv(body,write=False):
    # Chevrons read bottom to top. The base is ON for normal, all three for charged.
    # Keep each sector constant in UV1 and leave the atlas in UV0 unchanged.
    mesh = body.data
    atlas = mesh.uv_layers[0]
    if write:
        assert len(mesh.uv_layers)==1
        mesh.uv_layers.new(name='MeterRows',do_init=False)
        mesh.uv_layers.active = atlas
        atlas.active_render = True
    assert len(mesh.uv_layers)==2
    cells = [0]*3
    tags = mesh.uv_layers[1].data
    for p in mesh.polygons:
        target = (0.,0.)
        if mesh.materials[p.material_index].name=='Ion':
            x,y,z = DIAL.inverted() @ body.matrix_world @ p.center
            pos = (z+1.05)/1.05
            row = round(pos)
            assert abs(pos-row)<.46 and .55<y<.81 and 0<=row<3,(x,y,z,row)
            cells[row]+=1
            target = ((row+.5)/3,.5)
        for idx in p.loop_indices:
            if write:
                tags[idx].uv = target
            assert all(abs(a-b)<1e-5 for a,b in zip(tags[idx].uv,target)), p.index
    assert min(cells)>0 and len(set(cells))==1,cells
    return dict(sectors=3,triangles=cells,channel=1)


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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'SurgeBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SurgeStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SurgeSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    meter_uv(objs[0],write=True)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SurgeBaked.blend'),compress=True)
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
    print('Surge complete',flush=True)


if __name__=='__main__':
    main()
