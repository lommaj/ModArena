"""Build RailPistol r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'RailPistol158'
STUDY = '--study' in sys.argv
ION=(.06125,.84687,1.)
GLOW='46edff'
SOCKETS=dict(grip_r=(0,0,-6.5),grip_l=(4,-1.5,-7.5),muzzle=(27,0,1.2))
SUFFIXES=('','_Action')


def palette():
    # Share the stippled rubber grip material with the studio's fitted glove.
    import Deagle158
    forge.MAT_DEFS.update({
        'Lacquer': ((.555,.136,.095),.325,.277,.412,(.851,.371,.232),3.9,(3,3,3),(0,0,0),0,.061,'paint'),
        'Char': ((.222,.245,.269),.41,.276,.432,(.46,.46,.488),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coil': ((.837,.459,.228),.772,.154,.325,(.991,.645,.391),4.127,(4,1,1),(0,0,0),0,.048,'metal'),
        'Amber': ((1.,.645,.153),.21,.154,.225,(1.,.814,.316),2.714,(1,2,2),(1.,.346,.021),2.174,.018,'glass'),
        'Gold': ((.976,.667,.234),.303,.221,.424,(.981,.809,.375),4.,(2,1,5),(0,0,0),0,.043,'paint'),
    })
    prior=Deagle158.GLOW
    try:
        Deagle158.GLOW=GLOW
        mats=Deagle158.palette()
    finally:
        Deagle158.GLOW=prior
    studio.scuff(mats['Lacquer'],(.696,.667,.618))
    return mats


def stroke(t):
    return Matrix.Translation((-2.4*t,0,0))


def frame(b):
    from Deagle158 import grip
    grip(b,forge.GeoBuilder())
    # A fixed lower heel closes the grip. This class never drops a magazine.
    b.box(-1.591,0,-8.979,2.92,2.838,7.047,'Black',.214,3,(0,.264,0))
    b.box(-1.966,0,-12.217,5.061,3.672,.785,'Facet',.201,3)
    b.box(-1.997,0,-12.622,5.153,3.724,.565,'Black',.148,2)
    b.box(-2.012,0,-12.895,3.447,2.443,.271,'Facet',.096,2)
    b.prism_xz([(-4.46,.593),(9.148,.593),(9.148,-1.56),(7.39,-1.56),(6.59,-.48),
                (2.624,-.43),(1.542,-3.915),(-1.737,-3.94),(-3.242,-1.938),(-4.348,-1.152)],
               -1.711,1.711,'Facet',.17,3)
    b.prism_xz([(1.866,-3.731),(6.037,-3.731),(7.132,-2.62),(7.132,.029),
                (6.421,.029),(6.421,-2.327),(5.735,-3.086),(1.937,-3.086)],
               -.872,.872,'Black',.129,2)
    b.prism_xz([(3.779,.178),(4.941,.271),(4.926,-.632),(4.491,-1.818),(3.578,-2.296),
                (4.035,-1.126)],-.398,.398,'Collar',.107,2)
    b.prism_xz([(-5.125,-1.027),(-4.312,-1.413),(-3.78,-1.831),(-3.24,-1.201),
                (-3.533,.712),(-5.159,.712)],-1.515,1.515,'Black',.184,3)
    # Amber locker sits in front of the stationary thumb.
    for s in (-1,1):
        b.box(1.587,s*1.776,-.749,1.633,.671,1.684,'Black',.189,3)
        b.box(1.587,s*2.101,-.719,1.34,.475,1.437,'Brass',.179,3)
        b.box(1.587,s*2.315,-.692,.878,.225,1.117,'Amber',.109,2)
        b.box(1.587,s*2.397,-.692,.288,.104,.933,'Gold',.043)
        b.cyl(-2.816,s*1.941,-10.836,.185,.329,0.,'Collar',18,'Y',.038,2)
        b.cyl(-2.816,s*2.005,-10.836,.093,.154,0.,'Black',6,'Y',.024,1)


def housing(b):
    b.prism_xz([(-5.912,1.446),(-4.289,.021),(7.126,-.088),(9.199,-1.596),
                (9.199,4.67),(.956,4.67),(-4.924,2.97)],-1.847,1.847,'Char',.276,3)
    b.box(-5.222,0,2.098,1.649,4.12,2.289,'Black',.377,3)
    b.box(-5.987,0,2.047,.542,3.311,1.994,'Collar',.161,3)
    b.box(-6.227,0,2.075,.328,2.766,1.751,'Black',.133,2)
    for i in range(3):
        b.box(-6.387,0,1.63+.425*i,.176,2.198,.235,'Facet',.071,2)
    b.prism_xz([(-5.721,1.186),(-5.721,3.014),(-1.737,5.143),(8.014,5.143),
                (8.014,3.341),(6.813,2.559),(-3.811,2.559),(-4.619,1.186)],
               -2.088,2.088,'Lacquer',.234,3)
    for s in (-1,1):
        plate=[(-5.264,1.237),(-5.264,3.017),(-1.536,5.017),(7.771,5.017),
               (7.771,3.413),(6.423,2.222),(-3.326,2.222),(-4.32,1.237)]
        b.prism_xz(plate,1.803*s,2.43*s,'Lacquer',.157,3)
        for x,z in [(-4.64,1.921),(6.779,3.226),(-1.816,4.269)]:
            fastener(b,x,2.432*s,z,.223)
        for i in range(3):
            x=.52+1.13*i
            b.box(x,2.419*s,3.748,.52,.128,1.661,'Char',.043,2,(0,.576,0))
            b.box(x,2.474*s,3.748,.352,.057,1.481,'Black',.021,2,(0,.576,0))
        # The cyan insert alone receives live signals.
        b.box(1.848,1.926*s,1.093,6.143,.553,1.731,'Black',.249,3)
        b.cyl(1.88,2.017*s,1.105,3.727,.493,0,'Ion',20,bevel=.084,segs=2)
        for x in (-.348,4.057):
            b.cyl(x,2.002*s,1.106,.788,.665,0,'Facet',20,bevel=.099,segs=2)
            b.cyl(x,2.002*s,1.106,.349,.673,0,'Black',20,bevel=.1,segs=2)
        b.box(4.718,1.797*s,.024,4.652,.41,.32,'Collar',.12,2)
    for i in range(2):
        x=-4.299+1.267*i
        b.box(x,0,3.833+.664*i,.894,2.258,.182,'Char',.081,2,(0,-.49,0))
        b.box(x,0,3.913+.664*i,.692,1.951,.127,'Black',.055,2,(0,-.49,0))
    b.box(6.34,0,5.126,1.623,3.46,.373,'Lacquer',.119,3)


def carriage(b,a):
    # A sliding hollow shroud eclipses successive fixed turns. The channels
    # along its edges keep the motion readable in side and rear views.
    b.cyl(13.513,0,1.2,10.92,1.741,0,'Black',n=32,bevel=.069)
    for x,w,r,m in ((8.16,1.359,3.157,'Facet'),(8.721,.871,2.819,'Char'),
                    (9.25,.526,2.542,'Black'),(17.997,.331,2.657,'Black'),
                    (18.719,1.483,2.961,'Collar'),(19.39,.396,2.833,'Black')):
        b.cyl(x,0,1.2,w,r,0,m,n=24,bevel=.113,segs=2)
    for i in range(8):
        b.cyl(9.871+.824*i,0,1.2,.713,2.219,0,'Coil',n=32,bevel=.266,segs=4)
    for i in (-1,1):
        for x in (10.257,13.553):
            b.box(x,1.711*i,1.212,.113,.19,1.503,'Char',.046)
    # The spine bridges the motion envelope, keeping the center open.
    b.prism_xz([(6.846,4.064),(8.292,4.548),(17.775,4.548),(18.371,3.841),
                (19.112,3.841),(19.112,4.653),(18.203,5.484),(8.167,5.484)],
               -1.833,1.833,'Char',.136,2)
    b.box(12.947,0,5.443,8.193,1.946,.306,'Collar',.118,2)
    b.box(12.761,0,5.558,7.241,1.47,.215,'Black',.094,2)
    b.prism_xz([(6.793,-.255),(9.276,-2.213),(17.63,-2.213),(18.364,-1.31),
                (19.046,-1.31),(19.046,-2.319),(18.097,-3.09),(9.283,-3.09),(6.793,-1.721)],
               -1.581,1.581,'Facet',.122,2)
    for s in (-1,1):
        for i in range(4):
            b.box(12.365+.765*i,s*1.576,-2.636,.483,.094,.625,'Gold',.038,2,(0,.564,0))
        for x,z in ((9.095,-2.272),(17.731,-2.633),(8.326,4.856),(17.831,4.892)):
            fastener(b,x,s*(1.577 if z<0 else 1.834),z,.273)
    a.cyl(15.894,0,1.2,3.376,2.891,2.423,'Char',32,bevel=.105,segs=2)
    for x,w,r,m in ((14.381,.53,3.058,'Collar'),(17.481,.462,3.081,'Facet'),(16.962,.246,2.977,'Black')):
        a.cyl(x,0,1.2,w,r,2.641,m,32,bevel=.076,segs=2)
    for i in range(8):
        angle=tau*i/8
        for r,width,h,m in [(2.913,1.975,.696,'Facet'),(2.978,1.779,.555,'Black')]:
            a.box(15.824,r*cos(angle),1.2+r*sin(angle),width,.166,h,m,.078,2,(angle,0,0))


def jaws(b):
    # Two open jaws with faceted shoulders and a narrow central relief.
    # The tip reference lies between them, clear of both fixed castings.
    for v in (-1,1):
        def shape(xz,y1,y2,m,bevel=.096,segments=2):
            b.prism_xz([(x,1.2+v*z) for x,z in xz],y1,y2,m,bevel,segments)
        shape([(18.916,1.126),(25.21,1.126),(26.514,1.852),(25.273,2.649),
               (18.916,2.649)],-1.525,1.525,'Facet',.19,3)
        for s in (-1,1):
            shape([(19.38,1.069),(25.346,1.069),(27.,1.602),(27.,2.033),(25.421,2.893),
                   (19.38,2.893)],.422*s,1.886*s,'Satin',.149,2)
            shape([(19.421,1.281),(25.263,1.281),(25.979,1.819),(25.107,2.548),
                   (19.421,2.548)],1.723*s,1.969*s,'Black',.073)
            shape([(19.654,1.432),(24.843,1.432),(25.478,1.846),(24.751,2.382),
                   (19.654,2.382)],1.887*s,2.019*s,'Char',.047)
            if v==1:
                shape([(20.256,1.643),(20.964,1.946),(20.256,2.218)],
                      1.997*s,2.096*s,'Gold',.031,1)


def make_meshes():
    body,sleeve=[forge.GeoBuilder() for _ in SUFFIXES]
    mats=palette()
    frame(body)
    housing(body)
    carriage(body,sleeve)
    jaws(body)
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((body,sleeve),SUFFIXES)]


def camera_basis(alternate=True):
    pitch,yaw,roll=(4.75,-17.,-6.) if alternate else (2.,-6.5,-10.)
    turn=Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((55.75,-16.8,-13.53)) if alternate else Vector((55.,-16.7,-12.55))
    inverse=turn.transposed()
    return inverse@(-mount)/(1.08 if alternate else 1.),inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('RailPistol studio')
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
            ('side',(10,145,-3),(10,0,-3),0,40),
            ('pickup',(-18,37,11),(10,0,-3.7),40,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,40),
            ('rear',(-79,0,-1),(0,0,-1),0,40),
            ('opposite',(10,-140,-3),(10,0,-3),0,40),
            ('glance',(-32,32,14),(8,0,-3),38,None),
            ('detail',(-6,24,11),(10,0,1.8),38,None),
            ('pulse',(-6,24,11),(10,0,1.8),38,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = stroke(1. if active else 0.)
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
    assert abs(max(v.x for v in pts)-27.)<.001
    lip=studio.bounds([v for v in pts if v.x>26.999])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(27.,0.,1.2)[i])<.01
    for x,z in ((0,-6.5),(1.,1.2),(12.,1.2)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    assert body.ray_cast(Vector((28,0,1.2)),Vector((-1,0,0)))[0].x < 19.7
    gap=10.
    for j,(xyz,faces) in enumerate(pieces[1:]):
        for i in range(105):
            turn=stroke(i/104.)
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'RailPistolBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'RailPistolStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'RailPistolSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'RailPistolBaked.blend'),compress=True)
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
    print('RailPistol complete',flush=True)


if __name__=='__main__':
    main()
