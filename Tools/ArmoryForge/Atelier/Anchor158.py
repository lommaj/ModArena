"""Build Anchor r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Anchor158'
STUDY = '--study' in sys.argv
ION=(1.,.39157,.07036)
GLOW='ffa84b'
SOCKETS=dict(grip_r=(4,0,-9.5),grip_l=(20,0,-8),muzzle=(32.63,0,.11))
SUFFIXES=('','_Action')


def palette():
    forge.MAT_DEFS.update({
        'Petrol': ((.113,.249,.242),.43,.339,.436,(.286,.398,.336),4.622,(5,3,2),(0,0,0),0,.076,'paint'),
        'Yellow': ((.971,.615,.096),.28,.296,.484,(.998,.801,.213),3.37,(2,3,1),(0,0,0),0,.056,'paint'),
        'Amber': ((1.,.599,.161),.16,.186,.28,(1.,.817,.362),1.8,(3,1,1),(1.,.348,.072),1.899,.018,'glass'),
        'HotBlue': ((.185,.251,.396),.73,.214,.354,(.336,.445,.963),4.31,(5,1,1),(0,0,0),0,.052,'metal'),
        'HotGold': ((.742,.418,.213),.79,.226,.354,(.988,.669,.423),4.31,(5,1,1),(0,0,0),0,.052,'metal'),
        'HotViolet': ((.49,.313,.435),.81,.235,.354,(.455,.492,.833),4.31,(5,1,1),(0,0,0),0,.054,'metal'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Chalk': ((.848,.801,.696),.166,.234,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Bronze': ((.796,.495,.228),.69,.24,.42,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Chalk','Char','Coal','Satin','Yellow','Petrol','Collar'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats


def sleeve_pose(t):
    return Matrix.Translation((-2.4*t,0,0))


def underframe(b):
    # Same fitted rear grip as the crew carbine, tucked under the moving collar.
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
    b.v[n:]=[(x+3.,y,z-4.923) for x,y,z in b.v[n:]]
    b.box(8.207,0,-4.813,14.528,4.279,1.581,'Petrol',.354,3)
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


def tube(b):
    # Recessed single opening with a heat-stained rolled edge. The material
    # changes run all the way around the lip to read from below as well.
    for x,length,r,bore,m in [
        (6.794,28.398,3.842,0,'Coal'),(15.541,21.137,4.411,3.531,'Char'),
        (25.851,10.321,4.446,3.615,'Gunmetal'),(29.653,3.444,4.624,4.143,'Coal'),
        (30.911,1.723,4.941,4.038,'HotBlue'),(31.642,1.131,4.955,4.08,'HotGold'),
        (32.211,.838,4.946,3.992,'HotViolet'),(30.486,3.998,4.183,3.531,'DarkSteel'),
        (23.78,5.777,3.854,3.311,'Black'),(21.125,1.361,3.629,0,'Black'),
        (26.064,.412,4.519,4.226,'DarkSteel'),(24.695,.23,4.516,4.231,'Char'),
        (10.794,.442,4.493,4.073,'Gunmetal')]:
        b.cyl(x,0,.11,length,r,bore,m,16 if x<28 else 32,bevel=.087,segs=2)
    for s in (-1,1):
        b.prism_xz([(9.407,-2.238),(23.644,-2.238),(23.644,-1.58),(22.96,-.912),
                    (12.865,-.912),(11.643,-.119),(9.407,-.119)],4.031*s,4.449*s,'Coal',.114,2)
        b.prism_xz([(8.953,.741),(23.578,.741),(24.265,1.405),(24.265,1.761),
                    (9.691,1.761)],4.*s,4.492*s,'Satin',.106,2)
        for x in (10.34,12.62,22.872):
            fastener(b,x,4.472*s,1.202,.247)


def shield(b):
    # The painted guard wraps the journal but leaves a broad side window.
    b.box(2.493,0,.11,3.655,8.433,8.537,'Petrol',.672,3)
    b.box(12.102,0,4.174,23.279,4.946,1.588,'Petrol',.28,3)
    b.box(13.016,0,-4.31,24.667,4.677,1.343,'Petrol',.236,3)
    for s in (-1,1):
        b.box(2.451,4.104*s,.091,3.527,1.588,6.887,'Petrol',.248,3)
        b.prism_xz([(.687,2.47),(10.432,2.47),(12.684,3.504),(21.615,3.504),(23.57,4.956),
                    (12.484,4.956),(10.017,5.387),(.687,5.387)],1.987*s,4.785*s,'Petrol',.143,2)
        b.prism_xz([(.688,-2.26),(11.288,-2.26),(13.348,-3.419),(17.953,-3.419),
                    (19.377,-2.59),(25.823,-2.59),(24.592,-4.773),(13.259,-4.773),
                    (10.667,-5.51),(.688,-5.51)],1.825*s,4.773*s,'Petrol',.158,2)
        b.box(7.481,4.298*s,.103,7.399,.76,5.644,'Petrol',.21,2)
        for x in (4.41,6.479):
            b.prism_xz([(x,-2.009),(x+1.344,-2.009),(x+3.464,2.231),(x+2.12,2.231)],
                       4.619*s,4.774*s,'Chalk',.049,2)
        for x,z in [(1.379,4.421),(10.071,4.12),(20.506,4.217),(1.684,-4.298),
                    (11.437,-3.806),(20.157,-3.692)]:
            fastener(b,x,(4.764 if z>0 else 4.751)*s,z,.303)
    for x in (3.745,15.589):
        b.box(x,0,5.169,3.109,4.456,1.336,'DarkSteel',.324,3)
        b.box(x,0,5.666,2.382,3.588,.815,'Coal',.154,2)
    b.prism_xz([(2.312,5.673),(4.894,8.887),(14.376,8.887),(16.995,5.673),
                (15.368,5.673),(13.609,7.699),(5.473,7.699),(3.966,5.673)],
               -1.31,1.31,'Yellow',.191,3)
    for s in (-1,1):
        for x in (5.501,13.814):
            fastener(b,x,s*1.311,8.292,.27)


def tail(b):
    for x,length,r,m,n in [(-10.472,7.667,4.127,'Char',12),(-14.385,1.261,4.385,'Gunmetal',8),
                             (-15.317,1.151,3.954,'Coal',8),(-15.94,.766,3.188,'Char',12),
                             (-16.328,.419,2.865,'Black',24),(-16.514,.306,2.58,'Gunmetal',24),
                             (-16.627,.154,2.241,'Coal',24),(-6.621,.62,4.254,'DarkSteel',20)]:
        b.cyl(x,0,.11,length,r,0,m,n,bevel=min(.091,length*.37),segs=2,phase=tau/(2*n))
    for i in range(8):
        a=tau*i/8
        b.cyl(-16.537,2.997*cos(a),.11+2.997*sin(a),.217,.184,0,'Satin',10,bevel=.04)
    for s in (-1,1):
        b.box(-10.387,3.866*s,.041,6.889,.666,3.197,'Facet',.267,3)
        b.box(-10.201,4.179*s,.093,4.879,.36,1.428,'Coal',.15,3)
        b.box(-10.201,4.335*s,.109,3.774,.217,.861,'Black',.095,2)
        b.box(-10.201,4.466*s,.109,2.813,.219,.336,'Amber',.086,2)
    b.prism_xz([(-14.677,3.219),(-14.31,6.82),(-13.425,7.545),(-10.849,7.545),
                (-9.753,4.416),(-7.784,4.104),(-7.784,3.461)],
               -1.927,1.927,'DarkSteel',.244,3)
    b.box(-14.499,0,5.678,.743,3.509,3.279,'Char',.19,3)
    b.box(-14.9,0,5.711,.194,2.873,2.829,'Black',.083,2)
    # A live outline echoes the Soldier's personal barrier.
    for y1,z1,y2,z2 in [(-.942,6.578,.942,6.578),(-.942,6.578,-.942,5.513),
                         (.942,6.578,.942,5.513),(-.942,5.513,0,4.614),(.942,5.513,0,4.614)]:
        b.box(-15.042,(y1+y2)/2,(z1+z2)/2,.179,((y2-y1)**2+(z2-z1)**2)**.5+.139,
              .224,'Ion',.069,2,(atan2(z2-z1,y2-y1),0,0))
    for s in (-1,1):
        fastener(b,-12.547,1.901*s,5.351,.358)


def collar(a):
    a.cyl(-1.796,0,.11,3.677,4.899,4.053,'Satin',24,bevel=.131,segs=2)
    for x in (-3.454,-.126):
        a.cyl(x,0,.11,.412,5.064,4.59,'Collar',24,bevel=.082,segs=2)
    for i in range(12):
        angle=tau*i/12
        for r,w,h,m in ((4.92,2.945,2.383,'Collar'),(5.006,2.626,1.945,'Facet')):
            a.box(-1.802,r*cos(angle),.11+r*sin(angle),w,.234,h,m,.096,2,(angle,0,0))


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    underframe(b)
    tube(b)
    shield(b)
    tail(b)
    collar(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),SUFFIXES)]


def camera_basis(alternate=True):
    pitch,yaw,roll=(2.,-21.,-8.) if alternate else (2.,-6.5,-10.)
    turn=Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((58.,-19.7,-13.4)) if alternate else Vector((55.,-16.7,-12.55))
    inverse=turn.transposed()
    return inverse@(-mount)/(.945 if alternate else 1.),inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('Anchor studio')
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
            ('side',(8,145,-4),(8,0,-4),0,58),
            ('pickup',(-40,53,18),(8,0,-4.),40,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,57),
            ('rear',(-79,0,-1),(0,0,-1),0,57),
            ('opposite',(8,-140,-4),(8,0,-4),0,58),
            ('glance',(-48,41,16),(8,0,-3),38,None),
            ('detail',(-17,31,14),(0,0,1.),39,None),
            ('pulse',(-17,31,14),(0,0,1.),39,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = sleeve_pose(1. if active else 0.)
        level.default_value = 5.1 if active else 2.4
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
    assert abs(max(v.x for v in pts)-32.63)<.001
    lip=studio.bounds([v for v in pts if v.x>32.629])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(32.63,0.,.11)[i])<.01
    for x,z in ((4,-9.5),(20.,-8.),(21.,-7.)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    assert body.ray_cast(Vector((35,0,.11)),Vector((-1,0,0)))[0].x < 22.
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'AnchorBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'AnchorStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'AnchorSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'AnchorBaked.blend'),compress=True)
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
    print('Anchor complete',flush=True)


if __name__=='__main__':
    main()
