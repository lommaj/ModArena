"""Build Reach r01 in background Blender with MA_ATELIER set outside Content.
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
import Skip158 as compact
import Glacier158 as studio
from Pulse158 import fastener
from Vortex158 import connected

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Reach158'
STUDY = '--study' in sys.argv
ION=(.44520,.78354,.33716)
GLOW='b2e59d'
SOCKETS=dict(grip_r=(2,0,-8.5),grip_l=(23,0,-5.),muzzle=(60.5,0,.23))
SUFFIXES=('_Open','_Action','_Mag')


def palette():
    forge.MAT_DEFS.update({
        'Sand': ((.835,.683,.512),.17,.27,.42,(.927,.861,.712),4.3,(2,1,2),(0,0,0),0,.053,'paint'),
        'Focus': ((.911,.684,.311),.73,.195,.345,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'metal'),
        'Violet': ((.335,.152,.435),.315,.123,.203,(.517,.281,.724),3.8,(1,2,1),(0,0,0),0,.015,'metal'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Sand','Char','Coal','Satin'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats


def slide_tab(t):
    return Matrix.Translation((-3.3*t,0,0))


def receiver(b,a):
    # Same ergonomic guard family as Skip. The stock and seams are lower here.
    start=len(b.v)
    compact.handle(b)
    b.v[start:]=[(x+1.,y,z-1.) for x,y,z in b.v[start:]]
    b.prism_xz([(-3.1,-1.663),(-3.1,1.466),(-2.12,2.562),(25.615,2.562),(25.615,-2.743),
                (10.667,-2.743),(9.211,-2.965),(2.432,-2.965),(.788,-1.663)],
               -2.017,2.017,'Coal',.276,3)
    b.box(14.981,0,2.43,27.965,3.373,.697,'Char',.182)
    b.box(18.663,0,2.818,31.559,2.962,.402,'Black',.094,2)
    for sign in (-1,1):
        b.prism_xz([(.188,-1.626),(.188,.248),(12.676,.248),(16.106,-.416),
                    (16.106,-2.832),(10.831,-2.832),(10.831,-1.626)],
                   1.848*sign,2.441*sign,'Char',.148,2)
        b.box(11.835,2.332*sign,-1.767,3.291,.609,2.175,'Coal',.18,2)
        b.box(6.531,2.271*sign,-.773,4.492,.583,1.443,'Black',.119,2)
        b.box(6.531,2.482*sign,-.773,3.92,.432,1.055,'Char',.112,2)
        fastener(b,7.601,sign*2.655,-.76,.49)
        b.box(7.458,2.801*sign,-1.035,.436,.357,1.022,'DarkSteel',.114,2,(0,.41,0))
        fastener(b,11.609,sign*2.611,-1.467,.337)
        b.box(3.53,sign*2.059,2.094,10.311,.359,.926,'Gunmetal',.172,2)
    # The dark slider extends to a near-side hook. Its channel continues below the cushion.
    b.box(16.41,-1.933,1.21,9.393,.178,1.582,'Black',.056)
    b.box(13.747,2.148,1.209,7.612,.739,2.152,'Char',.238,3)
    b.box(13.941,2.51,1.064,5.463,.237,1.299,'DarkSteel',.061,2)
    b.box(13.134,2.589,1.083,3.266,.144,.528,'Black',.049,2)
    b.box(11.968,2.654,1.062,.357,.108,.237,'Ion',.037,2)
    b.box(3.317,2.109,.92,12.823,.451,1.12,'Black',.081)
    a.prism_xz([(-10.602,.157),(-10.602,1.743),(-2.3,1.743),(-1.639,1.472),(8.911,1.472),
                (9.395,.83),(9.036,.231),(-7.372,.231),(-8.262,-1.474),(-9.963,-1.474)],
               2.477,2.997,'Char',.153,3)
    a.box(7.811,3.142,.888,2.66,.707,1.099,'Gunmetal',.159,3)
    for i in range(7):
        a.box(6.937+.295*i,3.502,.884,.15,.15,.773,'Char',.046,2,(0,-.182,0))
    fastener(a,-9.381,3.012,.785,.369)
    fastener(a,-2.267,3.009,.935,.275)


def shoulder(b):
    b.prism_xz([(-17.729,-7.105),(-17.729,2.22),(-15.901,2.22),(-14.61,1.424),
                (-5.365,1.424),(-4.12,2.325),(-1.87,2.325),(-1.87,-1.718),
                (-5.472,-1.718),(-9.344,-2.183),(-11.451,-4.89)],-2.176,2.176,'Coal',.329,3)
    b.box(-17.626,0,-2.36,1.693,4.935,9.968,'BlackRubber',.637,4)
    for i in range(13):
        b.box(-18.443,0,-6.21+i*.632,.173,3.756,.421,'Black',.071,2)
    b.box(-5.749,1.909,-1.98,3.962,1.281,1.043,'Char',.196,3)
    for sign in (-1,1):
        b.prism_xz([(-17.246,2.035),(-15.31,2.035),(-14.361,1.15),(-14.361,-1.946),
                    (-10.854,-1.946),(-9.916,-2.796),(-11.647,-5.118),(-17.246,-5.118)],
                   1.808*sign,2.426*sign,'Char',.136,3)
        for z in (-4.004,1.068):fastener(b,-16.218,2.449*sign,z,.426)
    # Fixed molded cushion with a shallow, continuous hollow.
    b.prism_xz([(-15.339,2.424),(-14.691,3.184),(-12.537,2.954),(-10.341,2.808),
                (-8.553,2.826),(-6.111,3.115),(-4.279,3.649),(-3.148,3.291),
                (-5.322,1.134),(-14.415,1.134)],-2.399,2.399,'BlackRubber',.297,4)
    b.prism_xz([(-14.843,2.921),(-14.47,3.283),(-12.15,3.033),(-10.361,2.929),
                (-8.413,2.946),(-6.035,3.233),(-4.313,3.771),(-4.03,3.442),(-6.,2.79),(-14.192,2.441)],
               -2.174,2.174,'Black',.103,2)


def fore(b):
    b.box(35.858,0,-.032,32.72,4.06,3.89,'DarkSteel',.596,3)
    b.box(35.719,0,1.999,32.665,3.742,.904,'Sand',.219,2)
    b.box(41.848,0,2.369,19.335,2.447,.591,'Char',.168,2)
    b.box(36.449,0,-1.543,32.888,4.638,1.735,'Sand',.27,3)
    for s in (-1,1):
        def plate(pts):
            b.prism_xz(pts,1.672*s,2.575*s,'Sand',.101,2)
        plate([(17.756,2.274),(25.222,2.274),(25.222,-.543),(23.811,-2.766),
               (22.896,-2.766),(21.524,-.26),(17.756,-.26)])
        plate([(48.662,2.276),(51.52,2.276),(52.716,.638),(51.644,-1.713),
               (48.662,-1.713)])
        plate([(24.926,.049),(49.069,.049),(49.069,-1.379),(23.915,-1.379)])
        plate([(24.983,1.365),(49.11,1.365),(49.11,2.279),(24.983,2.279)])
        for i in range(3):
            b.box(30.587+i*6.064,2.111*s,.724,1.119,.926,1.728,'Sand',.167,3)
        b.box(36.91,1.982*s,.674,23.478,.32,1.794,'Black',.156,2)
        fastener(b,50.014,2.57*s,.507,.369)
        fastener(b,22.262,2.575*s,1.02,.381)
        fastener(b,20.642,2.575*s,1.02,.274)
    for i in range(24):
        b.box(28.117+.91*i,0,2.655,.572,2.28,.311,'Gunmetal',.084,1)
    b.box(50.113,0,2.864,2.983,2.423,.684,'Coal',.163,2)
    for x,l,ro,ri,mat in [(52.899,3.223,1.196,.625,'Char'),(54.171,1.359,1.347,.711,'Gunmetal'),
                          (54.977,.658,1.449,.712,'Coal'),(57.324,4.553,1.098,.613,'Black'),
                          (59.961,1.078,1.318,.686,'Char')]:
        b.cyl(x,0,.23,l,ro,ri,mat,n=32,bevel=.064)
    for j in range(6):
        b.arc_band(57.353,0,.23,4.24,1.059,1.318,10+60*j,50+60*j,'Char',8,.045)
    # Fore-end is broad enough for both the full-size glove and remote hand anchor.
    b.prism_xz([(22.157,-1.91),(44.391,-1.91),(40.532,-5.37),(22.157,-5.37)],
               -2.579,2.579,'BlackRubber',.311,3)
    for i in range(24):
        b.box(23.292+.748*i,0,-3.724,.638,5.473,3.311,'Black',.204,2,(0,.314,0))


def feed(b,m):
    for x in (14.418,22.382):
        b.box(x,0,-3.444,.842,4.933,3.852,'Coal',.141,2)
    for sign in (-1,1):
        b.box(18.355,2.254*sign,-3.652,8.386,.633,3.366,'Char',.164,2)
        b.box(18.343,2.527*sign,-3.848,7.093,.255,2.359,'Coal',.099,2)
        b.box(18.305,2.684*sign,-4.836,6.984,.134,.281,'Char',.053,1)
    m.box(18.406,0,-7.121,6.519,3.236,8.118,'Char',.286,3)
    for sign in (-1,1):
        m.box(18.413,1.617*sign,-7.854,5.702,.211,5.874,'Coal',.098,2)
        for x in (16.481,20.298):
            m.box(x,1.741*sign,-8.272,.579,.21,5.047,'Char',.083,2)
    m.box(18.401,0,-11.284,6.861,3.814,.961,'DarkSteel',.157,2,(0,-.078,0))
    m.box(18.401,0,-11.763,6.591,3.493,.243,'Satin',.093,2,(0,-.078,0))


def scope(b):
    # The coated rear surface, not the outside of its rubber lip, defines the sight point.
    z=6.68
    for x,l,ro,ri,mat in [(6.19,.452,2.192,1.854,'Coal'),(7.48,2.383,2.326,1.734,'Char'),
                           (8.998,.93,2.352,1.709,'Focus'),(10.339,1.978,2.295,1.717,'Coal'),
                           (16.977,11.855,1.534,0,'Char'),(23.154,3.986,1.817,1.311,'Coal'),
                           (25.241,.794,1.898,1.418,'Char')]:
        b.cyl(x,0,z,l,ro,ri,mat,n=36,bevel=.061)
    # Shallow coated lens with a real curved front and a planar back.
    lens=bmesh.new()
    rings=[]
    for i in range(1,8):
        r=1.814*i/7
        row=[lens.verts.new((6.42+.049*r*r,r*cos(tau*j/36),z+r*sin(tau*j/36))) for j in range(36)]
        if rings:
            for j in range(36):lens.faces.new((rings[-1][j-1],rings[-1][j],row[j],row[j-1]))
        else:
            center=lens.verts.new((6.42,0,z))
            for j in range(36):lens.faces.new((center,row[j],row[j-1]))
        rings.append(row)
    back=[lens.verts.new((6.963,v.co.y,v.co.z)) for v in rings[-1]]
    for j in range(36):lens.faces.new((rings[-1][j-1],rings[-1][j],back[j],back[j-1]))
    lens.faces.new(back)
    b.add_bm(lens,'Violet',.063,2)
    b.cyl(7.24,0,z,.189,1.842,1.53,'Black',36,bevel=.049)
    b.cyl(25.17,0,z,.208,1.514,0,'Black',32,bevel=.052)
    b.box(15.728,0,3.165,13.974,3.166,.751,'Gunmetal',.139,2)
    for x in (12.402,19.528):
        b.box(x,0,4.185,2.683,2.731,1.816,'Coal',.219,3)
        b.cyl(x,0,z,1.758,1.874,1.387,'DarkSteel',28,bevel=.063)
        for s in (-1,1):
            b.box(x,1.798*s,z,1.622,.438,1.075,'Char',.129,2)
            fastener(b,x,2.014*s,z,.316)
            fastener(b,x,1.6*s,3.178,.263)
    for axis,xyz in [('Y',(15.84,0,z)),('Z',(15.84,0,z+1.19))]:
        b.cyl(*xyz,4.495 if axis=='Y' else 2.192,1.418,0,'Coal',28,axis=axis,bevel=.105)
    b.cyl(15.84,0,8.878,.596,1.569,0,'Char',24,axis='Z',bevel=.094)
    b.cyl(15.84,2.33,z,.36,1.196,0,'Gunmetal',24,axis='Y',bevel=.065)
    b.cyl(15.84,2.49,z,.151,.967,0,'Coal',24,axis='Y',bevel=.046)
    for i in range(18):
        t=tau*i/18.
        b.box(15.84+1.546*cos(t),1.546*sin(t),8.894,.226,.323,.42,'Gunmetal',.056,1,(0,0,t))


def make_meshes():
    receiver_geo,slider,mag=[forge.GeoBuilder() for _ in SUFFIXES]
    receiver(receiver_geo,slider)
    shoulder(receiver_geo)
    fore(receiver_geo)
    feed(receiver_geo,mag)
    scope(receiver_geo)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((receiver_geo,slider,mag),SUFFIXES)]


def camera_basis(alternate=True):
    pitch,yaw,roll=(-2.8,-13.,-8.) if alternate else (2.15,-2.5,-7.)
    turn=Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((56.,-21.2,-12.1)) if alternate else Vector((56.,-19.6,-13.35))
    inverse=turn.transposed()
    return inverse@(-mount)/.94,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('Reach studio')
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
            ('side',(21.3,145,-2),(21.3,0,-2),0,84),
            ('pickup',(-43,86,22),(17,0,-3.7),39,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,52),
            ('rear',(-79,0,-1),(0,0,-1),0,52),
            ('opposite',(21.3,-140,-2),(21.3,0,-2),0,84),
            ('glance',(-54,29,13),(9,0,-1),40,None),
            ('detail',(-15,32,14),(3,0,3),43,None),
            ('reload',(-12,42,10),(12,0,-6),43,None),
            ('pulse',(-15,32,14),(3,0,3),43,None),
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
    grip=Vector((18.4,1,-10.5))
    slide=ramp(.16,.255)-ramp(.535,.64)
    away=ramp(.255,.345)-ramp(.38,.535)
    seat=ramp(.56,.64)-ramp(.64,.735)
    rest=Vector((2,17,-27)) if held else turn(
        9+1.8*seat,-27+4*(ramp(.17,.27)-ramp(.27,.47)),48+3*seat).inverted()@Vector((0,17,-43))
    at=(grip+Vector((0,0,-6*slide))).lerp(rest,away)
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
    assert abs(max(v.x for v in pts)-60.5)<.001
    lip=studio.bounds([v for v in pts if v.x>60.499])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(60.5,0,.23)[i])<.01
    assert body.ray_cast(Vector((-30,0,9.768)),Vector((1,0,0)))[0] is None
    for x,z in ((2,-8.5),(23,-5.),(29,-4.5)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    # The existing RaisedScope pose targets the center of the physical glass.
    rear=body.ray_cast(Vector((-30,0,6.68)),Vector((1,0,0)))[0]
    assert (rear-Vector((6.42,0,6.68))).length<.001,rear
    assert body.ray_cast(Vector((16,-2.17,1.1)),Vector((0,-1,0)))[0] is None
    gap=10.
    for i in range(133):
        turn=slide_tab(i/132.)
        vs=[turn@v for v in ap]
        moving=BVHTree.FromPolygons(vs,af,all_triangles=True)
        hits=body.overlap(moving)
        assert not hits,('tab collision',i,pts[ts[hits[0][0]][0]],vs[af[hits[0][1]][0]])
        assert moving.ray_cast(Vector((-30,0,9.768)),Vector((1,0,0)))[0] is None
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
    return dict(meshes=report,tab_gap_cm=gap,tab_samples=133,ocular=list(rear),mag_samples_per_path=121,lip=lip)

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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'ReachBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ReachStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ReachSource.blend'),compress=True)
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
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ReachBaked.blend'),compress=True)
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
    print('Reach complete',flush=True)


if __name__=='__main__':
    main()
