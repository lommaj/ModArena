"""Build ImpactHammer r01 in background Blender with MA_ATELIER set outside Content.
Options --study (fit/lighting), --review (existing bake), --audit (existing FBX).
"""
import json
import os
from math import radians, tan, sin, cos, tau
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
NAME = 'ImpactHammer158'
STUDY = '--study' in sys.argv
ION = (1., .28315, .0185)
GLOW = 'ff9125'
SOCKETS = dict(grip_r=(2,0,-9),grip_l=(18,0,-6.5),muzzle=(42,0,0))
SUPPORT = (19.6,.77,-10.15)  # Blender Y is opposite Unreal Y.
STROKE = 7.8


def palette():
    forge.MAT_DEFS.update({
        'Bronze': ((.473,.288,.192),.69,.21,.37,(.68,.49,.34),2.6,(2,4,2),(0,0,0),0,.055,'metal'),
        'Burnt': ((.307,.18,.146),.66,.19,.42,(.65,.44,.31),2.52,(1,3,2),(0,0,0),0,.051,'cast'),
        'Taxi': ((1.,.726,.079),.24,.19,.38,(.71,.57,.46),2.27,(1,3,2),(0,0,0),0,.042,'paint'),
        'Gold': ((1.,.78,.195),.62,.17,.34,(.77,.62,.49),2.4,(1,3,2),(0,0,0),0,.047,'metal'),
        'Steel': ((.65,.652,.653),.88,.15,.32,(.72,.73,.765),1.5,(1,11,4),(0,0,0),0,.038,'metal'),
        'Chrome': ((.774,.79,.837),.86,.12,.235,(.812,.836,.86),1.32,(1,14,4),(0,0,0),0,.02,'metal'),
        'Char': ((.211,.218,.245),.66,.26,.43,(.48,.45,.46),2.9,(1,7,3),(0,0,0),0,.071,'cast'),
        'Black': ((.077,.071,.087),.14,.46,.58,(.136,.134,.125),5,(1,2,4),(0,0,0),0,.058,'grip'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    for name in ('Taxi','Gold','Bronze','Burnt','Steel','Char'):
        studio.scuff(mats[name],(.62,.59,.53) if name=='Taxi' else (.59,.53,.48))
    return mats


def striker(a):
    # The impact plate, stamped diamond and rod move as one solid object.
    a.cyl(28.29,0,0,17.98,2.34,0,'Chrome',n=48,bevel=.154,segs=2)
    for x in (27.64,28.12):
        a.cyl(x,0,0,.17,2.365,2.21,'Burnt',n=48,bevel=.037)
    a.cyl(36.58,0,0,1.37,2.73,0,'Char',n=48,bevel=.131,segs=2,r_outer2=3.45)
    a.cyl(36.54,0,0,.416,3.17,2.48,'Steel',n=48,bevel=.076)
    a.cyl(37.31,0,0,1.175,3.42,0,'Burnt',n=48,bevel=.137,segs=2,r_outer2=5.63)
    a.cyl(38.34,0,0,1.77,7.94,0,'Char',n=56,bevel=.39,segs=3,r_outer2=8.55)
    a.cyl(37.69,0,0,.593,6.9,5.93,'Black',n=56,bevel=.12,segs=2)
    # Worn bright rim enclosing a recess, with no through bore.
    a.cyl(39.88,0,0,3.17,8.61,7.47,'Steel',n=56,bevel=.25,segs=3,r_outer2=8.36)
    a.cyl(40.27,0,0,3.02,7.715,0,'BlackRubber',n=56,bevel=.33,segs=3)
    a.cyl(41.732,0,0,.332,7.03,0,'Black',n=56,bevel=.096,segs=2)
    a.cyl(41.861,0,0,.278,3.05,2.033,'Gold',n=4,bevel=.064)
    a.cyl(38.62,0,0,.38,8.64,8.29,'Burnt',n=56,bevel=.066)


def casting(b):
    # Project the front pad's rod back into a genuine open slideway.
    # All interlocking housing walls lie outside the moving envelope.
    b.cyl(16.87,0,0,16.64,3.796,2.55,'Burnt',n=48,bevel=.192,segs=2)
    b.cyl(23.84,0,0,1.86,4.19,3.46,'Bronze',n=48,bevel=.21,segs=3)
    b.cyl(25.046,0,0,.865,3.755,2.51,'Steel',n=48,bevel=.127,segs=2)
    b.cyl(25.69,0,0,.68,3.49,2.54,'Black',n=48,bevel=.12,segs=2)
    b.cyl(25.39,0,0,.265,3.809,3.49,'Gold',n=48,bevel=.06)
    b.box(11.72,0,-3.63,21.985,7.28,1.755,'Burnt',.41,3)
    b.prism_xz([(-2.,2.82),(1.,5.39),(20.77,5.39),(23.35,3.56),
                (22.8,2.78)],-3.35,3.35,'Bronze',.34,3)
    b.box(11.17,0,5.35,17.235,5.996,.65,'Taxi',.27,3)
    b.box(11.17,0,5.645,12.64,2.17,.314,'Char',.135,2)
    for j in range(5):
        b.box(9.05+j*1.086,0,5.818,.497,1.782,.119,'BlackRubber',.052,2)
    # Tapered rear casting and a recessed amber annulus.
    b.cyl(3.83,0,0,9.98,4.56,0,'Char',n=32,bevel=.5,segs=3)
    b.cyl(-2.2,0,0,5.95,2.845,0,'Char',n=32,bevel=.28,segs=3,r_outer2=4.877)
    b.cyl(-4.64,0,0,1.715,2.767,0,'Burnt',n=36,bevel=.26,segs=3)
    b.cyl(-5.51,0,0,.633,2.25,0,'Black',n=40,bevel=.165,segs=2)
    b.cyl(-5.79,0,0,.27,1.687,1.218,'Ion',n=40,bevel=.066,segs=2)
    b.cyl(-5.698,0,0,.336,.983,0,'Char',n=32,bevel=.13,segs=2)
    # A single raised black lightning mark on each broad enamel panel.
    for s in (-1,1):
        b.prism_xz([(-.97,2.45),(1.82,4.94),(21.33,4.94),(23.347,2.44),
                    (23.347,-3.1),(20.156,-4.79),(15.3,-4.79),(13.74,-3.87),
                    (2.9,-3.87),(-.28,-2.88)],2.85*s,4.166*s,'Bronze',.39,3)
        b.prism_xz([(.075,2.15),(2.01,4.995),(20.351,4.995),(22.72,3.65),
                    (19.18,-.585),(14.36,-.585),(12.94,.518),(2.63,.518)],
                   3.67*s,4.537*s,'Char',.26,3)
        b.prism_xz([(.502,2.2),(2.273,4.79),(20.23,4.79),(22.31,3.52),
                    (19.04,-.317),(14.44,-.317),(12.98,.754),(2.74,.754)],
                   4.214*s,4.775*s,'Taxi',.183,3)
        b.prism_xz([(2.34,3.14),(10.75,1.823),(9.73,4.195),(18.87,1.19),
                    (11.99,2.298),(12.96,.821)],4.668*s,4.831*s,'Black',0,1)
        b.prism_xz([(1.547,-2.338),(3.57,-.325),(12.33,-.325),
                    (14.6,-2.2),(21.1,-2.2),(19.32,-3.783),(15.97,-3.783),
                    (13.34,-2.848),(2.189,-2.848)],3.86*s,4.427*s,'Burnt',.193,3)
        for x,z in [(3.31,-1.929),(18.33,-2.91)]:
            fastener(b,x,4.424*s,z,.418)
        for x,z in [(3.44,4.),(19.41,4.),(18.201,.483)]:
            fastener(b,x,4.738*s,z,.275)


def handles(b):
    # Separate fixed grips. The short front post seats the raised support
    # palm. The raked rubber rear grip keeps the full thumb ledge.
    b.cyl(18.,0,-4.877,1.467,3.059,0,'Bronze',n=24,axis='Z',bevel=.24,segs=3,r_outer2=3.465)
    b.cyl(18.,0,-9.559,8.711,1.943,0,'Char',n=20,axis='Z',bevel=.194,segs=2)
    for i in range(5):
        b.cyl(18.,0,-6.167-i*1.51,1.47,2.17,0,'BlackRubber',n=20,axis='Z',bevel=.146,segs=2)
    b.cyl(18.,0,-13.72,.78,2.23,0,'Bronze',n=20,axis='Z',bevel=.183,segs=2)
    b.cyl(18.,0,-14.07,.144,1.58,1.32,'Steel',n=20,axis='Z',bevel=.046)
    b.prism_xz([(-5.08,-2.134),(4.44,-3.132),(6.31,-4.654),(4.812,-5.12),
                (-3.62,-5.12),(-5.08,-3.05)],-3.037,3.037,'Burnt',.321,3)
    b.box(-2.154,0,-5.024,4.518,8.889,.869,'BlackRubber',.245,3)
    b.prism_xz([(1.61,-3.77),(5.94,-3.77),(4.18,-9.66),(2.99,-14.66),
                (-1.25,-14.66),(-.21,-9.)],-1.78,1.78,'Char',.42,3)
    for i in range(5):
        h=-5.87-1.745*i
        b.box(2+(h+9.)*.265,0,h,4.55,4.01,1.86,'BlackRubber',.32,3,(0,.261,0))
    b.box(.63,0,-14.6,4.77,4.12,.9,'Bronze',.213,3,(0,.113,0))
    for s in (-1,1):
        b.prism_xz([(.745,-5.148),(3.37,-5.148),(1.69,-11.86),(-.66,-11.86)],
                   1.533*s,2.024*s,'Black',.187,2)
        b.prism_xz([(.017,-3.389),(6.679,-3.389),(5.261,-5.401),(.018,-5.401)],
                   1.68*s,2.39*s,'Bronze',.243,3)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    casting(b)
    handles(b)
    striker(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def camera_basis(alternate=True):
    # Stable Circuit framing compared to the PT24 position.
    pitch,yaw,roll = (-1.4,-18.,-2.) if alternate else (.2,2.5,-11.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((58.8,-24.4,-13.6)) if alternate else Vector((56.5,-21.2,-11.5))
    inverse=turn.transposed()
    return inverse@(-mount)/.96,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('ImpactHammer studio')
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
            ('side',(18,145,-5),(18,0,-5),0,58),
            ('pickup',(-29,69,21),(16,0,-5.8),42,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,49),
            ('rear',(-79,0,-6),(0,0,-3.3),0,49),
            ('opposite',(18,-140,-5),(18,0,-5),0,58),
            ('glance',(-54,29,13),(9,0,-1),40,None),
            ('detail',(3,49,21),(24,0,-1),50,None),
            ('pulse',(3,49,21),(24,0,-1),50,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = Matrix.Translation((-STROKE if active else 0.,0,0))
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
    for i in range(157):
        pts=[p-Vector((i*STROKE/156,0,0)) for p in action[0]]
        moving=BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        hits=fixed.overlap(moving)
        if hits:
            bf,af=hits[0]
            raise AssertionError(('Piston collision',i,body[0][body[1][bf][0]],pts[action[1][af][0]]))
        if i%4==0:
            gap=min(gap,min(fixed.find_nearest(v)[-1] for v in pts))
    assert gap>.065, ('piston spacing',gap)
    front = max(v.x for v in action[0])
    lip = [v for v in action[0] if v.x>=front-.01]
    low,high = studio.bounds(lip)
    assert all(abs((low[i]+high[i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    assert max(v.x for v in body[0]) < front-STROKE
    for i in range(32):
        axis = Vector((44,2.39*cos(i*tau/32),2.39*sin(i*tau/32)))
        stop=fixed.ray_cast(axis,Vector((-1,0,0)))[0]
        assert stop and stop.x<11., ('blocked rod recess',stop)
    grips = {}
    for key, point in [('rear',SOCKETS['grip_r']), ('world',SOCKETS['grip_l']), ('local',SUPPORT)]:
        hits = []
        for ray_axis in ((0,1,0),(0,-1,0)):
            direction = Vector(ray_axis)
            hit = fixed.ray_cast(Vector(point)-direction*7,direction,10)[0]
            assert hit is not None, key
            hits.append(list(hit))
            print(key,hit,flush=True)
            seat_x = SOCKETS['grip_r' if key=='rear' else 'grip_l'][0]
            assert 1.90 < Vector((hit.x-seat_x,hit.y)).length < 2.49, (key,hit)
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
    assert uv.max(axis=0)[1]<624, uv.max(axis=0)
    muzzle=project(Vector(SOCKETS['muzzle']))
    print('play',muzzle,'ring',uv.min(axis=0),uv.max(axis=0),'gap',gap,flush=True)
    return dict(meshes=report,stroke_cm=STROKE,samples=157,
                min_sampled_gap_cm=gap,contacts=grips,lip=[low,high],tip720=muzzle,
                ring720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'ImpactHammerBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ImpactHammerStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ImpactHammerSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ImpactHammerBaked.blend'),compress=True)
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
    print('ImpactHammer complete',flush=True)


if __name__=='__main__':
    main()
