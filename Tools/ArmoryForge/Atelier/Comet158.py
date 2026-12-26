"""Build Comet r01 in background Blender with MA_ATELIER set outside Content.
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
from SurfaceDetail158 import finish
from Vortex158 import connected

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Comet158'
STUDY = '--study' in sys.argv
ION = (1., .07619, .02122)
GLOW = 'ff4e28'
SOCKETS = dict(grip_r=(2,0,-9.5),grip_l=(17,0,-10),muzzle=(43.50,0,-1.61))
SUPPORT = (24.7,.84,-14.45)  # Blender Y is opposite Unreal Y.
PIVOT = Vector((0.,0.,-1.61))


def drum_tracks(mat):
    # The same Burgundy also coats the fixed rear cheeks. Limit the rub
    # to the rounded shoulders of each 15.62 cm lobe, centered at X=21.
    tree = mat.node_tree
    nodes, links = tree.nodes, tree.links
    coord = next(n for n in nodes if n.type=='TEX_COORD').outputs['Object']
    bsdf = next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
    split = nodes.new('ShaderNodeSeparateXYZ')
    links.new(coord,split.inputs[0])

    def distance(value,center):
        diff = nodes.new('ShaderNodeMath')
        diff.operation = 'SUBTRACT'
        diff.inputs[1].default_value = center
        links.new(value,diff.inputs[0])
        size = nodes.new('ShaderNodeMath')
        size.operation = 'ABSOLUTE'
        links.new(diff.outputs[0],size.inputs[0])
        return size.outputs[0]

    # A narrow burnished track follows the bend beside the dark seal.
    # Leave the comet streak intact between the two running surfaces.
    track = distance(distance(split.outputs['X'],21.),7.17)
    mask = nodes.new('ShaderNodeMapRange')
    mask.inputs['From Min'].default_value = .035
    mask.inputs['From Max'].default_value = .28
    mask.inputs['To Min'].default_value = 1.
    mask.inputs['To Max'].default_value = 0.
    links.new(track,mask.inputs['Value'])
    for key,gain in [('Base Color',(.77,.70,.62)),('Roughness',(.64,)*3)]:
        port = bsdf.inputs[key]
        result = forge.make_mix_rgba(nodes,links,mask.outputs[0],port.links[0].from_socket,gain,'MULTIPLY')
        links.new(result,port)


def palette():
    forge.MAT_DEFS.update({
        'Cherry': ((.507,.157,.159),.36,.19,.32,(.62,.47,.39),2.2,(1,4,3),(0,0,0),0,.047,'paint'),
        'Burgundy': ((.436,.131,.138),.31,.23,.36,(.58,.43,.36),2.54,(1,3,3),(0,0,0),0,.063,'paint'),
        'Streak': ((.742,.093,.067),.29,.16,.31,(.65,.48,.31),1.7,(1,3,3),(0,0,0),0,.024,'paint'),
        'Ivory': ((.907,.811,.673),.17,.26,.39,(.60,.47,.38),2.22,(1,3,2),(0,0,0),0,.042,'paint'),
        'Lemon': ((1.,.717,.073),.27,.17,.34,(.72,.64,.53),2.6,(1,3,2),(0,0,0),0,.051,'paint'),
        'Steel': ((.438,.429,.414),.84,.19,.32,(.76,.74,.72),1.6,(8,1,1),(0,0,0),0,.054,'metal'),
        'Char': ((.221,.216,.219),.59,.33,.50,(.48,.45,.43),2.9,(1,7,3),(0,0,0),0,.071,'cast'),
        'Black': ((.077,.071,.087),.14,.46,.58,(.136,.134,.125),5,(1,2,4),(0,0,0),0,.058,'grip'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    # Offset the glaze on alternating lobes to avoid one repeating scratch
    # across the drum. The raised red streak and the slit have their own slots.
    for name,span,offset in (
            ('Cherry',15.,(.24,.72,.41)),
            ('Burgundy',18.,(.65,.21,.52)),
            ('Ivory',12.,(.37,.34,.18))):
        finish(mats[name],enamel=True,span=span,offset=offset,amount=.88,seams=(13.19,28.81))
        drum_tracks(mats[name])
    finish(mats['Char'],span=17.,offset=(.38,.67,.24),amount=.91)
    finish(mats['Steel'],span=11.,offset=(.16,.45,.72),amount=.77)
    return mats


def drum(a):
    # One sector per 60-degree turn, two lobes per sector. Leave a deep
    # groove between sectors, a finer reveal down the middle of each pair.
    z=PIVOT.z
    a.cyl(21,0,z,15.8,5.2,1.86,'Char',n=48,bevel=.14,segs=2)
    for i in range(12):
        theta=radians(45+i*30+(1 if i%2==0 else -1))
        r=5.49
        mat='Ivory' if i==0 else 'Cherry' if i%2==0 else 'Burgundy'
        a.box(21,r*cos(theta),z+r*sin(theta),15.62,1.83,2.53,mat,.78,4,(theta,0,0))
    # A raised scarlet comet on the ivory lobe. Its rounded head points
    # toward the nose, tapering smoothly toward the rear.
    theta=radians(46)
    frame=Matrix.Translation(PIVOT)@Matrix.Rotation(theta,4,'X')
    a.prism_xz([(15.4,.37),(21.94,.32),(25.89,.11),(26.24,-.37),(25.21,-.23)],
               6.335,6.453,'Streak',.03,2,xform=frame)
    head=frame@Vector((26.,6.40,-.16))
    a.cyl(*head,.15,.564,0,'Streak',n=26,axis='Y',rot=(theta,0,0),bevel=.038,segs=2)


def barrel(b):
    z=PIVOT.z
    b.cyl(21,0,z,18.,1.62,0,'Steel',n=36,bevel=.07)
    # Deep fixed bell with a bevelled inner reveal and dark floor.
    b.cyl(34.38,0,z,5.2,5.93,2.19,'Char',n=44,bevel=.24,segs=2,r_outer2=5.74)
    b.cyl(39.1,0,z,4.7,5.53,2.22,'Char',n=44,bevel=.2,segs=2,r_outer2=3.72)
    b.cyl(42.23,0,z,2.54,3.67,2.31,'Steel',n=44,bevel=.19,segs=2,r_outer2=3.12)
    b.cyl(36.74,0,z,12.79,2.36,1.84,'Black',n=40,bevel=.09)
    # The axial stud is deliberately hidden on the gallery front view.
    b.cyl(32.06,0,z,.39,2.03,0,'Black',n=40,bevel=.08)
    b.cyl(33.36,0,z,1.66,1.925,1.54,'Black',n=40,bevel=.066)
    b.cyl(42.95,0,z,.48,2.28,2.,'Streak',n=40,bevel=.077)
    for x,r in ((32.41,6.03),(36.7,5.79),(41.28,3.86)):
        b.cyl(x,0,z,.41,r,r-.39,'Black',n=44,bevel=.071)
    for x,sgn in [(12.14,-1),(29.86,1)]:
        b.cyl(x,0,z,1.57,6.49,0,'Char',n=48,bevel=.211,segs=2)
        b.cyl(x-sgn*.58,0,z,.26,6.53,6.06,'Steel',n=48,bevel=.064)
        b.cyl(x+sgn*1.14,0,z,.97,6.08,0,'Black',n=48,bevel=.153,segs=2)
        b.cyl(x+sgn*1.76,0,z,.52,5.97,0,'Steel',n=48,bevel=.103)
        for angle in (41,139,218,322):
            b.arc_band(x,0,z,.99,6.32,6.67,angle-8,angle+8,'Lemon',n=6,bevel=.08)
        for s in (-1,1):
            fastener(b,x,6.43*s,z,.34)
    # A fixed overhead bridge sits outside the swept radius.
    b.prism_xz([(10.13,3.84),(13.94,6.34),(27.98,6.34),(31.9,3.84),
                (30.11,2.71),(29.12,3.31),(28.9,5.12),(13.08,5.12),
                (12.84,3.37),(11.9,3.01)],-1.78,1.78,'Char',.19,3)
    b.box(21,0,6.31,13.87,2.98,.39,'Steel',.154,2)
    b.box(21,0,6.46,12.02,2.71,.31,'Black',.141,2)
    for s in (-1,1):
        b.prism_xz([(8.39,-3.47),(9.75,-3.31),(13.47,-9.14),
                    (12.44,-10.22)],1.24*s,2.25*s,'Char',.28,3)
        b.prism_xz([(8.11,-3.1),(9.31,-2.74),(10.36,-4.93),(9.41,-5.44)],
                   3.36*s,4.97*s,'Lemon',.124,2)


def rear(b):
    # Cast tail, pinched in at the wrist, with two separate enamel cheeks.
    paths=[]
    for x,w,h,zc in [(-5.3,2.98,2.26,-1.43),(-3.09,3.69,3.01,-1.32),
                     (1.34,3.86,3.56,-.91),(6.94,4.48,4.32,-.98),(10.36,4.95,4.86,-1.21)]:
        pts=[(w*cos(t),zc+h*sin(t)) for t in (i*tau/28 for i in range(28))]
        paths.append((x,pts))
    b.loft_x(paths,'Char',.184,3)
    for s in (-1,1):
        shape=[(-4.41,-1.1),(-3.31,.39),(.32,1.79),(5.9,2.78),(9.67,2.51),
               (9.94,.51),(7.24,-3.59),(5.83,-3.67),(4.26,-2.5),(-2.26,-2.76)]
        b.prism_xz(shape,1.36*s,4.97*s,'Burgundy',.57,4)
        fastener(b,7.54,4.928*s,-1.38,.404)
    def oval(x0,x1,ry,rz,mat,edge):
        ring=[(ry*cos(t),-1.46+rz*sin(t)) for t in (i*tau/28 for i in range(28))]
        b.loft_x([(x0,ring),(x1,ring)],mat,edge,2)
    oval(-5.71,-4.91,2.72,1.24,'Steel',.17)
    oval(-5.88,-5.51,2.54,1.07,'Black',.134)
    b.box(-5.92,0,-1.46,.28,3.12,.482,'Ion',.117,3)


def grip(b):
    b.prism_xz([(-1.63,-4.07),(1.,-2.41),(7.8,-2.63),(6.14,-6.24),
                (6.86,-11.94),(6.07,-16.75),(-3.48,-16.42),(-.56,-6.34)],
               -2.19,2.19,'Char',.409,3)
    b.prism_xz([(-3.43,-15.55),(6.17,-15.71),(6.53,-16.99),(-4.13,-17.38)],
               -2.54,2.54,'Black',.32,3)
    for s in (-1,1):
        b.prism_xz([(-.57,-5.76),(5.84,-5.86),(5.58,-15.46),(-2.98,-15.36)],
                   2.02*s,2.46*s,'Black',.18,2)
        for i in range(6):
            b.box(2.68-.256*i,2.45*s,-6.97-i*1.37,4.58,.33,.593,
                  'BlackRubber',.121,2,(0,.19,0))
    # Unbroken lower guard, with clear space beneath the curled fingers.
    b.prism_xz([(-3.82,-16.07),(8.92,-16.29),(13.14,-9.65),(14.26,-10.44),
                (9.48,-17.69),(-2.64,-17.69)],-1.44,1.44,'Char',.268,3)
    b.prism_xz([(7.14,-3.7),(8.52,-4.02),(7.91,-6.98),(8.13,-8.85),
                (6.73,-8.17),(6.6,-6.59)],-.64,.64,'Steel',.195)
    # Low palm seat and stepped transition clear the rotating outer shell.
    b.prism_xz([(10.06,-5.1),(10.96,-4.7),(12.88,-8.32),(32.42,-8.32),
                (34.54,-6.31),(36.02,-6.14),(33.55,-9.52),(25.64,-9.52),
                (24.96,-12.4),(19.29,-12.41),(17.72,-10.23),(12.46,-10.42)],
               -1.88,1.88,'Char',.242,3)
    b.prism_xz([(18.26,-8.26),(26.39,-8.26),(25.8,-13.14),(19.81,-13.14)],
               -2.26,2.26,'Black',.38,3)
    for i in range(4):
        x=18.42+i*1.94
        b.prism_xz([(x+.86,-9.14),(x+2.21,-9.14),(x+1.85,-13.57),(x+.56,-13.57)],
                   -2.46,2.46,'BlackRubber',.27,3)
    b.box(22.88,0,-14.08,7.68,4.91,2.36,'BlackRubber',.47,3)
    b.prism_xz([(23.83,-8.39),(31.1,-8.39),(28.84,-10.91),(25.43,-10.91)],
               1.66,2.83,'Char',.22,3)
    b.box(25.39,0,-13.48,1.89,3.31,2.57,'Black',.42,3)
    for i in range(4):
        b.box(14.56+i*1.12,0,-9.41,.88,4.66,2.25,'BlackRubber',.29,3)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    rear(b)
    grip(b)
    barrel(b)
    drum(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def camera_basis(alternate=True):
    # Stable game view at 16:9, and a study of a slightly wider side view.
    pitch,yaw,roll = (-2.,-11.,-9.5) if alternate else (-4.5,-4.,-11.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((56.75,-20.4,-13.5)) if alternate else Vector((56.75,-14.4,-13.))
    inverse=turn.transposed()
    return inverse@(-mount)/.98,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


def indexed(degrees):
    # UE +X rotation corresponds to -X after reflecting Y.
    return Matrix.Translation(PIVOT)@Matrix.Rotation(radians(-degrees),4,'X')@Matrix.Translation(-PIVOT)


def pose_camera(camera,alternate=False):
    eye,forward,up=camera_basis(alternate)
    camera.location=eye
    camera.rotation_euler=Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    camera.data.type='PERSP'
    camera.data.sensor_fit='HORIZONTAL'
    camera.data.sensor_width=36
    camera.data.lens=18/tan(radians(38))


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Comet studio')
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
            ('front',(128,0,-6),(0,0,-6),0,49),
            ('rear',(-79,0,-6),(0,0,-6),0,49),
            ('opposite',(18,-140,-5),(18,0,-5),0,58),
            ('glance',(-54,29,13),(9,0,-1),40,None),
            ('detail',(3,49,21),(21,0,-1),65,None),
            ('pulse',(3,49,21),(21,0,-1),65,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = indexed(60 if active else 0)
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
    radius = max(Vector((p.y,p.z-PIVOT.z)).length for p in action[0])
    gap = 10.
    for i in range(180):
        move=indexed(2*i)
        pts=[move@p for p in action[0]]
        moving=BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        hits=fixed.overlap(moving)
        if hits:
            bf,af=hits[0]
            raise AssertionError(('Drum collision',i,body[0][body[1][bf][0]],pts[action[1][af][0]]))
        if i%5==0:
            gap=min(gap,min(fixed.find_nearest(v)[-1] for v in pts))
    assert gap>.065, ('drum spacing',gap)
    front = max(v.x for v in body[0])
    lip = [v for v in body[0] if v.x>=front-.01]
    low,high = studio.bounds(lip)
    assert all(abs((low[i]+high[i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    axis = Vector(SOCKETS['muzzle'])
    stop = fixed.ray_cast(axis+Vector((.2,0,0)),Vector((-1,0,0)))[0]
    assert stop and stop.x<33., ('tip clearance',stop)
    grips = {}
    for key, point in [('rear',SOCKETS['grip_r']), ('world',SOCKETS['grip_l']), ('local',SUPPORT)]:
        hits = []
        for ray_axis in ((0,1,0),(0,-1,0)) if key=='rear' else ((0,0,1),):
            direction = Vector(ray_axis)
            hit = fixed.ray_cast(Vector(point)-direction*7,direction,10)[0]
            assert hit is not None, key
            hits.append(list(hit))
            print(key,hit,flush=True)
            assert (hit-Vector(point)).length<(2.65 if key=='rear' else 1), (key,hit)
        grips[key] = hits
    eye,forward,up=camera_basis()
    side=forward.cross(up)
    def project(p):
        ray=p-eye
        f=640/tan(radians(38))/ray.dot(forward)
        return [640+ray.dot(side)*f,360-ray.dot(up)*f]
    mesh=objs[0].data
    panes=[body[0][i] for p in mesh.polygons if mesh.materials[p.material_index].name=='Ion'
           for i in p.vertices]
    assert len(panes)>0
    uv=np.asarray([project(p) for p in panes])
    assert uv.max(axis=0)[1]<624, uv.max(axis=0)
    muzzle=project(Vector(SOCKETS['muzzle']))
    print('play',muzzle,'slit',uv.min(axis=0),uv.max(axis=0),'gap',gap,flush=True)
    return dict(meshes=report,tip_depth_cm=axis.x-stop.x,turn_degrees=60,samples=180,radius=radius,
                min_sampled_gap_cm=gap,contacts=grips,lip=[low,high],tip720=muzzle,
                slit720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'CometBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CometStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CometSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CometBaked.blend'),compress=True)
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
    print('Comet complete',flush=True)


if __name__=='__main__':
    main()
