"""Build Duet r01 in background Blender with MA_ATELIER set outside Content.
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
from SurfaceDetail158 import finish

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Duet158'
STUDY = '--study' in sys.argv
ION = (.13287,1.,.79130)
GLOW = '66ffe6'
SOCKETS = dict(grip_r=(0,0,-6.5),grip_l=(4,-1.5,-7.5),muzzle=(23.5,0,1.61))
STROKE = 3.


def rubbed_shoulders(mat):
    """Bind chips and scuffing to the top shoulders and rounded ends of each pod."""
    tree = mat.node_tree
    link = tree.links.new
    node = tree.nodes.new
    pos = next(n for n in tree.nodes if n.type=='TEX_COORD').outputs['Object']
    shader = next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
    def op(kind, a, b=None):
        n = node('ShaderNodeMath')
        n.operation = kind
        for i, source in enumerate((a,b)):
            if isinstance(source,float):
                n.inputs[i].default_value=source
            elif source is not None:
                link(source,n.inputs[i])
        return n.outputs[0]
    def ramp(a, start, end):
        n = node('ShaderNodeMapRange')
        n.inputs['From Min'].default_value=start
        n.inputs['From Max'].default_value=end
        link(a,n.inputs[0])
        return n.outputs[0]
    def coat(key, fac, color, blend='MIX'):
        socket = shader.inputs[key]
        result = forge.make_mix_rgba(tree.nodes,tree.links,fac,socket.links[0].from_socket,color,blend)
        link(result,socket)
    split = node('ShaderNodeSeparateXYZ')
    link(pos,split.inputs[0])
    x,y,z = split.outputs
    # Anisotropic abrasion along the length of the pistol housing.
    grain = node('ShaderNodeVectorMath')
    grain.operation='MULTIPLY'
    grain.inputs[1].default_value=(.74,1.46,1.72)
    link(pos,grain.inputs[0])
    noise = node('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value=2.8
    noise.inputs['Detail'].default_value=4.
    noise.inputs['Roughness'].default_value=.61
    link(grain.outputs[0],noise.inputs[0])
    dust = noise.outputs['Fac']
    crown = ramp(z,2.5,4.14)
    ends = ramp(op('ABSOLUTE',op('SUBTRACT',x,9.9)),8.2,12.85)
    exposure = op('MAXIMUM',crown,ends)
    broken = op('ADD',dust,op('MULTIPLY',exposure,.132))
    primer = ramp(broken,.691,.732)
    steel = ramp(broken,.728,.771)
    coat('Base Color',primer,(.105,.123,.113))
    coat('Base Color',steel,(.54,.49,.409))
    coat('Metallic',steel,(.86,)*3)
    coat('Roughness',primer,(.52,)*3)
    coat('Roughness',steel,(.289,)*3)
    bump = next(n for n in tree.nodes if n.type=='BUMP')
    height = op('SUBTRACT',bump.inputs['Height'].links[0].from_socket,op('MULTIPLY',primer,.48))
    link(height,bump.inputs['Height'])


def palette():
    forge.MAT_DEFS.update({
        'Teal': ((.11,.373,.371),.31,.277,.421,(.75,.81,.74),4.62,(2,1,2),(0,0,0),0,.071,'paint'),
        'Satin': ((.545,.528,.522),.75,.213,.374,(.89,.86,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.215,.221,.239),.73,.248,.452,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Black': ((.074,.070,.083),.092,.46,.58,(.136,.134,.125),5,(1,2,4),(0,0,0),0,.058,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    studio.scuff(mats['Teal'],(.649,.617,.539))
    finish(mats['Teal'],enamel=True,span=14.,offset=(.28,.51,.12),amount=.84)
    rubbed_shoulders(mats['Teal'])
    finish(mats['Char'],span=13.,offset=(.21,.76,.45),amount=.67)
    finish(mats['Satin'],span=11.,offset=(.49,.28,.36),amount=.72)
    finish(mats['Gunmetal'],span=16.,offset=(.13,.83,.54),amount=.73)
    finish(mats['DarkSteel'],span=9.5,amount=.52)
    finish(mats['BlackRubber'],span=6.,amount=.075)
    finish(mats['Black'],span=6.,amount=.095)
    return mats


def shuttle(b):
    # Raised comb and its underslung shoe slide together between the two fixed pods.
    b.box(8.18,0,4.018,8.67,3.38,.805,'Char',.184,3)
    b.prism_xz([(4.85,4.16),(5.34,5.049),(10.99,5.049),(11.68,4.16)],-1.51,1.51,'Satin',.14,3)
    for i in range(10):
        b.box(5.66+.579*i,0,5.103,.391,2.945,.773,'Char',.116,3,(0,.185,0))
    for side in (-1,1):
        b.box(8.13,side*1.532,4.19,5.896,.247,.215,'Gunmetal',.064,2)


def slide(fraction):
    return Matrix.Translation((-STROKE*fraction,0,0))


def pods(b):
    # Independent tapered enamel cheeks with a deliberately long horizon highlight.
    def curve(v):
        return (1 if v>=0. else -1)*abs(v)**.845
    profile=[(-3.13,.23),(-3.04,.40),(-2.8,.63),(-2.32,.817),(-1.65,.928),(-.71,.985),
             (1.2,1.),(5.2,1.019),(9.8,1.019),(16.5,1.005),(18.66,.983),
             (20.16,.941),(21.42,.846),(22.08,.715),(22.56,.533),(22.82,.33),(22.94,.16)]
    for side in (-1,1):
        sections=[]
        for x,w in profile:
            ring=[]
            for i in range(32):
                t=i*tau/32
                ring.append((3.39*side+1.847*w*curve(cos(t)),1.63+2.648*w*curve(sin(t))))
            sections.append((x,ring))
        b.loft_x(sections,'Teal',bevel=0.)
        # Short light, deeper window, two retaining screws, four angled vents.
        b.box(13.36,5.133*side,1.392,8.53,.552,1.824,'Char',.26,3)
        b.box(13.36,5.38*side,1.392,8.021,.225,1.424,'Black',.11,2)
        b.box(12.655,5.457*side,1.395,4.658,.284,.887,'Gunmetal',.139,2)
        b.box(12.655,5.571*side,1.395,4.21,.192,.516,'Ion',.094,3)
        for x in (9.93,16.655):
            fastener(b,x,5.49*side,1.392,.247)
        for i in range(4):
            x=3.62+.633*i
            b.box(x,5.241*side,1.269,.459,.373,1.579,'Satin',.164,3,(0,.351,0))
            b.box(x,5.359*side,1.269,.313,.213,1.409,'Black',.097,2,(0,.351,0))


def frame(b):
    b.box(9.634,0,1.159,24.476,3.99,4.278,'Char',.52,4)
    b.box(6.284,0,3.233,13.447,3.871,.48,'Black',.182,3)
    for s in (-1,1):
        b.box(6.73,s*1.41,3.423,13.42,.248,.163,'Satin',.071,2)
    b.prism_xz([(-3.54,.1),(-3.54,3.12),(-2.66,4.257),(.13,4.257),(.61,3.29),(.61,.1)],
               -1.866,1.866,'Char',.381,3)
    b.box(-3.451,0,2.38,.607,3.56,1.98,'BlackRubber',.294,3)
    for side in (-1,1):
        y=side*.959
        b.cyl(-3.764,y,2.427,.47,.598,.367,'Gunmetal',n=28,bevel=.07,segs=2)
        b.cyl(-3.837,y,2.427,.294,.399,0.,'Ion',n=28,bevel=.079,segs=3)
    b.box(17.88,0,3.537,9.915,3.764,1.096,'Gunmetal',.389,3)
    b.box(19.57,0,4.03,1.752,1.089,.498,'Char',.21,3)
    b.box(21.147,0,1.61,2.58,3.962,4.429,'Char',.43,3)
    # The center of the dark inlet is exactly the single FX origin.
    b.cyl(22.754,0,1.61,1.492,1.431,.963,'DarkSteel',n=40,bevel=.102,segs=3)
    b.cyl(22.733,0,1.61,1.402,1.106,.831,'Char',n=40,bevel=.072,segs=2)
    b.cyl(22.329,0,1.61,.363,1.15,0.,'Black',n=32,bevel=.031)
    b.prism_xz([(-2.42,1.18),(19.62,1.18),(19.47,-.64),(16.008,-1.829),(3.476,-1.829),
                (1.02,-2.112),(-2.129,-1.73)],-1.635,1.635,'Char',.248,3)
    b.box(12.741,0,-1.65,5.031,4.724,1.476,'Satin',.282,3)
    for side in (-1,1):
        b.box(12.741,side*2.38,-1.686,3.913,.22,.83,'Black',.107,2)
        b.box(12.741,side*2.462,-1.787,3.45,.204,.318,'DarkSteel',.079,2)


def handle(b):
    b.prism_xz([(-2.815,-1.32),(5.285,-1.32),(2.76,-4.37),(.107,-12.55),(-4.356,-12.55),
                (-1.86,-3.26)],-1.626,1.626,'Char',.316,3)
    b.prism_xz([(-1.89,-3.981),(2.595,-3.981),(.014,-12.897),(-4.391,-12.897)],
               -1.835,1.835,'BlackRubber',.413,3)
    for i in range(19):
        h=-4.46-.412*i
        b.box(.18+(h+4.46)*.281,0,h,4.654,3.818,.372,'Black',.163,2,(0,.084,0))
    b.box(-2.113,0,-12.524,4.905,4.012,1.055,'Satin',.266,3,(0,.052,0))
    for s in (-1,1):
        b.prism_xz([(-1.486,-4.442),(2.158,-4.442),(.032,-11.713),(-3.58,-11.713)],
                   1.823*s,1.945*s,'Char',.052,2)
        for i in range(14):
            z=-4.997-.465*i
            b.box(.34+(z+4.442)*.286,1.861*s,z,2.993,.186,.39,'BlackRubber',.082,2,(0,.128,0))
        fastener(b,-3.263,s*1.992,-12.573,.291)
    # The narrow strap nests between the two armored finger pads.
    b.prism_xz([(5.985,-6.374),(7.487,-6.374),(8.844,-5.64),(9.693,-1.305),
                (8.706,-1.305),(7.94,-5.113),(7.233,-5.513),(6.114,-5.686)],
               -.669,.669,'Char',.135,3)
    b.box(3.951,0,-6.074,4.88,.294,.124,'Char',.047,2)
    b.prism_xz([(3.226,-1.395),(4.998,-1.395),(5.38,-2.757),(5.041,-3.41),
                (4.317,-3.879),(4.794,-3.1),(4.326,-2.493)],
               -.429,.429,'Satin',.105,2)
    b.prism_xz([(-6.13,-2.176),(-2.41,-1.024),(-.187,-.956),(-.428,-6.838),
                (-2.919,-6.598),(-3.452,-4.311),(-5.982,-3.428)],-1.711,1.711,'Char',.241,3)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    frame(b)
    pods(b)
    handle(b)
    shuttle(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]

def camera_basis(alternate=True):
    # Stable Circuit framing compared to the PT30 position.
    pitch,yaw,roll = (-4.0,-17.,-9.) if alternate else (.2,-1.5,-11.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((57.,-19.1,-11.44)) if alternate else Vector((55.,-20.35,-11.5))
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
    sc.world = bpy.data.worlds.new('Duet studio')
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
            ('side',(10,145,-4),(10,0,-4),0,35),
            ('pickup',(-19,41,12),(9,0,-3.7),42,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,36),
            ('rear',(-79,0,-1),(0,0,-1),0,36),
            ('opposite',(10,-140,-4),(10,0,-4),0,35),
            ('glance',(-54,29,13),(9,0,-1),40,None),
            ('detail',(-11,20,16),(8,0,1),60,None),
            ('pulse',(-11,20,16),(8,0,1),60,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = slide(1. if active else 0.)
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
    for i in range(121):
        turn = slide(i/120.)
        pts=[turn @ p for p in action[0]]
        moving=BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        hits=fixed.overlap(moving)
        if hits:
            bf,af=hits[0]
            raise AssertionError(('Crown collision',i,body[0][body[1][bf][0]],pts[action[1][af][0]]))
        if i%6==0:
            gap=min(gap,min(fixed.find_nearest(v)[-1] for v in pts))
    assert gap>.065, ('crown spacing',gap)
    front = max(v.x for v in body[0])
    lip = [v for v in body[0] if v.x>=front-.01]
    low,high = studio.bounds(lip)
    assert all(abs((low[i]+high[i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    assert max(v.x for v in action[0]) < front
    center=fixed.ray_cast(Vector((28,0,1.61)),Vector((-1,0,0)))[0]
    assert center and 21.7<center.x<22.8,center
    grips=[]
    for side in (-1,1):
        hit=fixed.ray_cast(Vector((0,side*7,-6.5)),Vector((0,-side,0)))[0]
        assert hit and 1.6<abs(hit.y)<2.2,hit
        grips.append(list(hit))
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
    print('play',muzzle,'lamps',uv.min(axis=0),uv.max(axis=0),'gap',gap,flush=True)
    return dict(meshes=report,stroke_cm=STROKE,samples=121,
                min_sampled_gap_cm=gap,contacts=grips,lip=[low,high],tip720=muzzle,
                lamps720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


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


def save_motion(action):
    """Editable 60 Hz pose study matching the nominal 180 ms Unreal slide."""
    sc = bpy.context.scene
    pose_camera(sc.camera, True)
    sc.frame_start, sc.frame_end, sc.render.fps = 0, 18, 60
    sc.render.filepath = '//motion/duet-'
    bulb = next(n for n in bpy.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    strength = bulb.inputs['Emission Strength']
    def smooth(a,b,t):
        u = max(0.,min(1.,(t-a)/(b-a)))
        return u*u*(3.-2.*u)
    for frame in range(sc.frame_end+1):
        t = frame/(sc.render.fps*.18)
        travel = smooth(0.,.27,t)*(1.-smooth(.34,1.,t))
        action.location = slide(travel).translation
        action.keyframe_insert(data_path='location',frame=frame)
        strength.default_value = 2.6+2.5*travel
        strength.keyframe_insert(data_path='default_value',frame=frame)
    for frame, offset in ((3,-STROKE),(11,0.),(0,0.)):
        sc.frame_set(frame)
        assert abs(action.location.x-offset)<.0001
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'DuetMotion.blend'),compress=True)


def main():
    if '--audit' in sys.argv:
        audit()
        return
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'DuetBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'DuetStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'DuetSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'DuetBaked.blend'),compress=True)
    render(objs,folder)
    save_motion(objs[1])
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
    print('Duet complete',flush=True)


if __name__=='__main__':
    main()
