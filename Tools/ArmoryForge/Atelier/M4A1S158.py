"""Build M4A1S r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'M4A1S158'
STUDY = '--study' in sys.argv
ION=(1.,.28,.04)
GLOW='ff9040'
SOCKETS=dict(grip_r=(2,0,-8.5),grip_l=(22,0,-4.5),muzzle=(61,0,2.8))
SUFFIXES=('_Open','_Action','_Mag')


def palette():
    forge.MAT_DEFS.update({
        'Sage': ((.412,.439,.343),.52,.249,.432,(.714,.687,.599),3.53,(2,1,2),(0,0,0),0,.066,'paint'),
        'Chalk': ((.848,.801,.696),.166,.234,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Bronze': ((.796,.495,.228),.69,.24,.42,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Sage','Char','Coal','Satin'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats


def slide_tab(t):
    return Matrix.Translation((-2.6*t,0,0))


def housing(b,a):
    # Dark receiver with a recessed slot, a separate bronze-edged indicator
    # plate and uninterrupted top silhouette. The plate translates along X.
    b.prism_xz([(-3.,-.96),(-3.,3.42),(-1.71,4.84),(20.73,4.84),
                (22.28,3.58),(22.28,-1.48),(4.4,-1.48),(3.76,-.96)],-2.02,2.02,'Coal',.29,3)
    b.box(9.51,0,4.82,23.1,3.39,.724,'DarkSteel',.19,3)
    b.box(9.65,0,5.178,22.65,2.23,.328,'Char',.124)
    b.box(8.8,2.055,1.78,21.91,.44,4.972,'Gunmetal',.161)
    b.box(8.93,2.26,1.84,20.86,.24,4.45,'Black',.084)
    b.box(6.18,-2.074,1.387,14.98,.378,4.84,'Char',.164)
    b.box(12.38,-2.252,2.32,9.35,.439,1.565,'Black',.151)
    b.box(12.41,-2.492,2.268,8.634,.246,.795,'Gunmetal',.064)
    for s in (-1,1):
        b.box(20.502,2.01*s,1.58,1.834,.695,4.51,'Char',.171)
        b.box(8.42,2.021*s,-1.154,6.933,.414,1.481,'Gunmetal',.087)
        fastener(b,20.67,2.347*s,1.676,.396)
        fastener(b,9.391,2.217*s,-1.154,.303)
        b.box(-2.46,1.93*s,1.968,1.228,.58,4.23,'Char',.119)
        fastener(b,-2.532,2.214*s,2.614,.293)
    # A narrow bronze lip catches the light when the panel moves.
    plate=[(2.78,1.305),(3.426,.554),(9.324,.554),(10.37,.052),(16.72,.052),
           (16.72,2.953),(15.897,3.721),(2.78,3.721)]
    a.prism_xz(plate,2.51,2.884,'Char',.089,2)
    a.prism_xz(plate,2.81,2.976,'Bronze',.051,2)
    a.prism_xz([(x*.982+.179,z*.933+.134) for x,z in plate],2.916,3.057,'Coal',.045,2)
    for x,z in ((3.44,3.026),(15.88,.72),(15.58,3.018)):
        fastener(a,x,3.069,z,.275)
    a.box(6.92,3.095,1.92,4.212,.279,1.184,'Char',.114)
    a.cyl(5.346,3.177,1.927,.538,.641,0,'DarkSteel',24,axis='Y',bevel=.093)
    a.cyl(5.346,3.442,1.927,.153,.46,0,'Satin',24,axis='Y',bevel=.067)
    for i in range(7):
        a.box(6.34+.332*i,3.236,1.94,.169,.241,.814,'Gunmetal',.046,1,(0,-.17,0))


def crown(b):
    # Profile of the long quiet shroud in the board, with a shadowed face.
    for x,l,r,inner,m in [(44.33,4.63,1.37,0,'Coal'),(44.45,.54,1.74,0,'Gunmetal'),
                          (45.72,1.835,1.656,0,'Char'),(52.674,14.279,1.955,.82,'Coal'),
                          (46.13,1.14,2.052,.80,'DarkSteel'),(60.39,1.22,1.901,.795,'Gunmetal'),
                          (60.766,.386,1.706,.862,'Char'),(60.837,.204,1.021,.763,'DarkSteel')]:
        b.cyl(x,0,2.8,l,r,inner,m,36,bevel=.064,segs=2)
    for x in (46.86,47.17,59.276,59.609):
        b.cyl(x,0,2.8,.185,1.989,1.887,'Gunmetal',36,bevel=.038)
    for i in range(5):
        b.box(45.395,0,2.8,.163,3.349,3.349,'DarkSteel',.078,2,(i*.315,0,0))
    # Fixed open peep and slim front post. The z=9.1 target ray stays clear.
    b.box(5.71,0,5.613,6.284,3.31,1.022,'Coal',.21,3)
    b.box(5.694,0,6.127,3.438,2.492,.915,'Gunmetal',.183)
    b.box(5.688,0,6.772,1.953,1.473,1.928,'Char',.202)
    b.cyl(5.69,0,9.10,1.089,1.805,1.441,'Coal',48,bevel=.063,segs=2)
    b.cyl(5.17,0,9.10,.252,1.792,1.486,'Gunmetal',48,bevel=.052)
    for s in (-1,1):
        fastener(b,5.713,s*1.653,5.635,.355)
        b.prism_xz([(40.82,5.143),(42.91,5.143),(42.485,10.42),(41.901,10.42)],
                   .641*s,.937*s,'Gunmetal',.109,2)
    b.box(41.901,0,5.613,2.91,2.37,.854,'Char',.132)
    b.box(42.062,0,7.339,.456,.29,3.181,'Coal',.063,2)
    b.box(42.098,0,8.834,.467,.345,.286,'Chalk',.054)
    for i in range(24):
        b.box(9.792+1.29*i,0,5.466,.842,2.391,.42,'Char',.087,1)


def stock(b):
    b.cyl(-5.6,0,2.57,6.625,1.623,0,'Black',24,bevel=.173,segs=2)
    for x in (-3.73,-4.29,-7.286):
        b.cyl(x,0,2.57,.651,1.874,0,'Gunmetal',28,bevel=.105)
    # The angled brace and inlaid upper cheek form a genuinely open heel.
    b.prism_xz([(-7.511,4.638),(-16.681,4.638),(-17.481,3.748),(-17.481,-.305),
                (-15.96,.854),(-11.684,.854),(-10.95,.186),(-8.074,.186),(-7.511,1.223)],
               -1.983,1.983,'Sage',.373,3)
    b.prism_xz([(-7.63,1.256),(-9.475,1.068),(-16.531,-5.802),(-16.531,-7.438),
                (-15.238,-7.213),(-8.337,-.581)],-1.254,1.254,'Gunmetal',.24,3)
    b.box(-16.84,0,-1.452,1.69,3.955,11.813,'Sage',.291,3)
    b.box(-17.66,0,-1.451,1.166,4.093,12.021,'BlackRubber',.371,3)
    for i in range(16):
        b.box(-18.216,0,-6.629+i*.691,.149,3.277,.326,'Black',.058,1)
    for s in (-1,1):
        b.prism_xz([(-9.04,.693),(-10.478,.067),(-16.598,-6.034),(-16.598,-6.977),
                    (-15.527,-6.993),(-9.,-.695)],1.134*s,1.459*s,'Sage',.071)
        b.prism_xz([(-11.41,1.295),(-16.34,1.294),(-16.34,2.032),(-12.011,2.032)],
                   1.872*s,2.059*s,'DarkSteel',.054)
        fastener(b,-8.801,s*1.984,1.458,.288)
        fastener(b,-16.813,s*1.972,-5.718,.341)
    b.box(-13.033,0,4.585,6.904,2.976,.317,'Char',.098)


def handle(b):
    # Share the calibrated grip family. Offset the entire grip against
    # the new first-person and world palm anchors.
    from Skip158 import handle as compact
    n=len(b.v)
    compact(b)
    b.v[n:]=[(x+1.,y,z-1.) for x,y,z in b.v[n:]]
    b.prism_xz([(-4.77,-2.349),(-4.427,-.844),(-2.802,.437),(1.314,.437),
                (.557,-2.421)],-2.197,2.197,'Char',.238,3)
    b.prism_xz([(-4.54,-2.385),(-4.36,-1.67),(-2.832,-1.07),(-1.12,-1.07),
                (-1.856,-2.385)],2.037,2.611,'BlackRubber',.119,2)
    b.box(5.52,0,-1.782,8.465,3.383,1.534,'Coal',.216)
    b.prism_xz([(9.531,-1.041),(9.531,-5.642),(10.973,-5.642),(13.688,-4.087),
                (13.688,-1.041)],-1.397,1.397,'Char',.134)


def feed(b,m):
    # Recess the detachable insert with clearance for the inherited
    # one-piece presentation path. The dark border conceals the seam.
    b.box(16.816,0,-1.866,7.472,4.034,.968,'Black',.176)
    for x in (12.792,21.047):
        b.box(x,0,-3.08,1.122,4.711,3.853,'Char',.182,2)
    for s in (-1,1):
        b.prism_xz([(11.951,-1.21),(21.76,-1.21),(21.76,-4.87),(12.136,-5.25)],
                   2.027*s,2.506*s,'Coal',.127)
        b.box(16.881,2.302*s,-4.947,9.85,.593,.519,'Gunmetal',.122,2,(0,-.041,0))
        fastener(b,12.715,2.481*s,-2.124,.261)
    start=len(m.v)
    m.box(18.,0,-9.597,5.561,3.16,14.014,'Char',.288,3)
    for s in (-1,1):
        m.box(17.97,s*1.536,-10.032,5.276,.26,11.674,'Coal',.116,2)
        for x in (16.707,19.321):
            m.box(x,s*1.693,-10.46,1.154,.311,10.628,'Char',.096,2)
            m.box(x,s*1.825,-10.46,.547,.118,10.111,'Black',.047)
    m.box(18.,0,-16.599,5.988,3.746,.806,'Gunmetal',.163,2)
    m.box(18.,0,-16.943,5.732,3.501,.271,'Black',.063,2)
    m.v[start:]=[(x-.14*(z+9.),y,z) for x,y,z in m.v[start:]]


def pad(b):
    # A sage lower rim and staggered vent bridges stand off the darker
    # inner paint. The support palm wraps the matte ribbed strip below.
    b.box(32.418,0,1.766,21.409,4.057,6.548,'Black',.467,3)
    b.box(32.278,0,4.931,21.734,3.52,.704,'Sage',.183,2)
    b.box(32.062,0,-2.143,21.267,4.646,4.964,'Sage',.338,3)
    b.box(32.342,0,-4.465,19.686,4.891,.908,'BlackRubber',.239,3)
    for s in (-1,1):
        for z in (.41,2.022,3.635):
            b.box(32.471,2.027*s,z,21.462,.646,.681,'Sage',.135,2)
        for j in range(5):
            x=22.354+j*5.072
            b.box(x,s*2.01,2.808,1.033,.692,1.337,'Sage',.161,3)
            b.box(x,s*2.01,1.233,1.115,.692,1.191,'Sage',.13)
        b.box(32.396,2.012*s,4.42,21.516,.657,1.343,'Sage',.139,2)
        b.box(32.237,2.298*s,-1.555,20.573,.372,3.612,'Sage',.141)
        b.box(32.254,2.394*s,-3.472,19.07,.375,1.779,'BlackRubber',.166,2)
        for j in range(17):
            b.box(24.529+.956*j,2.577*s,-3.468,.356,.186,1.362,'Char',.064,1,(0,-.23,0))
        b.box(35.696,2.363*s,2.041,3.614,.433,.726,'Sage',.152,3)
        fastener(b,22.411,2.492*s,-1.684,.26)
        # A porcelain index and an isolated amber signal. Only the near
        # dot uses the state material, leaving no unrelated live cues.
        b.prism_xz([(21.542,2.632),(24.806,2.632),(25.691,3.658),(25.691,4.84),(21.542,4.84)],
                   s*2.118,s*2.611,'Gunmetal',.132)
        for j,x in enumerate((22.883,24.413)):
            b.cyl(x,s*2.611,3.934,.224,.613,0,'Black',24,axis='Y',bevel=.074)
            b.cyl(x,s*2.722,3.934,.211,.469,0,'Ion' if s>0 and j==0 else 'Chalk' if j else 'Bronze',
                  24,axis='Y',bevel=.052,segs=2)

def make_meshes():
    receiver,tab,mag=[forge.GeoBuilder() for _ in SUFFIXES]
    housing(receiver,tab)
    crown(receiver)
    stock(receiver)
    handle(receiver)
    pad(receiver)
    feed(receiver,mag)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((receiver,tab,mag),SUFFIXES)]


def camera_basis(alternate=True):
    pitch,yaw,roll=(-2.,-14.,-5.) if alternate else (2.15,-4.,-7.)
    turn=Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((56.,-19.5,-13.15)) if alternate else Vector((56.,-19.6,-13.15))
    inverse=turn.transposed()
    return inverse@(-mount)/.95,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


def pose_camera(camera,alternate=False):
    eye,forward,up=camera_basis(alternate)
    camera.location=eye
    camera.rotation_euler=Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    camera.data.type='PERSP'
    camera.data.sensor_fit='HORIZONTAL'
    camera.data.sensor_width=36
    camera.data.lens=18/tan(radians(36.5))


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('M4A1S studio')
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
            ('side',(21,145,-3),(21,0,-3),0,91),
            ('pickup',(-51,78,24),(17,0,-3.7),40,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,52),
            ('rear',(-79,0,-1),(0,0,-1),0,52),
            ('opposite',(21,-140,-3),(21,0,-3),0,91),
            ('glance',(-65,47,17),(14,0,-1),37,None),
            ('detail',(-4,33,17),(11,0,2.8),39,None),
            ('reload',(-12,42,10),(12,0,-6),43,None),
            ('pulse',(-4,33,17),(11,0,2.8),39,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = slide_tab(1. if active else 0.)
        if len(objs)>2:objs[2].matrix_world=mag_pose(.262,True) if key=='reload' else Matrix.Identity(4)
        level.default_value = .02 if active else 1.5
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


def assembly(objs):
    # Join copies so the seated model and split versions share every UV,
    # exact transform, weighting and triangle. Nothing is baked twice.
    bpy.ops.object.select_all(action='DESELECT')
    for i in (2,0):
        copy=objs[i].copy()
        copy.data=objs[i].data.copy()
        bpy.context.collection.objects.link(copy)
        copy.select_set(True)
    bpy.context.view_layer.objects.active=copy
    bpy.ops.object.join()
    copy.name=copy.data.name='SM_'+NAME
    copy.hide_render=True
    copy.hide_set(True)
    return copy


def mag_pose(t,held):
    # Reproduce the split seating and transport paths in ArenaReloadMotion.
    def ramp(a,b):
        v=min(1.,max(0.,(t-a)/(b-a)))
        return v*v*(3.-2.*v)
    def turn(p,y,r):
        return Matrix.Rotation(radians(-y),4,'Z')@Matrix.Rotation(radians(-p),4,'Y')@Matrix.Rotation(radians(r),4,'X')
    grip=Vector((18,1,-9))
    slide=ramp(.16,.255)-ramp(.535,.64)
    away=ramp(.255,.345)-ramp(.38,.535)
    seat=ramp(.56,.64)-ramp(.64,.735)
    rest=Vector((2,17,-27)) if held else turn(
        9+1.8*seat,-27+4*(ramp(.17,.27)-ramp(.27,.47)),48+3*seat).inverted()@Vector((0,17,-43))
    at=(grip+Vector((.84*slide,0,-6*slide))).lerp(rest,away)
    return Matrix.Translation(at)@turn(-12*away,8*away,15*away)@Matrix.Translation(-grip)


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
            assert all(abs((mesh.uv_layers[0].data[t.loops[1]].uv-mesh.uv_layers[0].data[t.loops[0]].uv).cross(
                mesh.uv_layers[0].data[t.loops[2]].uv-mesh.uv_layers[0].data[t.loops[0]].uv))>1e-12
                       for t in mesh.loop_triangles)
            assert all(-.001<=u<=1.001 for l in mesh.uv_layers.active.data for u in l.uv)
            expected = ['Chassis_'+NAME]+(['Ion'] if obj in (objs[0],objs[-1]) else [])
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
    assert abs(max(v.x for v in pts)-61.)<.001
    lip=studio.bounds([v for v in pts if v.x>60.999])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(61.,0.,2.8)[i])<.01
    assert body.ray_cast(Vector((-30,0,9.1)),Vector((1,0,0)))[0] is None
    for x,z in ((2,-8.5),(22,-4.5),(34.5,-4.5)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    gap=10.
    for i in range(105):
        turn=slide_tab(i/104.)
        vs=[turn@v for v in ap]
        moving=BVHTree.FromPolygons(vs,af,all_triangles=True)
        hits=body.overlap(moving)
        assert not hits,('tab collision',i,pts[ts[hits[0][0]][0]],vs[af[hits[0][1]][0]])
        assert moving.ray_cast(Vector((-30,0,9.1)),Vector((1,0,0)))[0] is None
        if i%4==0:gap=min(gap,min(body.find_nearest(v)[-1] for v in vs))
    assert gap>.06,gap
    for held in (False,True):
        for i in range(121):
            mt=mag_pose(.16+.48*i/120.,held)
            vs=[mt@v for v in mp]
            moving=BVHTree.FromPolygons(vs,mf,all_triangles=True)
            hits=body.overlap(moving)
            assert not hits,('mag collision',held,i,pts[ts[hits[0][0]][0]],vs[mf[hits[0][1]][0]])
    if exported:
        from collections import Counter
        def faces(obj):
            me=obj.data
            def vertex(i):
                co=obj.matrix_world@me.vertices[me.loops[i].vertex_index].co
                return tuple(round(u,4) for u in (*co,*me.uv_layers[0].data[i].uv))
            return Counter(tuple(sorted(vertex(i) for i in p.loop_indices)) for p in me.polygons)
        assert faces(objs[-1])==faces(objs[0])+faces(objs[2]),'split mesh or atlas mismatch'
        assert all(len(o.data.uv_layers)==1 for o in objs)
    print('tab clearance',gap,flush=True)
    return dict(meshes=report,tab_gap_cm=gap,tab_samples=105,mag_samples_per_path=121,lip=lip)

def audit():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    objs = []
    for suffix in (*SUFFIXES,''):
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



def main():
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'M4A1SBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'M4A1SStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'M4A1SSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    seated=assembly(objs)
    seated.hide_set(False)
    for obj in [*objs,seated]:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    seated.hide_set(True)
    source['meshes'][seated.name]=dict(triangles=len(seated.data.loop_triangles),bounds=studio.bounds([v.co for v in seated.data.vertices]))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'M4A1SBaked.blend'),compress=True)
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
    print('M4A1S complete',flush=True)


if __name__=='__main__':
    main()
