"""Build Flamethrower r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Flamethrower158'
STUDY = '--study' in sys.argv
ION=(1.,.17144,.01938)
BLAST=(.126,.807,1.)
GLOW='ff7326'
SOCKETS=dict(grip_r=(2,0,-9.5),grip_l=(19,0,-7),muzzle=(51,0,0))
SUFFIXES=('','_Action')


def palette():
    forge.MAT_DEFS.update({
        'Vermilion': ((.724,.221,.079),.232,.296,.484,(.893,.363,.142),3.37,(2,3,1),(0,0,0),0,.056,'paint'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Chalk': ((.904,.809,.647),.219,.336,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Bronze': ((.77,.583,.349),.715,.297,.42,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Chalk','Char','Coal','Satin','Vermilion','Collar'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats


def sleeve_pose(t):
    return Matrix.Translation((-1.8*t,0,0))


def underframe(b):
    # Rear grip, guard and fingers share the same mount. Tie the front
    # of the little guard to the forward bridge.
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
    b.v[n:]=[(x+1.,y,z-2.) for x,y,z in b.v[n:]]

    n=len(b.v)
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
    b.v[n:]=[(x,y,z+1.) for x,y,z in b.v[n:]]
    b.box(12.679,0,-4.57,2.67,3.541,2.28,'Char',.302,2)
    for s in (-1,1):
        b.box(4.853,s*1.259,-14.447,8.924,.27,.543,'Satin',.092,2)
        b.box(.206,s*1.201,-14.432,4.8,.42,.664,'Bronze',.142,2)


def crown(b):
    # Eight scallops shaped into the exterior black ceramic. Continuous
    # ridges run right through the rolled nose, around the recessed center.
    n=len(b.v)
    b.cyl(47.27,0,0,7.46,6.619,2.65,'Facet',80,bevel=.443,segs=3)
    for i,(x,y,z) in enumerate(b.v[n:],n):
        r=(y*y+z*z)**.5
        if r>4.:
            a=atan2(z,y)
            scallop=(.5+.5*cos(8.*a))**1.54
            r2=r-(1.107*scallop+.291*(abs(x-47.27)/3.73)**2)
            b.v[i]=(x,y*r2/r,z*r2/r)
    for x,w,r,ri,m in [
        (46.477,8.293,3.418,2.21,'Coal'),(46.815,6.832,2.397,1.878,'Black'),
        (46.948,6.29,1.982,1.643,'DarkSteel'),(48.413,2.432,1.72,1.45,'Bronze'),
        (44.072,1.002,2.243,0,'Black'),(42.691,3.166,5.287,3.418,'BlackRubber'),
        (41.592,2.117,6.187,4.372,'Bronze'),(42.252,.442,6.342,5.519,'Satin'),
        (39.894,1.983,5.385,4.206,'Coal'),(36.156,9.331,4.947,3.38,'Char'),
        (27.53,29.761,4.048,0,'Gunmetal')]:
        b.cyl(x,0,0,w,r,ri,m,32,bevel=.107,segs=2)
    for i in range(12):
        a=tau*i/12
        b.box(41.149,6.135*cos(a),6.135*sin(a),.574,.235,1.24,'DarkSteel',.085,2,(a,0,0))


def core(b):
    b.prism_xz([(-5.447,1.147),(-4.234,-1.983),(5.861,-1.983),(8.03,-4.053),
                (13.461,-4.053),(14.681,-2.779),(33.296,-2.779),(33.296,3.668),
                (30.119,5.54),(15.161,5.54),(12.01,6.725),(5.941,6.725),
                (2.63,4.126),(-4.634,3.141)],-2.168,2.168,'Coal',.444,3)
    b.box(22.18,0,3.991,24.7,5.84,1.891,'Char',.447,3)
    b.box(20.31,0,4.894,24.27,3.7,1.514,'Gunmetal',.294,3)
    b.box(8.916,0,1.047,9.495,6.552,7.421,'Char',.481,3)
    b.box(8.692,0,5.177,9.161,6.779,2.592,'Coal',.562,3)
    b.box(6.41,0,6.502,2.919,5.893,.985,'Bronze',.303,3)
    b.box(8.848,0,6.57,1.292,4.328,.538,'Facet',.141,2)
    b.prism_xz([(-6.672,2.556),(-5.171,-1.732),(-3.903,-1.732),
                (-3.903,3.466),(-6.332,3.466)],-1.991,1.991,'Bronze',.293,3)
    b.box(-6.073,0,1.357,1.237,3.496,3.843,'Char',.261,3,(0,-.248,0))
    b.box(-.32,0,3.082,10.194,3.461,1.693,'Gunmetal',.314,3,(0,-.191,0))
    for s in (-1,1):
        b.prism_xz([(13.27,-1.52),(13.27,.445),(29.41,.445),(31.633,-1.138),
                    (31.633,-2.487),(26.719,-2.487),(25.768,-1.52)],1.916*s,2.757*s,'Coal',.163,2)
        # A stationary strip of light enamel at the thumb, separate from
        # the upper shield. Never put the support on an animated panel.
        b.box(20.634,s*3.437,-1.468,11.524,1.386,2.963,'Chalk',.192,3)
        b.box(15.791,s*4.083,-1.463,1.371,.201,1.284,'Bronze',.08,2)
        b.prism_xz([(31.573,3.252),(31.573,-4.249),(33.194,-6.053),(37.654,-6.053),
                    (40.517,-3.614),(40.517,3.122),(38.016,5.113),(36.747,5.113),
                    (35.943,3.252)],2.602*s,5.155*s,'Chalk',.356,3)
        b.prism_xz([(31.791,1.339),(31.791,.013),(37.317,-1.136),(39.75,-3.804),
                    (39.75,-.532)],5.051*s,5.245*s,'Vermilion',.071,2)
        for x,z in ((33.694,-4.819),(37.551,-4.819),(39.236,2.534)):
            fastener(b,x,5.151*s,z,.327)
        b.prism_xz([(26.131,-2.192),(26.131,-3.996),(28.421,-5.147),(32.491,-5.147),
                    (34.456,-2.192)],1.704*s,3.28*s,'Facet',.273,2)


def display(b):
    # Independent emissive islands. Both sit inside the same rigid,
    # rearward-canted glass window. The fire cell always faces the wrist.
    start=len(b.v)
    b.box(7.3,3.41,1.233,8.966,1.64,7.592,'Char',.468,3)
    b.box(7.3,4.069,2.235,8.542,1.134,5.285,'Bronze',.327,3)
    b.box(7.3,4.534,2.235,8.182,.681,4.979,'Coal',.303,3)
    b.box(7.3,4.904,2.235,7.692,.435,4.446,'Black',.176,2)
    b.box(7.312,5.062,2.212,.151,.194,3.623,'Facet',.048,1)
    # Angular flame with two points and a shallow notch.
    b.prism_xz([(5.256,.492),(4.268,1.003),(3.935,1.888),(4.601,2.975),
                (4.831,2.29),(5.532,3.193),(5.272,4.01),(6.58,2.738),
                (6.669,1.777),(6.213,.889),(5.846,.661),(5.992,1.681),
                (5.535,2.19),(5.061,1.545)],5.062,5.235,'Ion',.041,1)
    for x,w,z in ((9.053,2.21,3.024),(9.102,3.111,2.135),(9.465,2.437,1.294)):
        b.box(x,5.166,z,w,.199,.351,'Ion',.074,2)
    for x,z,spin in ((8.011,3.259,-.479),(10.613,1.04,-.584)):
        b.box(x,5.146,z,.369,.191,.832,'Ion',.073,2,(0,spin,0))
    for i in (0,1):
        b.box(6.003+i*2.791,4.266,-1.488,2.314,.554,1.618,'Bronze',.203,3)
        b.box(6.004+i*2.791,4.492,-1.488,1.837,.231,1.161,'Satin',.096,2)
    center=Vector((7.3,3.7,1.45))
    spin=Matrix.Rotation(.262,3,'Z')@Matrix.Rotation(.189,3,'X')
    b.v[start:]=[tuple(center+spin@(Vector(p)-center)) for p in b.v[start:]]


def jacket(a):
    a.box(22.839,0,7.17,15.293,7.88,1.553,'Coal',.486,3)
    a.box(22.159,0,7.862,13.971,4.89,.935,'Char',.285,3)
    for i in range(3):
        a.box(21.222+i*1.299,0,8.295,.813,4.187,.24,'Black',.095,2,(0,0,.297))
    for s in (-1,1):
        a.prism_xz([(14.211,5.124),(14.211,6.71),(16.368,7.327),(29.273,7.327),
                    (31.25,5.696),(31.25,3.428),(28.29,2.566),(15.387,2.566)],
                   3.67*s,4.349*s,'Coal',.26,3)
        a.prism_xz([(14.012,4.372),(14.012,2.222),(15.237,.216),(21.612,.216),(22.89,.862),(29.221,.862),
                    (31.245,1.182),(31.245,4.372)],4.248*s,5.153*s,'Chalk',.244,3)
        a.prism_xz([(15.057,3.701),(15.636,3.302),(30.966,1.544),
                    (30.966,2.641)],5.061*s,5.246*s,'Vermilion',.059,2)
        for i in range(3):
            a.box(17.45+1.282*i,5.108*s,1.692,.621,.251,2.074,'Black',.105,2,(0,.521,0))
        a.prism_xz([(13.916,4.717),(13.916,1.926),(14.939,.327),(15.803,.327),
                    (15.803,4.717)],4.168*s,5.515*s,'Bronze',.226,3)
        fastener(a,14.799,s*5.464,3.835,.306)
        for i in range(3):
            a.box(20.359+i*1.321,4.349*s,5.67,.738,.221,2.132,'Black',.092,2,(0,.664,0))
        a.box(29.671,3.808*s,6.408,1.525,1.214,2.245,'Bronze',.246,3,(0,.666,0))


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    underframe(b)
    crown(b)
    core(b)
    display(b)
    jacket(a)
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
    sc.world = bpy.data.worlds.new('Flamethrower studio')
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
        if 'IonBlast' in bpy.data.materials:
            alt=next(n for n in bpy.data.materials['IonBlast'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
            alt.inputs['Emission Strength'].default_value=3.8 if active else .014
        level.default_value=.014 if active else 2.1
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
            expected = ['Chassis_'+NAME]+(['Ion','IonBlast'] if obj==objs[0] else [])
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
    assert abs(max(v.x for v in pts)-51.)<.001
    lip=studio.bounds([v for v in pts if v.x>50.999])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(51.,0.,0.)[i])<.01
    for x,z in ((2,-9.5),(19.,-7.),(21.,-7.)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    assert body.ray_cast(Vector((53,0,0.)),Vector((-1,0,0)))[0].x < 45.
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'FlamethrowerBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'FlamethrowerStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'FlamethrowerSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    mesh=objs[0].data
    blast=mesh.materials['Ion'].copy()
    blast.name='IonBlast'
    shader=next(n for n in blast.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    shader.inputs['Base Color'].default_value=(*(.055*v for v in BLAST),1.)
    shader.inputs['Emission Color'].default_value=(*BLAST,1.)
    shader.inputs['Emission Strength'].default_value=.014
    mesh.materials.append(blast)
    for poly in mesh.polygons:
        if poly.material_index==1 and poly.center.x>6.94:
            poly.material_index=2
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'FlamethrowerBaked.blend'),compress=True)
    if "--fast" not in sys.argv:render(objs,folder)
    result = audit()
    rig = dict(id=NAME,**SOCKETS,ion=ION,blast_ion=BLAST)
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
    print('Flamethrower complete',flush=True)


if __name__=='__main__':
    main()
