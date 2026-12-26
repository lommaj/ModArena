"""Build Wisp r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Wisp158'
STUDY = '--study' in sys.argv
ION = (1.,.27,.035)
GLOW = 'ff8e35'
SOCKETS = dict(grip_r=(3,0,-9.5),grip_l=(19,0,-7.5),muzzle=(41,0,-.59))
SUPPORT = (26.84,-.4,-12.41)  # Blender Y is opposite Unreal Y.
AXIS = -.59
TAIL = AXIS
SECTORS = 6


def knurl(mat):
    # Cylindrical diamond knurl with a seamless repeat around the full carousel.
    nt=mat.node_tree
    nt.nodes.clear()
    def op(operation,a,b):
        node=nt.nodes.new('ShaderNodeMath')
        node.operation=operation
        for socket,value in zip(node.inputs,(a,b)):
            if isinstance(value,(float,int)):
                socket.default_value=value
            else:
                nt.links.new(value,socket)
        return node.outputs[0]
    coords=nt.nodes.new('ShaderNodeTexCoord')
    xyz=nt.nodes.new('ShaderNodeSeparateXYZ')
    nt.links.new(coords.outputs['Object'],xyz.inputs[0])
    x,y,z=xyz.outputs
    theta=op('ARCTAN2',y,op('SUBTRACT',z,AXIS))
    lathe=op('MULTIPLY',theta,45)
    helix=op('MULTIPLY',x,8.97)
    teeth=op('MINIMUM',op('SINE',op('ADD',lathe,helix),0),
              op('SINE',op('SUBTRACT',lathe,helix),0))
    shader=nt.nodes.new('ShaderNodeBsdfPrincipled')
    shader.inputs['Metallic'].default_value=.73
    shader.inputs['Roughness'].default_value=.31
    relief=nt.nodes.new('ShaderNodeBump')
    relief.inputs['Strength'].default_value=.51
    relief.inputs['Distance'].default_value=.067
    nt.links.new(teeth,relief.inputs['Height'])
    nt.links.new(relief.outputs[0],shader.inputs['Normal'])
    nt.links.new(op('ADD',op('MULTIPLY',teeth,.082),.106),shader.inputs['Base Color'])
    nt.links.new(shader.outputs[0],nt.nodes.new('ShaderNodeOutputMaterial').inputs[0])


def palette():
    forge.MAT_DEFS.update({
        'Brass': ((.684,.49,.285),.69,.211,.376,(.86,.729,.52),2.7,(2,4,2),(0,0,0),0,.049,'metal'),
        'Burnt': ((.327,.235,.146),.66,.213,.44,(.77,.61,.37),2.52,(1,3,2),(0,0,0),0,.051,'cast'),
        'Ivory': ((1.,.882,.638),.14,.232,.38,(.78,.72,.58),2.27,(1,3,2),(0,0,0),0,.042,'paint'),
        'Oxblood': ((.45,.096,.116),.61,.2,.37,(.76,.525,.44),3.4,(2,1,3),(0,0,0),0,.049,'paint'),
        'Knurl': ((.27,.25,.24),.76,.22,.34,(.65,.62,.56),2.5,(2,1,2),(0,0,0),0,.03,'metal'),
        'Char': ((.211,.213,.223),.62,.26,.43,(.48,.45,.46),2.9,(1,7,3),(0,0,0),0,.071,'cast'),
        'Black': ((.077,.071,.087),.14,.46,.58,(.136,.134,.125),5,(1,2,4),(0,0,0),0,.058,'grip'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    for name in ('Ivory','Oxblood','Brass','Burnt','Char'):
        studio.scuff(mats[name],(.59,.53,.48))
    knurl(mats['Knurl'])
    return mats


def spin(angle):
    return (Matrix.Translation((0,0,AXIS)) @ Matrix.Rotation(radians(angle),4,'X')
            @ Matrix.Translation((0,0,-AXIS)))


def rotor(b):
    # Paired brass catches index with the drum. The forepad, nose and
    # bridges are fixed and have no part in the load animation.
    b.cyl(17.38,0,AXIS,9.032,4.898,2.644,'Black',n=48,bevel=.158,segs=2)
    b.cyl(17.38,0,AXIS,4.23,5.431,4.77,'Knurl',n=72,bevel=.139,segs=2)
    for sign in (-1,1):
        for offset,width,r,mat in [(2.223,.351,5.201,'Gunmetal'),(3.025,1.367,5.03,'Char'),
                                   (3.9,.469,5.192,'Gunmetal'),(4.498,.523,4.881,'BlackRubber')]:
            b.cyl(17.38+offset*sign,0,AXIS,width,r,4.271,mat,n=48,bevel=.108,segs=2)
        for i in range(6):
            a=i*tau/6
            for offset,width,reach,r,depth,mat,edge in [
                    (3.003,1.59,1.795,5.105,.808,'Brass',.158),
                    (3.003,1.065,1.212,5.486,.152,'Burnt',.056),
                    (3.003,.791,.864,5.575,.125,'Brass',.045)]:
                b.box(17.38+offset*sign,r*cos(a),AXIS+r*sin(a),width,reach,depth,mat,edge,2,(a-tau/4,0,0))


def fairing(b):
    for x0,x1 in [(-1.1,11.258),(23.63,32.58)]:
        studio.shell(b,[(x0,4.658,-4.928,3.784,2.176),(x1,4.658,-4.928,3.784,2.176)],
                     'Oxblood',.246)
        b.box((x0+x1)*.5,0,3.688,x1-x0,3.163,1.295,'Black',.216,2)
        b.box((x0+x1)*.5,0,4.079,x1-x0-.511,3.04,1.076,'Oxblood',.179,2)
        for s in (-1,1):
            b.box((x0+x1)*.5,s*4.593,AXIS-.87,x1-x0-.467,.463,1.82,'Oxblood',.172)
            fastener(b,x0+.82,s*4.825,AXIS-.543,.28)
            fastener(b,x1-.82,s*4.825,AXIS-.543,.28)
    for i in range(3):
        x=4.049+i*1.181
        for s in (-1,1):
            b.prism_xz([(x+.815,-2.274),(x+.004,-2.274),(x-.874,-.687),(x-.063,-.687)],
                       4.616*s,4.871*s,'Ivory',.036)
    # The separate arches leave a real opening over the knurl.
    for s in (-1,1):
        b.prism_xz([(4.43,1.597),(9.177,6.188),(10.466,6.716),(24.6,6.716),
                    (25.806,6.23),(30.677,1.674),(28.626,1.214),(24.273,5.128),
                    (10.817,5.128),(6.539,1.224)],s*2.807,s*4.436,'Char',.274,3)
        for x,z in [(6.138,2.266),(10.922,5.929),(24.24,5.929),(28.882,2.266)]:
            fastener(b,x,s*4.425,z,.345)


def casting(b):
    fairing(b)
    # A single stationary center ties the two halves of the housing together.
    b.cyl(17.4,0,AXIS,14.,2.33,0,'Char',n=40,bevel=.074)
    for x in (11.453,23.36):
        b.cyl(x,0,AXIS,1.63,4.903,0,'Black',n=48,bevel=.21,segs=3)
        b.cyl(x,0,AXIS,.588,4.977,4.31,'Gunmetal',n=48,bevel=.088)
    # The six dark recesses surround a central boss in an ivory surround.
    for x,width,r,mat,edge in [(32.86,1.1,4.939,'Char',.24),(36.362,6.727,4.888,'Ivory',.281),
                               (39.718,.96,4.709,'Ivory',.21),(40.11,1.168,4.433,'Char',.163)]:
        b.cyl(x,0,AXIS,width,r,0,mat,n=48,bevel=edge,segs=3)
    b.cyl(40.548,0,AXIS,.904,4.417,3.939,'Ivory',n=48,bevel=.172,segs=2)
    for i in range(6):
        t=tau*i/6
        a=t+tau/4
        b.box(36.34,4.834*cos(t),AXIS+4.834*sin(t),4.286,.887,.254,'Black',.092,2,(t-tau/4,0,0))
        for x,width,outside,inside,mat in [(40.744,.294,1.171,.953,'Gunmetal'),
                                           (40.789,.234,1.018,0,'Black'),
                                           (40.841,.31,1.149,.982,'Burnt')]:
            b.cyl(x,2.543*cos(a),AXIS+2.543*sin(a),width,outside,inside,mat,n=20,bevel=.063)
    b.cyl(40.807,0,AXIS,.36,1.189,0,'Black',n=32,bevel=.076)
    # Tail has a stepped lip and an independently tagged load ring.
    for x,width,r,mat,edge in [(-1.442,1.426,5.,'Char',.205),(-2.461,1.456,4.879,'Black',.322),
                               (-3.638,1.719,4.38,'Char',.259),(-4.581,.85,3.946,'Black',.178),
                               (-5.191,.91,2.49,'Char',.223),(-5.733,.467,2.122,'BlackRubber',.165)]:
        b.cyl(x,0,TAIL,width,r,0,mat,n=48,bevel=edge,segs=2)
    for i in range(SECTORS):
        t=90+60*i
        b.arc_band(-4.99,0,TAIL,.273,2.849,3.613,t-16,t+16,'Ion',n=8,bevel=.095)


def handles(b):
    # Short rear grip and one broad, fixed, ribbed support pad.
    b.prism_xz([(10.68,-3.501),(11.88,-3.51),(11.887,-6.496),(23.137,-6.496),
                (23.181,-3.61),(33.627,-3.61),(33.627,-7.39),(12.393,-7.565),
                (9.102,-5.822)],-2.117,2.117,'Oxblood',.164,2)
    b.prism_xz([(16.528,-6.624),(33.977,-6.624),(33.14,-9.649),(31.682,-10.112),
                (18.665,-10.112),(16.521,-9.585)],-2.781,2.781,'BlackRubber',.369,3)
    for s in (-1,1):
        b.box(24.788,2.758*s,-7.317,15.106,.452,1.091,'Char',.202,2)
        for i in range(9):
            b.box(19.671+i*1.341,2.774*s,-8.941,.866,.417,2.084,'Char',.19,2,(0,-.214,0))
        for x in (17.881,31.513):
            fastener(b,x,2.964*s,-7.317,.26)
    grip=forge.GeoBuilder()
    grip.prism_xz([(-3.,-2.134),(4.44,-3.132),(6.31,-4.654),(4.812,-5.12),
                (-2.82,-5.12),(-3.,-3.05)],-3.037,3.037,'Burnt',.321,3)
    grip.box(-1.86,0,-5.024,4.518,8.889,.869,'BlackRubber',.245,3)
    grip.prism_xz([(1.61,-3.77),(5.94,-3.77),(4.18,-9.66),(2.99,-14.66),
                (-1.25,-14.66),(-.21,-9.)],-1.78,1.78,'Char',.42,3)
    for i in range(5):
        h=-5.87-1.745*i
        grip.box(2+(h+9.)*.265,0,h,4.55,4.01,1.86,'BlackRubber',.32,3,(0,.261,0))
    grip.box(.63,0,-14.6,4.77,4.12,.9,'Gunmetal',.213,3,(0,.113,0))
    for s in (-1,1):
        grip.prism_xz([(.745,-5.148),(3.37,-5.148),(1.69,-11.86),(-.66,-11.86)],
                   1.533*s,2.024*s,'Black',.187,2)
        grip.prism_xz([(.017,-3.389),(6.679,-3.389),(5.261,-5.401),(.018,-5.401)],
                   1.68*s,2.39*s,'Oxblood',.243,3)
    base=len(b.v)
    b.v.extend([(x+1,y,z-.5) for x,y,z in grip.v])
    b.f.extend([tuple(base+i for i in face) for face in grip.f])
    b.m.extend(grip.m)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    casting(b)
    handles(b)
    rotor(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def camera_basis(alternate=True):
    # Stable Circuit framing compared to the PT27 position.
    pitch,yaw,roll = (-1.4,-18.,-2.) if alternate else (.2,2.5,-11.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((60.1,-24.4,-11.91)) if alternate else Vector((56.5,-21.2,-11.5))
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
    sc.world = bpy.data.worlds.new('Wisp studio')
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
            ('side',(18,145,-5),(18,0,-5),0,56),
            ('pickup',(-29,69,21),(16,0,-5.8),42,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,49),
            ('rear',(-79,0,-1),(0,0,-1),0,49),
            ('opposite',(18,-140,-5),(18,0,-5),0,58),
            ('glance',(-54,29,13),(9,0,-1),40,None),
            ('detail',(31,41,16),(17,0,-1),60,None),
            ('pulse',(31,41,16),(17,0,-1),60,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = spin(60 if active else 0.)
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
    for i in range(360):
        turn = spin(i)
        pts=[turn @ p for p in action[0]]
        moving=BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        hits=fixed.overlap(moving)
        if hits:
            bf,af=hits[0]
            raise AssertionError(('Collar collision',i,body[0][body[1][bf][0]],pts[action[1][af][0]]))
        if i%6==0:
            gap=min(gap,min(fixed.find_nearest(v)[-1] for v in pts))
    assert gap>.065, ('collar spacing',gap)
    front = max(v.x for v in body[0])
    lip = [v for v in body[0] if v.x>=front-.01]
    low,high = studio.bounds(lip)
    assert all(abs((low[i]+high[i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    assert max(v.x for v in action[0]) < front
    assert min(Vector((p.y,p.z-AXIS)).length for p in action[0]) > 2.17
    grips = {}
    for key, point in [('rear',SOCKETS['grip_r']), ('world',SOCKETS['grip_l']), ('local_pad',(SUPPORT[0],SUPPORT[1],-9.135))]:
        hits = []
        for ray_axis in ((0,1,0),(0,-1,0)):
            direction = Vector(ray_axis)
            hit = fixed.ray_cast(Vector(point)-direction*7,direction,10)[0]
            assert hit is not None, key
            hits.append(list(hit))
            print(key,hit,flush=True)
            seat_x = SOCKETS['grip_r' if key=='rear' else 'grip_l'][0]
            if key=='rear':
                assert 1.90 < Vector((hit.x-seat_x,hit.y)).length < 2.49, (key,hit)
            else:
                assert 2.5 < abs(hit.y) < 3.3, (key,hit)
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
    return dict(meshes=report,step_degrees=60,samples=360,
                min_sampled_gap_cm=gap,contacts=grips,lip=[low,high],tip720=muzzle,
                ring720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


def meter_uv(body,write=False):
    # Clockwise from 12 o'clock viewed from behind in Blender. +Y is screen left.
    # Keep each sector constant in UV1 and leave the atlas in UV0 unchanged.
    mesh = body.data
    atlas = mesh.uv_layers[0]
    if write:
        assert len(mesh.uv_layers)==1
        mesh.uv_layers.new(name='MeterRows',do_init=False)
        mesh.uv_layers.active = atlas
        atlas.active_render = True
    assert len(mesh.uv_layers)==2
    cells = [0]*SECTORS
    tags = mesh.uv_layers[1].data
    for p in mesh.polygons:
        target = (0.,0.)
        if mesh.materials[p.material_index].name=='Ion':
            x,y,z = body.matrix_world @ p.center
            pos = atan2(-y,z-TAIL)*SECTORS/tau
            row = round(pos)%SECTORS
            assert abs(pos-round(pos))<.37 and x<-4.82
            cells[row]+=1
            target = ((row+.5)/SECTORS,.5)
        for idx in p.loop_indices:
            if write:
                tags[idx].uv = target
            assert all(abs(a-b)<1e-5 for a,b in zip(tags[idx].uv,target)), p.index
    assert min(cells)>0 and len(set(cells))==1,cells
    return dict(sectors=SECTORS,triangles=cells,channel=1)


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
    report['meter'] = meter_uv(objs[0])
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'WispBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'WispStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'WispSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    meter_uv(objs[0],write=True)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'WispBaked.blend'),compress=True)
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
    print('Wisp complete',flush=True)


if __name__=='__main__':
    main()
