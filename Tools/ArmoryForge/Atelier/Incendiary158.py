"""Build Incendiary r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Incendiary158'
STUDY = '--study' in sys.argv
ION=(1.,.27,.035)
GLOW='ff8e35'
SOCKETS=dict(grip_r=(3,0,-9.5),grip_l=(20,0,-7.5),muzzle=(46,0,.2))
SUFFIXES=('','_Action')


def palette():
    forge.MAT_DEFS.update({
        'Oxblood': ((.508,.128,.114),.392,.191,.395,(.893,.363,.142),3.37,(2,3,1),(0,0,0),0,.056,'paint'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Chalk': ((.904,.809,.647),.219,.336,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Bronze': ((.77,.583,.349),.715,.297,.42,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Heat': ((.285,.122,.099),.54,.282,.479,(.674,.413,.339),3.9,(3,2,7),(0,0,0),0,.07,'metal'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Chalk','Char','Coal','Satin','Oxblood','Collar'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats


def sleeve_pose(t):
    return Matrix.Translation((-3.6*t,0,0))



def handles(b):
    # Same wraps as the fitted Pyro gloves. The stationary front cradle is
    # supported from its ends, below the swept volume of the lower capsule.
    from Skip158 import handle
    start=len(b.v)
    handle(b)
    b.prism_xz([(-5.77,-1.349),(-5.427,-.874),(-3.802,-.804),(.314,-.804),
                (-.443,-1.421)],-2.197,2.197,'Char',.238,3)
    b.prism_xz([(-5.54,-1.385),(-5.36,-.935),(-3.832,-.854),(-2.12,-.854),
                (-2.856,-1.385)],2.037,2.611,'BlackRubber',.119,2)
    b.box(3.726,0,-.754,10.367,3.355,1.502,'Char',.196,3)
    b.v[start:]=[(x+2.,y,z-2.) for x,y,z in b.v[start:]]
    b.prism_xz([(-2.085,-3.21),(-1.37,-2.081),(10.115,-1.719),(11.27,-3.421),
                (11.27,-6.148),(10.281,-6.441),(10.23,-3.373)],-1.658,1.658,'Coal',.11,2)
    start=len(b.v)
    b.box(21.41,0,-6.908,14.421,4.471,2.28,'Coal',.339,3)
    b.prism_xz([(14.237,-5.761),(14.237,-8.017),(16.589,-10.116),(26.181,-10.116),
                (28.348,-8.123),(28.348,-5.761)],-2.369,2.369,'BlackRubber',.369,3)
    for s in (-1,1):
        b.prism_xz([(14.71,-6.046),(14.71,-7.861),(16.689,-9.776),(26.093,-9.776),
                    (27.82,-8.031),(27.82,-6.046)],2.219*s,2.506*s,'Char',.115,2)
        for i in range(9):
            b.box(16.865+i*1.179,2.491*s,-7.968,.707,.191,2.576,'Coal',.086,2,(0,-.16,0))
    for i in range(9):
        b.box(17.386+i*.973,0,-10.184,.61,4.27,.338,'Coal',.059,2)

    b.v[start:]=[(x,y,z-.793) for x,y,z in b.v[start:]]


def receiver(b):
    # Planar channels break up the canted rear. The only luminous piece is
    # the amber rest mark in the octagonal tail, visible from either side.
    b.prism_xz([(-4.684,-1.609),(-3.357,1.198),(-.283,2.636),(4.,2.636),
                (7.121,4.598),(10.742,4.598),(12.244,3.523),(12.244,-3.811),
                (10.789,-3.811),(9.587,-2.454),(-3.42,-2.431)],-2.392,2.392,'Coal',.37,3)
    b.box(1.998,0,2.735,8.946,3.867,1.296,'Char',.289,3)
    b.box(1.998,0,3.197,7.921,3.32,.631,'Gunmetal',.166,3)
    b.box(7.372,0,3.626,3.482,3.585,1.512,'Char',.244,2)
    for x,r,w,m in [(-3.728,2.237,2.441,'Facet'),(-4.828,2.027,.869,'Coal'),
                    (-5.121,1.843,.663,'Gunmetal'),(-5.416,1.493,.419,'Black')]:
        b.cyl(x,0,.285,w,r,0.,m,n=8,phase=tau/16,bevel=.118,segs=2)
    b.box(-5.624,0,.262,.333,.965,2.571,'Bronze',.141,3)
    b.box(-5.745,0,.262,.262,.802,2.374,'Black',.114,3)
    b.box(-5.863,0,.262,.248,.523,2.135,'Ion',.12,3)
    for s in (-1,1):
        b.prism_xz([(-3.514,.966),(-.438,2.518),(3.949,2.518),(7.153,1.169),(9.247,1.169),
                    (9.247,-1.434),(4.621,-1.434),(3.275,-.332),(.487,-.332),(-1.727,-1.965)],
                   2.04*s,2.782*s,'Char',.183,3)
        b.prism_xz([(-2.8,.775),(-.32,2.209),(3.87,2.209),(6.979,.837),(8.932,.837),
                    (8.932,-1.14),(4.843,-1.14),(3.503,-.058),(.365,-.058),(-1.55,-1.445)],
                   2.54*s,2.872*s,'Facet',.114,2)
        for x,z in [(-1.014,.84),(7.691,-.207)]:
            fastener(b,x,2.864*s,z,.345)
    for x,w,r,m in [(9.927,3.482,4.67,'Char'),(11.34,2.247,5.289,'Black'),(11.348,1.913,5.178,'Facet')]:
        b.cyl(x,0,.2,w,r,0.,m,n=12,phase=tau/24,bevel=.234,segs=3)
    for s in (-1,1):
        b.box(10.237,s*4.639,.228,.687,.397,2.873,'Bronze',.126,2)
        b.box(10.251,s*4.789,.213,.354,.183,2.243,'Heat',.063,2)


def lozenge(b,profile,y_radius,z_radius,center,mat):
    def curve(f):
        return (1 if f>=0 else -1)*abs(f)**.77
    b.loft_x([(x,[(y_radius*r*curve(cos(t*tau/32)),center+z_radius*r*curve(sin(t*tau/32)))
                   for t in range(32)]) for x,r in profile],mat,bevel=0.)


def face(b):
    # A smoothly closed, vertical oval. The pin lies on the small flat crown.
    lozenge(b,[(36.597,.973),(38.32,1.),(39.359,.974),(40.699,.907),(42.161,.799),
               (43.574,.64),(44.78,.492),(45.55,.304),(45.89,.158),(46.,.064)],
            4.133,5.049,.2,'Coal')
    for x,r,m in [(36.042,1.006,'Black'),(37.298,1.033,'Gunmetal'),(37.625,1.003,'Black')]:
        lozenge(b,[(x-.49,r*.974),(x-.403,r),(x+.288,r),(x+.403,r*.966)],
                4.218,5.252,.2,m)


def harness(b):
    # Fixed bridge and toe clips. The back of each enamel capsule nests
    # inside the covered volume during recovery.
    b.prism_xz([(10.034,3.141),(10.644,5.081),(12.716,7.2),(34.212,7.2),
                (37.551,5.461),(37.214,4.281),(34.667,5.87),(12.819,5.87),(11.823,3.087)],
               -1.714,1.714,'Char',.21,3)
    b.box(22.355,0,7.154,10.652,2.853,.296,'Gunmetal',.131,2)
    b.prism_xz([(10.726,-3.25),(10.221,-4.271),(12.724,-7.378),(34.048,-7.378),
                (37.621,-4.772),(37.056,-3.95),(34.52,-5.681),(12.859,-5.681),(11.752,-3.141)],
               -1.748,1.748,'Char',.171,3)
    for s in (-1,1):
        def plate(path,y0,y1,m,rad):
            b.prism_xz(path,y0*s,y1*s,m,rad,2)
        plate([(11.234,-3.263),(11.234,3.671),(14.483,5.341),(18.938,7.16),(22.127,7.16),
               (22.127,6.234),(15.47,3.763),(14.023,1.703),(14.023,-1.71),
               (16.872,-3.462),(16.083,-5.268)],4.054,4.786,'Char',.234)
        plate([(12.812,-1.237),(36.358,-1.237),(36.358,1.635),(12.812,1.635)],3.981,4.836,'Black',.154)
        plate([(11.186,-.773),(11.186,.931),(14.918,3.086),(17.868,1.78),(32.105,1.78),
               (33.466,1.115),(36.321,1.115),(36.321,-.731),(33.283,-.731),(32.107,-1.41),
               (17.874,-1.41),(14.918,-2.686)],4.198,5.124,'Chalk',.173)
        plate([(11.021,-.74),(11.021,1.138),(14.886,1.138),(16.126,.21),(14.896,-.74)],
              4.73,5.328,'Coal',.19)
        for x,z in [(14.078,.237),(15.27,2.023),(15.27,-1.648)]:
            fastener(b,x,s*(5.298 if x<15 else 5.118),z,.315)
        for i in range(5):
            x=19.718+2.501*i
            for w,h,y,m in [(1.421,2.625,5.143,'Bronze'),(1.184,2.349,5.216,'Black')]:
                b.box(x,s*y,.195,w,.251,h,m,.114,2,(0,-.537,0))
        b.box(34.931,s*4.993,.19,2.926,.507,1.423,'Facet',.173,2)
        for i in range(5):
            b.box(33.962+i*.469,5.23*s,.188,.195,.136,1.13,'Gunmetal',.058,1)
        b.box(25.779,s*2.155,6.783,15.711,1.874,.795,'Coal',.171,2)
        b.box(34.375,s*1.615,6.135,5.674,2.488,.689,'Gunmetal',.189,2,(0,.292,0))


def carriage(b):
    # One slider, two continuous shells. The shared web passes inside
    # the side rails, so neither sightline exposes an unsupported piece.
    b.box(25.143,0,.2,13.541,5.246,4.977,'Black',.447,3)
    profile=[(16.937,.339),(17.309,.582),(17.917,.821),(18.726,.943),
             (19.729,1.),(31.837,1.),(32.53,.973),(33.348,.881),(34.065,.679),(34.47,.458)]
    for s in (-1,1):
        z=.2+3.038*s
        lozenge(b,profile,3.655,2.198,z,'Oxblood')
        for x in [25.487,26.788]:
            n=len(b.v)
            lozenge(b,[(x-.473,.977),(x-.435,1.017),(x-.391,1.022),(x+.391,1.022),
                       (x+.435,1.017),(x+.473,.977)],3.655,2.198,z,'Chalk')
            b.v[n:]=[(a-.252*(h-z)*s,y,h) for a,y,h in b.v[n:]]
        for x in [19.93,31.431]:
            lozenge(b,[(x-.162,.993),(x-.094,1.021),(x+.101,1.021),(x+.154,.99)],3.655,2.198,z,'Heat')
        for x,w,r,m in [(17.142,1.539,1.367,'Facet'),(17.992,.647,1.752,'Bronze'),
                        (34.297,1.887,1.236,'Gunmetal'),(34.489,.751,1.397,'Heat')]:
            b.cyl(x,0,z,w,r,0.,m,n=24,bevel=.12,segs=2)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    handles(b)
    receiver(b)
    harness(b)
    face(b)
    carriage(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),SUFFIXES)]


def camera_basis(alternate=True):
    pitch,yaw,roll=(2.4,-16.8,-8.) if alternate else (2.,-6.5,-10.)
    turn=Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((58.5,-22.5,-14.26)) if alternate else Vector((55.,-16.7,-12.55))
    inverse=turn.transposed()
    return inverse@(-mount)/(.914 if alternate else 1.),inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('Incendiary studio')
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
            ('side',(22,145,-4),(22,0,-4),0,66),
            ('pickup',(-45,63,22),(21,0,-3.),40,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,57),
            ('rear',(-79,0,-1),(0,0,-1),0,57),
            ('opposite',(22,-140,-4),(22,0,-4),0,66),
            ('glance',(-48,41,16),(8,0,-3),38,None),
            ('detail',(-11,41,14),(12,0,.5),39,None),
            ('pulse',(-11,41,14),(12,0,.5),39,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = sleeve_pose(1. if active else 0.)
        level.default_value=.08 if active else 2.1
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
    assert abs(max(v.x for v in pts)-46.)<.001
    lip=studio.bounds([v for v in pts if v.x>45.999])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(46.,0.,.2)[i])<.01
    for x,z in ((3,-9.5),(20.,-7.5),(24.,-7.)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    assert body.ray_cast(Vector((53,0,.2)),Vector((-1,0,0)))[0].x > 45.99
    gap=10.
    for j,(xyz,faces) in enumerate(pieces[1:]):
        for i in range(105):
            turn=sleeve_pose(i/104.)
            vs=[turn@v for v in xyz]
            moving=BVHTree.FromPolygons(vs,faces,all_triangles=True)
            hits=body.overlap(moving)
            assert not hits,('sleeve collision',j,i,pts[ts[hits[0][0]][0]],vs[faces[hits[0][1]][0]])
            if i%4==0:gap=min(gap,min(body.find_nearest(v)[-1] for v in vs))
    if gap<.1:
        near=min((body.find_nearest(q)[-1],tuple(q),tuple(body.find_nearest(q)[0])) for v in ap for q in (v,sleeve_pose(1.)@v))
        print(near)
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'IncendiaryBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'IncendiaryStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'IncendiarySource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'IncendiaryBaked.blend'),compress=True)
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
    print('Incendiary complete',flush=True)


if __name__=='__main__':
    main()
