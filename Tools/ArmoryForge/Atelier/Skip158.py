"""Build Skip r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Skip158'
STUDY = '--study' in sys.argv
ION=(.19120,.84687,.79130)
GLOW='79ede6'
SOCKETS=dict(grip_r=(1,0,-7.5),grip_l=(14,0,-4.5),muzzle=(33,.72,1.645))
SUFFIXES=('_Open','_Action','_Mag')


def palette():
    forge.MAT_DEFS.update({
        'Petrol': ((.225,.307,.364),.63,.243,.402,(.575,.641,.693),4.3,(2,1,2),(0,0,0),0,.053,'paint'),
        'Web': ((.853,.516,.146),.06,.4,.56,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Petrol','Char','Coal','Satin'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats


def slide_tab(t):
    return Matrix.Translation((-2.3*t,0,0))


def housing(b,a):
    # Thin side folds frame four real slots over a recessed dark lining.
    b.prism_xz([(-3.7,-.64),(-3.7,1.87),(-1.08,4.13),(25.3,4.13),(27,3.17),
                (27,-.57),(16.46,-.57),(14.88,-1.88),(1.75,-1.88),(.67,-.64)],
               -2.11,2.11,'Coal',.38,3)
    b.prism_xz([(-2.77,1.935),(-.906,4.248),(25.618,4.248),(26.806,3.143),
                (26.806,.38),(-2.77,.38)],-1.964,1.964,'Petrol',.283,3)
    b.box(10.,0,4.274,20.861,3.21,.306,'Char',.123,2)
    b.box(6.96,0,4.444,13.526,2.724,.334,'Coal',.108,2)
    for s in (-1,1):
        def panel(points,inner=1.94,outer=2.52,mat='Petrol',bevel=.116):
            b.prism_xz(points,s*inner,s*outer,mat,bevel,2)
        panel([(-3.94,-.882),(-3.94,1.79),(-1.,4.081),(1.354,4.081),(1.354,2.167),
               (9.193,2.167),(9.193,4.081),(17.591,4.081),(15.962,1.706),
               (26.683,1.706),(26.683,.037),(17.546,.037),(14.752,-2.287),(14.752,-4.754),
               (9.311,-4.754),(8.844,-2.051),(1.51,-2.051),(.613,-.882)])
        panel([(1.041,2.007),(9.578,2.007),(9.578,4.181),(1.041,4.181)],1.898,2.25,'Black')
        panel([(1.23,3.885),(9.42,3.885),(9.42,4.179),(1.23,4.179)],1.785,2.425,'Petrol',.073)
        panel([(15.513,4.146),(25.603,4.146),(26.513,3.17),(26.513,1.518),
               (25.331,1.518),(23.92,3.752),(15.513,3.752)],1.82,2.492,'Petrol',.047)
        # The inclined openings break the bright top edge at grazing angles.
        b.box(20.773,2.163*s,3.908,10.316,.678,.436,'Petrol',.101,2)
        for i in range(4):
            x=16.973+2.147*i
            panel([(x,1.597),(x+.87,1.597),(x+2.41,3.832),(x+1.531,3.832)],1.875,2.509,'Petrol',.137)
        panel([(-3.892,-.54),(-3.892,1.476),(-1.998,1.476),(-1.2,.336),(-1.77,-.54)],
              2.391,2.737,'Char')
        panel([(5.461,-.808),(5.461,-.176),(6.22,.564),(11.012,.564),
               (11.663,-.032),(11.663,-.808)],2.446,2.614,'Black',.063)
        b.box(8.625,2.67*s,-.164,2.811,.497,.998,'Char',.206,3)
        b.box(8.718,2.89*s,-.133,2.039,.227,.741,'Satin',.087,2)
        b.box(12.,2.494*s,-4.554,5.393,.248,.489,'Char',.074,2)
        for x,z,d in [(-2.884,.47,.5),(.23,2.703,.36),(10.351,-3.589,.31),
                      (14.003,-2.791,.299),(25.61,.893,.337)]:
            fastener(b,x,s*(2.744 if x<0 else 2.53),z,d)
    # Only the near serrated thumb tab moves. Its base rides in the dark channel.
    a.box(6.447,2.614,3.065,3.654,.547,1.15,'Char',.129,3)
    a.box(6.42,2.856,3.113,3.07,.389,1.301,'DarkSteel',.129,2)
    for j in range(9):
        a.box(5.184+.31*j,3.017,3.156,.163,.265,1.017,'Satin',.055,2,(0,-.193,0))
    b.box(5.354,-2.294,3.134,6.754,.289,1.011,'DarkSteel',.121,3)
    for j in range(5):
        b.box(3.51+.887*j,-2.462,3.195,.313,.143,.684,'Coal',.06,2)


def crown(b):
    for x,l,r,ri,mat in [(26.883,1.243,2.225,.673,'Char'),(27.405,.509,2.048,.72,'Satin'),
                         (29.943,5.63,1.218,.72,'Black'),(32.652,.696,1.462,.758,'Gunmetal'),
                         (27.86,.989,1.578,.75,'Gunmetal')]:
        b.cyl(x,-.72,1.645,l,r,ri,mat,n=32,bevel=.069)
    for i in range(6):
        b.arc_band(30.275,-.72,1.645,4.165,1.183,1.46,10+60*i,50+60*i,'Char',8,.066)
    # Fixed sight on an uninterrupted bridge. The aperture aims at local z=7.21.
    b.box(5.44,0,4.737,3.682,3.211,.645,'Gunmetal',.169)
    b.box(5.444,0,5.049,2.525,2.083,.67,'Black',.163)
    b.cyl(5.456,0,7.21,1.365,2.135,1.71,'Coal',44,bevel=.092,segs=2)
    b.cyl(4.82,0,7.21,.281,2.111,1.824,'Gunmetal',44,bevel=.044)
    b.box(5.297,0,5.834,.59,.278,1.142,'Coal',.069)
    b.box(5.024,0,6.319,.196,.201,.234,'Ion',.04,2)
    for s in (-1,1):
        b.cyl(4.675,1.438*s,5.865,.323,.322,0,'Char',16,bevel=.041)
        b.cyl(4.542,1.438*s,5.865,.152,.175,0,'Ion',16,bevel=.035)
        fastener(b,5.378,s*1.62,4.744,.27)
    for x in (1.,9.125):
        for i in range(4):
            b.box(x+.533*i,0,4.637,.33,2.66,.187,'Char',.058)
    b.box(25.065,0,4.334,1.391,1.45,.608,'Char',.16)


def stock(b):
    b.prism_xz([(-3.29,1.968),(-10.922,1.968),(-12.22,2.617),(-16.95,2.617),(-16.95,-6.132),
                (-13.306,-6.132),(-9.876,-.918),(-4.074,-.918),(-2.095,.723)],-1.872,1.872,'Coal',.304,3)
    b.box(-16.925,0,-1.753,1.65,4.484,9.143,'BlackRubber',.563,4)
    for i in range(13):
        b.box(-17.728,0,-5.318+i*.608,.155,3.532,.367,'Black',.057,1)
    for s in (-1,1):
        b.prism_xz([(-3.567,2.012),(-11.109,2.012),(-12.35,2.614),(-14.46,2.614),(-14.46,.631),
                    (-6.058,.841),(-4.354,-.878),(-2.817,-.878),(-2.65,.792)],1.618*s,2.087*s,'Char',.165,2)
        b.prism_xz([(-5.32,-.912),(-10.89,-.912),(-13.481,-5.731),(-14.628,-5.731),
                    (-11.462,-.317),(-5.76,-.317)],1.621*s,2.063*s,'Char',.135,2)
        b.prism_xz([(-13.291,2.667),(-16.301,2.667),(-16.866,2.04),(-16.866,-4.862),(-15.54,-4.862),
                    (-15.312,-.44),(-12.273,1.413)],1.743*s,2.342*s,'Satin',.199,3)
        fastener(b,-15.8,2.364*s,1.512,.446)
        fastener(b,-13.801,2.365*s,1.448,.263)
    b.box(-6.74,1.896,-.925,3.963,1.313,1.164,'Char',.174,3)
    b.box(-15.835,2.391,-4.201,1.476,.707,.908,'Gunmetal',.193,3)
    # Curved woven pull loop with a folded outer edge and two running stitches.
    for x,dx,r1,r2,mat in [(-15.812,.764,.843,3.744,'Web'),(-16.109,.088,.894,3.811,'Web'),
                           (-15.525,.088,.894,3.811,'Web')]:
        start=len(b.v)
        b.cyl(x,0,0,dx,1,.793,mat,n=36,bevel=.029)
        b.v[start:]=[(p-.436*y*r1,2.847+y*r1,z*r2-6.826) for p,y,z in b.v[start:]]
    for j in range(12):
        z=-6.826+.35*(j-5.5)
        y=.843*(1.-((z+6.826)/3.744)**2)**.5
        b.box(-15.803-.436*y,2.846+y,z,.49,.076,.136,'Web',.024,1,(0,.24,0))


def handle(b):
    b.prism_xz([(-.696,-.92),(5.003,-1.205),(3.04,-6.004),(1.226,-12.21),(-3.308,-12.21),
                (-.683,-4.295)],-1.67,1.67,'Coal',.304,3)
    b.prism_xz([(-.795,-4.292),(3.586,-4.292),(1.177,-12.89),(-3.483,-12.89)],
               -1.824,1.824,'BlackRubber',.355,3)
    for s in (-1,1):
        b.prism_xz([(-.676,-5.01),(3.108,-5.01),(1.063,-12.091),(-2.633,-12.091)],
                   1.761*s,1.938*s,'Char',.07,2)
        for j in range(16):
            b.box(1.063-.116*j,1.954*s,-5.614-.392*j,2.766,.147,.271,'Coal',.057,1,(0,.166,0))
    b.box(-1.026,0,-12.565,5.181,4.134,.983,'Coal',.246,3,(0,.064,0))
    b.prism_xz([(2.866,-5.231),(7.937,-5.231),(8.982,-4.12),(8.982,-1.471),
                (8.421,-1.471),(8.421,-3.827),(7.535,-4.707),(2.937,-4.707)],-.872,.872,'Coal',.104,2)
    b.prism_xz([(4.779,-1.322),(5.941,-1.229),(5.926,-2.132),(5.491,-3.318),(4.578,-3.796),
                (5.035,-2.626)],-.398,.398,'Gunmetal',.107,2)


def feed(b,m):
    # The top stays under the well lip through the first angled extraction.
    for x in (9.754,15.75):
        b.box(x,0,-3.117,1.02,4.725,3.422,'Coal',.167,2)
    b.box(12.,0,-1.915,4.494,4.021,.393,'Char',.113)
    m.box(12.399,0,-8.17,3.412,3.136,11.678,'Char',.201,3)
    for s in (-1,1):
        m.box(12.448,1.568*s,-9.161,2.81,.254,8.874,'Coal',.119,2)
        for x in (11.845,13.136):
            m.box(x,1.693*s,-9.203,.512,.191,8.421,'Char',.084,2)
            m.box(x,1.785*s,-9.244,.256,.094,8.017,'Black',.033,1)
    m.box(12.408,0,-13.93,3.792,3.696,.825,'DarkSteel',.118,2)
    m.box(12.401,0,-14.332,3.633,3.37,.227,'Black',.084)


def pad(b):
    b.box(21.42,0,-1.714,10.933,4.411,3.72,'Coal',.516,3)
    b.prism_xz([(16.19,-1.754),(17.576,-.384),(25.592,-.384),(26.681,-1.32),
                (26.681,-4.172),(25.844,-5.302),(16.19,-5.302)],-2.591,2.591,'BlackRubber',.321,3)
    for s in (-1,1):
        b.prism_xz([(16.731,-1.932),(18.031,-.94),(25.674,-.94),(26.249,-1.522),
                    (26.249,-3.912),(25.516,-4.81),(16.731,-4.81)],2.36*s,2.731*s,'Char',.128,3)
        for i in range(25):
            b.box(17.339+.33*i,2.712*s,-2.869,.211,.198,3.117,'Black',.071,1,(0,-.199,0))
    for i in range(14):
        b.box(17.052+.603*i,0,-5.306,.411,4.518,.212,'Black',.083,2)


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
    pitch,yaw,roll=(-3.15,-22.,-10.) if alternate else (2.15,-4.,-7.)
    turn=Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((59.,-19.85,-11.65)) if alternate else Vector((56.,-18.35,-13.15))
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
    sc.world = bpy.data.worlds.new('Skip studio')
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
            ('side',(7.1,145,-2),(7.1,0,-2),0,59),
            ('pickup',(-36,63,19),(9,0,-3.7),42,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,52),
            ('rear',(-79,0,-1),(0,0,-1),0,52),
            ('opposite',(7.1,-140,-2),(7.1,0,-2),0,59),
            ('glance',(-54,29,13),(9,0,-1),40,None),
            ('detail',(-9,22,16),(5,0,3),51,None),
            ('reload',(-12,42,10),(12,0,-6),43,None),
            ('pulse',(-9,22,16),(5,0,3),51,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = slide_tab(1. if active else 0.)
        if len(objs)>2:objs[2].matrix_world=mag_pose(.262,True) if key=='reload' else Matrix.Identity(4)
        level.default_value = 1.6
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
    grip=Vector((13,1,-11))
    slide=ramp(.16,.255)-ramp(.535,.64)
    away=ramp(.255,.345)-ramp(.38,.535)
    seat=ramp(.56,.64)-ramp(.64,.735)
    rest=Vector((2,17,-27)) if held else turn(
        9+1.8*seat,-27+4*(ramp(.17,.27)-ramp(.27,.47)),48+3*seat).inverted()@Vector((0,17,-43))
    at=(grip+Vector((2.16*slide,0,-6*slide))).lerp(rest,away)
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
        connected(faces,xyz,BVHTree.FromPolygons(xyz,faces,all_triangles=True))
    assert abs(max(v.x for v in pts)-33.)<.001
    lip=studio.bounds([v for v in pts if v.x>32.999])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(33.,-.72,1.645)[i])<.01
    assert body.ray_cast(Vector((-30,0,7.21)),Vector((1,0,0)))[0] is None
    for x,z in ((1,-7.5),(14,-4.5),(22.5,-4.5)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    gap=10.
    for i in range(105):
        turn=slide_tab(i/104.)
        vs=[turn@v for v in ap]
        moving=BVHTree.FromPolygons(vs,af,all_triangles=True)
        hits=body.overlap(moving)
        assert not hits,('tab collision',i,pts[ts[hits[0][0]][0]],vs[af[hits[0][1]][0]])
        assert moving.ray_cast(Vector((-30,0,7.21)),Vector((1,0,0)))[0] is None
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'SkipBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SkipStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SkipSource.blend'),compress=True)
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
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SkipBaked.blend'),compress=True)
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
    print('Skip complete',flush=True)


if __name__=='__main__':
    main()
