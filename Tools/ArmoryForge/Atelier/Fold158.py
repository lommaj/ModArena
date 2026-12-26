"""Fold r01. Run headless Blender with MA_ATELIER set to an isolated staging folder.
--study makes an unbaked fit study, --review renders the baked assembly,
--audit checks both exported FBXs. The default performs the full pipeline.
"""
import json
import os
import sys
from math import cos, radians, sin, tau, tan
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import HeroWeapons157 as forge
import Glacier158 as studio

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Fold158'
SUFFIXES = ('', '_Action')
STUDY = '--study' in sys.argv
from Vortex158 import hollow

ION = (1., .46778, .19120)
GLOW = 'ffb876'
SOCKETS = dict(grip_r=(0,0,-7.5), grip_l=(19,0,-4.5), muzzle=(41.5,.49,.66))
TRAVEL = 4.5
Y, BORE, PUMP = -.49, .66, -2.78
TILT, OFFSET = (-4.8,-15.3,7.5), (8.43,5.35,.73)


def palette():
    forge.MAT_DEFS.update({
        'Sienna': ((.708,.371,.255),.274,.24,.401,(.93,.81,.723),2.4,(1,6,4),(0,0,0),0,.043,'paint'),
        'Dune': ((.811,.55,.251),.364,.247,.423,(.94,.83,.643),3.4,(2,4,6),(0,0,0),0,.048,'paint'),
        'Ochre': ((.535,.318,.17),.39,.28,.449,(.668,.42,.23),2.6,(3,4,5),(0,0,0),0,.048,'cast'),
        'Satin': ((.423,.436,.468),.79,.19,.31,(.76,.74,.698),2.9,(1,2,3),(0,0,0),0,.045,'metal'),
        'Gunblue': ((.231,.251,.303),.72,.187,.321,(.701,.65,.535),2.3,(1,6,4),(0,0,0),0,.039,'metal'),
        'Brass': ((.807,.591,.356),.89,.171,.311,(.84,.725,.566),2.34,(1,6,6),(0,0,0),0,.045,'metal'),
        'Char': ((.232,.236,.252),.51,.244,.412,(.58,.527,.489),3.3,(1,6,5),(0,0,0),0,.067,'cast'),
        'Coal': ((.151,.159,.177),.324,.331,.457,(.33,.33,.369),4.4,(1,4,4),(0,0,0),0,.054,'cast'),
        'Black': ((.067,.07,.084),.092,.451,.59,(.133,.129,.118),5.,(1,2,4),(0,0,0),0,.034,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,.5)
    for name in ('Sienna','Dune','Char','Gunblue','Satin'):
        studio.scuff(mats[name],(.591,.518,.434) if name=='Sienna' else (.407,.385,.349))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.82
    return mats


def fastener(g,x,y,z,s,r=.34):
    g.cyl(x,y,z,.189,r*1.37,0,'Black',axis='Y',n=20,bevel=.052,segs=2)
    g.cyl(x,y+s*.11,z,.156,r,0,'Brass',axis='Y',n=16,bevel=.043,segs=2)
    g.cyl(x,y+s*.184,z,.051,r*.49,0,'Coal',axis='Y',n=6,bevel=.014)


def shoulder(b):
    # Curved cheek, flexible heel and an open triangle below the seam.
    b.prism_xz([(-16.91,-5.94),(-14.814,-5.937),(-14.67,-4.85),(-9.92,-1.233),
                (-6.511,-.981),(-5.112,-1.036),(-3.428,-3.032),(-1.563,-3.51),
                (.464,2.69),(-4.461,2.68),(-11.179,.655),(-16.855,.655)],
               -2.126,2.126,'Char',.339,3)
    b.prism_xz([(-16.684,-2.256),(-10.044,-1.142),(-8.172,-.652),(-2.34,-.35),
                (-1.143,2.655),(-2.466,2.908),(-4.328,2.762),(-9.324,1.094),
                (-11.25,.952),(-16.802,.981)],-2.358,2.358,'Sienna',.294,3)
    b.box(-13.272,0,.912,4.516,1.739,.252,'Ochre',.109,2)
    b.box(-13.219,0,1.02,3.924,1.046,.136,'Coal',.063,2)
    b.prism_xz([(-17.754,-6.989),(-16.229,-6.935),(-16.386,.929),(-17.973,1.02)],
               -2.379,2.379,'Coal',.282,3)
    b.box(-16.735,0,-2.971,.23,4.781,7.387,'Satin',.086,2,(0,-.025,0))
    b.box(-18.244,0,-2.99,1.436,4.629,7.526,'BlackRubber',.545,4)
    for j in range(11):
        b.box(-18.933,0,-6.263+j*.645,.262,3.864,.374,'Coal',.112,2)
    for s in (-1,1):
        fastener(b,-15.682,s*2.332,-.611,s,.27)
        fastener(b,-3.326,s*2.321,.921,s,.377)
        fastener(b,-15.88,s*2.101,-4.761,s,.229)
    b.box(-15.87,0,-5.892,1.268,1.38,1.388,'Char',.262,3)
    b.cyl(-15.878,0,-6.83,.189,.878,.67,'Brass',axis='Y',n=24,bevel=.057,segs=2)


def handle(b):
    # Shared glove envelope with the medic rifle, translated to Fold's rear socket.
    start=len(b.v)
    b.prism_xz([(-.696,-.92),(5.003,-1.205),(3.04,-6.004),(1.226,-12.21),(-3.308,-12.21),
                (-.683,-4.295)],-1.67,1.67,'Coal',.304,3)
    b.prism_xz([(-.795,-4.292),(3.586,-4.292),(1.177,-12.89),(-3.483,-12.89)],
               -1.824,1.824,'BlackRubber',.355,3)
    for s in (-1,1):
        b.prism_xz([(-.676,-5.01),(3.108,-5.01),(1.063,-12.091),(-2.633,-12.091)],
                   1.761*s,(1.985 if s>0 else 1.938)*s,'Char',.07,2)
        for j in range(16):
            b.box(1.063-.116*j,(1.997 if s>0 else 1.954)*s,-5.614-.392*j,2.766,.147,.271,'Coal',.057,1,(0,.166,0))
    b.box(-1.026,0,-12.565,5.181,4.134,.983,'Coal',.246,3,(0,.064,0))
    for i in range(12):
        b.box(3.444-.147*i,0,-4.744-.531*i,.439,3.27,.32,'Coal',.116,2)
    b.prism_xz([(2.866,-5.231),(7.037,-5.231),(8.132,-4.12),(8.132,-1.471),
                (7.421,-1.471),(7.421,-3.827),(6.735,-4.586),(2.937,-4.586)],-.872,.872,'Coal',.129,2)
    b.prism_xz([(4.779,-1.322),(5.941,-1.229),(5.926,-2.132),(5.491,-3.318),(4.578,-3.796),
                (5.035,-2.626)],-.398,.398,'Gunmetal',.107,2)
    for i in range(start,len(b.v)):
        x,y,z=b.v[i]
        b.v[i]=(x-1.,y,z+.5)


def frame(b):
    b.prism_xz([(-2.487,-1.43),(8.42,-1.43),(10.118,-.677),(10.076,2.242),
                (9.461,2.684),(-1.38,2.916)],-2.27,2.27,'Char',.305,3)
    b.prism_xz([(-2.871,-1.36),(-2.119,-1.407),(-1.059,2.91),(-1.827,2.93)],
               -2.376,2.376,'Gunblue',.141,2)
    for s in (-1,1):
        b.box(4.494,s*2.23,.57,9.832,.256,2.762,'Gunblue',.108,2)
        b.box(3.677,s*2.375,.042,6.434,.083,.16,'Coal',.039,2)
        b.box(-2.031,s*2.378,-.314,.698,.187,1.763,'Brass',.091,2,(0,.224,0))
        fastener(b,-2.036,s*2.442,-.365,s,.168)
        fastener(b,8.278,s*2.35,-.226,s,.249)
        # Leave the underside clear for the animated red shell insert.
        b.prism_xz([(7.625,-1.138),(9.621,-2.686),(15.417,-3.381),(17.874,-4.96),
                    (19.781,-4.96),(19.781,-.922),(17.72,.584),(8.104,.727)],
                   1.357*s,2.135*s,'Char',.177,2)
        b.prism_xz([(9.452,-1.858),(15.728,-2.773),(18.478,-4.279),(19.13,-4.279),
                    (19.118,-1.631),(17.833,-.412),(10.055,-.535)],
                   2.078*s,2.276*s,'Coal',.088,2)
        fastener(b,18.013,s*2.291,-2.148,s,.246)
        b.box(13.96,s*2.278,-1.46,5.456,.119,.274,'Gunblue',.051,2,(0,-.14,0))
    b.box(12.834,Y,-.874,11.236,3.548,1.351,'Gunblue',.184,2)
    b.cyl(13.338,Y,BORE,9.8,1.663,mat='Gunblue',n=36,bevel=.104,segs=2)
    b.cyl(13.904,Y,BORE,7.992,1.703,mat='Satin',n=36,bevel=.046)
    for x in (10.332,17.891):
        b.cyl(x,Y,BORE,.573,1.794,mat='Char',n=36,bevel=.12,segs=2)
    b.box(7.156,Y,2.511,9.536,1.401,.377,'Gunblue',.127,2)
    b.box(1.504,Y,2.962,4.935,3.704,.769,'Coal',.233,3)
    for s in (-1,1):
        q=Y+s*.935
        b.prism_xz([(-.352,3.122),(3.654,3.122),(2.614,3.824),(1.343,4.149),
                    (1.114,4.886),(.108,4.893)],q-.397,q+.397,'Char',.144,3)
        b.cyl(.216,q,4.45,.56,.332,mat='Brass',n=16,bevel=.074,segs=2)
        b.cyl(-.082,q,4.45,.19,.214,mat='Ion',n=16,bevel=.071,segs=2)


def shield(b):
    # Real openings on a rolled sheet. Build both skins and each exposed wall.
    X=[21.734,22.697,24.27,25.186,27.008,27.924,29.746,30.662,32.484,33.4,35.222,36.106,37.15]
    A=[-27,-17,-4,10,17,31,45,59,72,81,90,99,108,121,135,149,163,170,184,197,207]
    solid=set()
    for i in range(len(X)-1):
        for j in range(len(A)-1):
            pair=min(j,len(A)-2-j)
            if pair in (1,2) and i in (2,4,6,8,10):continue
            if pair in (4,5) and i in (1,3,5,7,9):continue
            solid.add((i,j))
    bm=bmesh.new()
    p={}
    for i,x in enumerate(X):
        for j,a in enumerate(A):
            for k,r in enumerate((1.653,1.994)):
                p[i,j,k]=bm.verts.new((x,Y+r*cos(radians(a)),BORE+r*sin(radians(a))))
    for i,j in sorted(solid):
        for k in (0,1):bm.faces.new([p[i,j,k],p[i+1,j,k],p[i+1,j+1,k],p[i,j+1,k]])
        for dx,dy in [(1,0),(0,1),(-1,0),(0,-1)]:
            if (i+dx,j+dy) in solid:continue
            s,t=i+max(dx,0),j+max(dy,0)
            u,v=s+abs(dy),t+abs(dx)
            bm.faces.new([p[s,t,0],p[u,v,0],p[u,v,1],p[s,t,1]])
    b.add_bm(bm,'Satin',.055,2,.52)
    for x in (21.96,36.94):
        b.cyl(x,Y,BORE,.583,1.796,1.222,'Char',n=36,bevel=.102,segs=2)
        for s in (-1,1):
            fastener(b,x,Y+s*1.947,BORE,s,.167)


def barrels(b):
    b.cyl(28.254,Y,BORE,24.01,1.389,.964,'Gunblue',n=40,bevel=.092,segs=2)
    b.cyl(40.725,Y,BORE,1.55,1.53,.942,'Char',n=40,bevel=.097,segs=3)
    b.cyl(40.233,Y,BORE,.31,1.567,1.312,'Satin',n=40,bevel=.051)
    b.cyl(32.61,Y,BORE,15.694,1.112,.911,'Black',n=36,bevel=.033)
    b.cyl(23.98,Y,BORE,.902,1.099,mat='Black',n=36)
    # Relieve the underside over the final shell pose before the pump returns.
    b.loft_x([(x,[(Y+.975*cos(i*tau/36),max(low,PUMP+.975*sin(i*tau/36)))
                 for i in range(36)]) for x,low in [(16.56,-3.492),(22.94,-3.492),(23.7,-3.8),(38.46,-3.8)]],
             'Gunblue',.058,2)
    b.box(38.02,Y,-1.056,1.257,2.294,1.783,'Char',.286,3)
    b.cyl(38.491,Y,PUMP,2.255,1.333,mat='Char',n=32,bevel=.142,segs=2)
    b.cyl(38.571,Y,PUMP,.364,1.374,1.019,'Satin',n=32,bevel=.061)
    b.cyl(39.439,Y,PUMP,.587,1.176,mat='Coal',n=32,bevel=.115,segs=2)
    b.cyl(39.72,Y,PUMP,.133,.946,.801,'Gunblue',n=32,bevel=.044)
    b.box(38.615,Y,2.209,2.538,1.533,.728,'Char',.157,2)
    b.prism_xz([(37.819,2.241),(39.681,2.241),(39.079,3.192),(38.721,4.796),
                (38.242,4.796),(38.147,3.257)],Y-.326,Y+.326,'Gunblue',.119,2)
    b.cyl(38.396,Y,4.497,.98,.34,mat='Char',n=20,bevel=.085,segs=2)
    b.cyl(37.917,Y,4.497,.203,.219,mat='Ion',n=20,bevel=.071,segs=2)


def slider(a):
    def ring(width,height,dz=0,power=.73):
        def signed(v):return (-1 if v<0 else 1)*abs(v)**power
        return [(Y+width*signed(cos(tau*i/32)),PUMP+dz+height*signed(sin(tau*i/32))) for i in range(32)]
    bore=ring(1.112,1.112,0,1.)
    outer=ring(1.957,1.621,-.261)
    hollow(a,[(24.588,bore),(24.588,ring(1.685,1.535,-.211)),(25.277,outer),
              (36.296,outer),(36.808,ring(1.685,1.535,-.211)),(36.808,bore)],'Ochre',.099,2)
    inner=ring(1.733,1.487,-.231)
    for i in range(13):
        x=25.489+i*.866
        rib=ring(2.089,1.74,-.254)
        hollow(a,[(x-.285,inner),(x-.285,rib),(x+.285,rib),(x+.285,inner)],'Dune',.071,2)
    for s in (-1,1):
        a.box(30.715,Y+1.543*s,-1.907,11.018,.368,.56,'Dune',.129,2,(s*.56,0,0))


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    shoulder(b)
    handle(b)
    frame(b)
    barrels(b)
    shield(b)
    slider(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),SUFFIXES)]


def camera(cam,legacy=False):
    # Invert the Arena stable framing into Blender's right-handed space.
    pitch,yaw,roll = (2.15,-4.,-7.) if legacy else (2+TILT[0],-5.5+TILT[1],-15+TILT[2])
    offset = (4.,2.15,-.9) if legacy else OFFSET
    ride = Vector((52.+offset[0],-16.2-offset[1],-12.25+offset[2]))
    inv = (Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @
           Matrix.Rotation(radians(roll),3,'X')).transposed()
    forward,up = inv @ Vector((1,0,0)),inv @ Vector((0,0,1))
    cam.location = inv @ (-ride)/.95
    cam.rotation_euler = Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    cam.data.type = 'PERSP'
    cam.data.sensor_fit = 'HORIZONTAL'
    cam.data.sensor_width = 36
    cam.data.lens = 18/tan(radians(36.5))


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Fold studio')
    sc.world.color = (.05,.078,.127)
    sc.cycles.use_denoising = True
    sc.cycles.samples = 5 if STUDY else 18
    for eye,size,power,rgb in [
            ((35,36,47),37,45000,(1.,.9,.81)), ((27,-35,21),30,62000,(.64,.82,1.)),
            ((-35,16,14),23,21000,(.96,.98,1.)), ((13,18,-48),27,13000,(.82,.93,1.)),
            ((76,-12,9),21,18000,(.98,.83,.64))]:
        bpy.ops.object.light_add(type='AREA',location=eye)
        light = bpy.context.object
        light.data.energy,light.data.size,light.data.color = power,size,rgb
        light.rotation_euler = (Vector((17,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam = sc.camera = bpy.context.object
    cam.data.clip_start = .1
    sc.render.resolution_percentage = 100
    sc.render.resolution_x,sc.render.resolution_y = 1280,720
    emission = next(n for n in bpy.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    level = emission.inputs['Emission Strength']
    for key,eye,target,lens,scale in [
            ('play',None,None,0,None), ('side',(11,124,-3),(11,0,-3),0,67),
            ('pickup',(-43,72,25),(10,0,-3),45,None), ('play-load',None,None,0,None),
            ('rear',(-79,0,-4),(0,0,-4),0,47), ('front',(128,0,-4),(0,0,-4),0,47),
            ('legacy',None,None,0,None), ('ads',None,None,0,None), ('load',(11,124,-3),(11,0,-3),0,67),
            ('detail',(-31,19,8),(0,0,0),46,None),
            ('hold',(80,69,13),(12,0,-3),46,None), ('play-sun',None,None,0,None)]:
        if STUDY and key not in ('side','pickup','play','load','front','rear','ads','play-load'):
            continue
        active = key.endswith('load')
        objs[1].location.x = -TRAVEL if active else 0.
        level.default_value = 1.36 if active else .72
        if eye is None:
            camera(cam,key=='legacy')
            if key=='ads':
                cam.location=Vector((-54,0,7.63))
                cam.rotation_euler=Matrix(((0,-1,0),(0,0,1),(-1,0,0))).transposed().to_euler()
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
    objs[1].location.x = 0.


def connected(faces,pts,tree):
    # Each beveled casting must be free of self-intersections. Intended
    # mechanical joints between separate castings must leave no floating pieces.
    roots = list(range(len(pts)))

    def find(i):
        while roots[i]!=i:
            roots[i] = roots[roots[i]]
            i = roots[i]
        return i

    for i,j,k in faces:
        roots[find(i)] = find(j)
        roots[find(i)] = find(k)
    joints = tree.overlap(tree)
    for i,j in joints:
        if i<j and find(faces[i][0])==find(faces[j][0]):
            assert not set(faces[i]).isdisjoint(faces[j]),('self-crossing',i,j,[pts[t] for t in faces[i]+faces[j]])
    for i,j in joints:
        roots[find(faces[i][0])] = find(faces[j][0])
    assert len({find(i) for i in range(len(pts))})==1, ('Detached part',{find(i):pts[find(i)] for i in range(len(pts))})


def shell_pose(t,held=False):
    # Match the existing red insert in ReloadPose and HeldReloadPose.
    def ramp(a,b):
        v=min(1.,max(0.,(t-a)/(b-a)))
        return v*v*(3.-2.*v)
    def turn(p,y,r):
        return Matrix.Rotation(radians(-y),3,'Z')@Matrix.Rotation(radians(-p),3,'Y')@Matrix.Rotation(radians(r),3,'X')
    d=1.-ramp(.31,.615)
    tilt=turn(8+d*17,d*12,d*16)
    mouth=Vector((14.,0,-6.6))
    rest=turn(8,-11,17).inverted()@Vector((0,17,-43))
    feed=mouth+rest*(d*d)+Vector((-7,5,-4))*d+Vector((6,0,1.5))*ramp(.565,.68)
    hold=(feed+Vector((-1.8,2,-1.6))).lerp(mouth+Vector((0,1.3,-1.8)),ramp(.56,.66))
    at=hold.lerp(rest,ramp(.67,.86))
    if held:
        stow=ramp(.05,.32)*(1.-ramp(.34,.59))
        at=shell_pose(.62)[1].lerp(Vector((2,17,-27)),max(stow,ramp(.68,.85)))
        feed=at+tilt@Vector((2,-1.5,1))
    return Matrix.Translation(feed)@tilt.to_4x4(),at


def shell_shape():
    # Conservative closed proxy for ArenaViewModel.BuildReloadInsert.
    rings=[(-3.87,.42),(-3.805,1.23),(-3.615,1.23),(-3.6,1.14),
           (-2.54,1.14),(-2.52,1.12),(-1.97,1.16),(1.85,1.16),(2.7,1.12),(2.735,.9)]
    v=[Vector((x,r*cos(i*tau/24),r*sin(i*tau/24))) for x,r in rings for i in range(24)]
    f=[tuple(range(23,-1,-1)),tuple(range(len(v)-24,len(v)))]
    for k in range(len(rings)-1):
        for i in range(24):
            a,b=24*k+i,24*k+(i+1)%24
            f.append((a,b,b+24,a+24))
    return v,f


def measure(objs,exported=False):
    report,pieces = {},[]
    for obj in objs:
        mesh = obj.data
        mesh.calc_loop_triangles()
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bad = [e for e in bm.edges if not (e.is_manifold and e.is_contiguous)]
        assert not bad,(obj.name,len(bad),bad[0].verts[0].co)
        bm.free()
        pts = [obj.matrix_world @ v.co for v in mesh.vertices]
        faces = [tuple(t.vertices) for t in mesh.loop_triangles]
        shortest = min((pts[tri[i]]-pts[tri[i-1]]).length for tri in faces for i in range(3))
        min_area = min(t.area for t in mesh.loop_triangles)
        mats = [m.name.partition('.')[0] for m in mesh.materials]
        report[obj.name] = dict(triangles=len(faces),bounds=studio.bounds(pts),slots=mats,
                                min_edge_cm=shortest,min_area_cm2=min_area)
        print(obj.name,report[obj.name],flush=True)
        assert shortest>.001,(obj.name,'short edge',shortest)
        assert min_area>.000055,(obj.name,'small face',min_area,min(mesh.loop_triangles,key=lambda t:t.area).center)
        assert all(t.normal.length>.98 for t in mesh.loop_triangles)
        if exported:
            assert len(faces)==len(mesh.polygons) and len(mesh.uv_layers)==1
            assert all(-.001<=u<=1.001 for l in mesh.uv_layers.active.data for u in l.uv)
            assert mats==['Chassis_'+NAME]+(['Ion'] if obj==objs[0] else []),mats
        pieces.append((pts,faces))
    body,collar = pieces
    fixed = BVHTree.FromPolygons(*body,all_triangles=True)
    connected(body[1],body[0],fixed)
    connected(collar[1],collar[0],BVHTree.FromPolygons(*collar,all_triangles=True))
    grips = {}
    for key in ('grip_r','grip_l'):
        p = Vector(SOCKETS[key])
        grips[key] = []
        for side in (-1,1):
            direction = Vector((0,side,0))
            hit = fixed.ray_cast(p-direction*7,direction,10)[0]
            assert hit is not None and 1.62<(hit-p).length<2.5,(key,hit)
            grips[key].append(list(hit))
    lip = [v for v in body[0] if v.x>41.499]
    tip = Vector((41.5,Y,BORE))
    assert lip and max(v.x for v in body[0])<41.501
    assert ((sum(lip,Vector())/len(lip))-tip).length < .01
    # Match FSaltMuzzleTest's 1.5 cm sample depth in the engine.
    rim=np.array([tuple(v) for v in body[0] if v.x>=41.5-1.5])
    np.testing.assert_allclose((rim.min(axis=0)+rim.max(axis=0))[1:]*.5,[Y,BORE],atol=.01)
    for i in range(48):
        a=tau*i/48
        for radius in (0.,.782):
            ray=tip+Vector((.25,radius*cos(a),radius*sin(a)))
            end=fixed.ray_cast(ray,Vector((-1,0,0)),20)[0]
            assert end and end.x<24.6,end
    ion=[body[0][j] for p in objs[0].data.polygons
         if objs[0].data.materials[p.material_index].name.partition('.')[0]=='Ion' for j in p.vertices]
    assert ion and all(p.z>4.1 for p in ion)
    assert all(any(abs(v.y-Y-i*.935)<.24 for v in ion) for i in (-1,0,1))
    radial=[Vector((p.y-Y,p.z-PUMP)).length for p in collar[0]]
    assert min(radial)>1.065 and max(radial)<2.55
    samples = 121 if not STUDY else 11
    for i in range(samples):
        shift = Vector((-TRAVEL*i/(samples-1),0,0))
        mobile = [v+shift for v in collar[0]]
        moving = BVHTree.FromPolygons(mobile,collar[1],all_triangles=True)
        hits = fixed.overlap(moving)
        if hits:
            a,c = hits[0]
            raise AssertionError(('body contact',i,len(hits),body[0][body[1][a][0]],mobile[collar[1][c][0]]))
    points,polys=shell_shape()
    idle=BVHTree.FromPolygons(*collar,all_triangles=True)
    for held in (False,True):
        for i in (range(160,321) if held else range(150,341)):
            transform,_=shell_pose(i/500,held)
            shell=BVHTree.FromPolygons([transform@v for v in points],polys)
            assert not shell.overlap(fixed) and not shell.overlap(idle),('shell contact',i,held)
    return dict(meshes=report,contacts=grips,shell_samples=352,ion=studio.bounds(ion),samples=samples,
                radial_cm=[min(radial),max(radial)],travel_cm=TRAVEL,lip=studio.bounds(lip))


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
    report['atlas_gaps_px'] = studio.atlas_gap(objs)
    (ROOT/'roundtrip.json').write_text(json.dumps(report,indent=2))
    return report


def main():
    folder = ROOT/('study' if STUDY else 'review')
    if '--audit' in sys.argv:
        audit()
        return
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'FoldBaked.blend'))
        forge.configure_cycles(bpy.context.scene,samples=8,use_gpu=True)
        render([bpy.data.objects['SM_'+NAME+suffix] for suffix in SUFFIXES],folder)
        return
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'FoldStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    print('Pairwise spacing',studio.atlas_gap(objs),flush=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'FoldSource.blend'),compress=True)
    previous = studio.NAME
    try:
        studio.NAME = NAME
        tex = studio.bake(objs)
    finally:
        studio.NAME = previous
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,.42)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'FoldBaked.blend'),compress=True)
    render(objs,folder)
    result = audit()
    rig = dict(id=NAME,**SOCKETS,ion=ION)
    for key in ('triangles','bounds'):
        rig[key] = {name:entry[key] for name,entry in result['meshes'].items()}
        for name,value in rig[key].items():
            original = source['meshes'][name][key]
            if key=='triangles':
                assert original==value,name
            else:
                np.testing.assert_allclose(original,value,rtol=0,atol=.0001)
    for lower,upper in rig['bounds'].values():
        lower[1],upper[1] = -upper[1],-lower[1]
    (ROOT/'rig.json').write_text(json.dumps(rig,indent=2,allow_nan=False))
    print('Fold complete',flush=True)


if __name__=='__main__':
    main()
