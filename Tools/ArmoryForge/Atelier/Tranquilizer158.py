"""Build Tranquilizer r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Tranquilizer158'
STUDY = '--study' in sys.argv
ION=(1.,.27,.035)
GLOW='ff8e35'
SOCKETS=dict(grip_r=(0,0,-6.5),grip_l=(4,-1.5,-7.5),muzzle=(25,0,1.4))
SUFFIXES=('','_Action')


def palette():
    # Share the stippled rubber grip material with the studio's fitted glove.
    import Deagle158
    forge.MAT_DEFS.update({
        'Char': ((.212,.239,.253),.36,.245,.394,(.413,.461,.525),3.41,(1,3,2),(0,0,0),0,.076,'cast'),
        'Lacquer': ((.082,.387,.404),.34,.21,.372,(.362,.617,.571),4.87,(3,6,2),(0,0,0),0,.082,'paint'),
        'Shade': ((.051,.296,.302),.54,.222,.31,(.373,.604,.53),4.52,(3,3,2),(0,0,0),0,.083,'paint'),
        'Porcelain': ((.785,.768,.745),.245,.255,.407,(.925,.901,.854),4.39,(3,5,4),(0,0,0),0,.061,'paint'),
        'Burnish': ((.807,.579,.281),.759,.192,.329,(.959,.731,.348),3.87,(3,2,1),(0,0,0),0,.074,'metal'),
    })
    prior=Deagle158.GLOW
    try:
        Deagle158.GLOW=GLOW
        mats=Deagle158.palette()
    finally:
        Deagle158.GLOW=prior
    studio.scuff(mats['Lacquer'],(.696,.667,.618))
    studio.scuff(mats["Porcelain"],(.604,.522,.427))
    return mats


def stroke(t):
    return Matrix.Translation((-2.*t,0,0))


def frame(b):
    from Deagle158 import grip
    grip(b,forge.GeoBuilder())
    # A fixed lower heel closes the grip. This class never drops a magazine.
    b.box(-1.591,0,-8.979,2.92,2.838,7.047,'Black',.214,3,(0,.264,0))
    b.box(-1.966,0,-12.217,5.061,3.672,.785,'Porcelain',.201,3)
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
    # A two-tone frame follows the contact planes of the fitted palm.
    b.m[:]=['Porcelain' if name=='Facet' else name for name in b.m]
    for s in (-1,1):
        b.cyl(-2.816,s*1.941,-10.836,.185,.339,0.,'Black',18,'Y',.038,2)
        b.cyl(-2.816,s*2.005,-10.836,.093,.211,0.,'Burnish',12,'Y',.024,1)
        b.cyl(-2.816,s*2.053,-10.836,.059,.112,0.,'Black',6,'Y',.012,1)


def mask(b):
    # A shield rim, split down the middle, with two contrasting recessed eye lines.
    face=[(-1.292,3.196),(0.,3.018),(1.292,3.196),(1.229,2.207),(.926,1.56),(.521,1.107),(0.,.798),
          (-.521,1.107),(-.926,1.56),(-1.229,2.207)]
    turn=Matrix.Rotation(radians(90),4,'Z')
    for m,d,w in [('Black',6.081,1.309),('Burnish',6.239,1.153),('Black',6.342,1.055)]:
        path=[(x*w,(z-2.)*w+2.) for x,z in face]
        b.prism_xz(path,d-.592,d,m,.085,3,turn)
    for s in (-1,1):
        path=[(.086,2.912),(1.157,3.068),(1.114,2.225),(.855,1.644),(.478,1.227),(.086,.998)]
        b.prism_xz([(s*x,z) for x,z in path],6.241,6.419,'Ion',.049,2,turn)
        path=[(.26,2.395),(.887,2.537),(.794,2.281),(.285,2.173)]
        b.prism_xz([(s*x,z) for x,z in path],6.369,6.47,'Black',.03,2,turn)
        path=[(.05,1.824),(.474,1.719),(.056,1.572)]
        b.prism_xz([(s*x,z) for x,z in path],6.37,6.47,'Black',.024,2,turn)


def shell(b):
    # Raised rear, dipped thumb bridge and continuous metallic seam.
    def part(path,width,finish,rounding,seg=3):
        b.prism_xz(path,-width,width,finish,rounding,seg)
    part([(-5.866,1.265),(-5.238,.301),(-4.233,-.944),(-1.772,-1.225),
          (2.021,-1.467),(5.171,-.097),(7.583,.065),(7.416,1.433),(6.135,3.765),
          (1.978,4.144),(-3.85,3.877),(-5.512,3.192)],2.091,'Black',.386,4)
    part([(-5.69,.834),(-5.222,.102),(-4.152,-.462),(-3.272,-.384),(-.074,1.064),
          (5.952,1.277),(7.871,.536),(15.234,.368),(16.74,.278),(21.994,.37),
          (22.646,-1.582),(15.782,-1.572),(14.184,-2.192),(12.317,-2.192),(10.798,-1.577),
          (7.51,-1.573),(6.555,-.465),(3.181,-.453),(1.361,-1.443),(.426,-2.215),
          (-2.011,-1.899),(-4.457,-1.225),(-5.684,-.342)],2.174,'Porcelain',.173,3)
    part([(-5.831,.822),(-5.201,.183),(-4.182,-.334),(-3.291,-.242),(-.091,1.193),
          (5.632,1.467),(7.675,.541),(7.684,.242),(5.708,1.257),(-.123,.959),
          (-3.298,-.509),(-4.203,-.586),(-5.351,-.039),(-5.824,.393)],2.257,'Burnish',.076)
    part([(-4.941,3.04),(-4.094,4.372),(-3.33,4.854),(1.84,4.854),(3.17,4.464),
          (6.494,4.29),(8.291,1.61),(7.237,1.417),(6.218,1.831),(1.977,1.781),
          (.777,2.449),(-2.918,2.494)],2.3,'Black',.277)
    part([(-4.663,3.094),(-3.984,4.295),(-3.27,4.957),(1.819,4.957),(3.16,4.592),
          (6.167,4.432),(8.123,1.812),(7.316,1.646),(6.026,2.143),(1.984,2.031),
          (.57,2.713),(-2.937,2.697)],2.517,'Porcelain',.274,4)
    part([(-4.621,3.039),(-3.141,2.461),(.627,2.477),(1.955,1.835),(6.104,1.956),
          (6.375,2.156),(2.138,2.069),(.679,2.746),(-3.026,2.736),(-4.662,3.345)],2.389,'Burnish',.065)
    b.box(3.299,0,4.704,4.866,2.356,.54,'Black',.214,3)
    b.box(3.725,0,4.913,3.221,1.871,.282,'Facet',.117,3)
    mask(b)
    for s in (-1,1):
        for inset,m,d in [(0.,'Burnish',2.287),(.141,'Shade',2.377)]:
            outline=[(2.748+inset,1.049-inset),(6.001,1.162-inset),(7.423,.818-inset),
                     (8.575,.132-inset),(11.65-inset,.159-inset),(10.699-inset,-.974+inset),
                     (7.972,-.991+inset),(6.327,.24+inset),(2.748+inset,.419+inset)]
            b.prism_xz(outline,(d-.41)*s,d*s,m,.079,2)
        b.prism_xz([(7.392,.185),(8.163,-.511),(8.736,-.495),(8.429,-.296),(8.241,-.368),
                    (7.641,.177)],s*2.272,s*2.425,'Burnish',.038,1)
        b.box(18.49,s*2.117,-.626,4.56,.245,.742,'Facet',.116,2)
        b.box(18.49,s*2.212,-.626,4.19,.179,.529,'Black',.084,2)
        for i in range(5):
            b.box(17.04+.683*i,s*2.305,-.627,.255,.096,.392,'Collar',.036,2,(0,.22,0))
    b.cyl(14.468,0,1.4,15.406,1.99,0.,'Black',36,bevel=.119,segs=3)
    b.cyl(20.308,0,1.4,2.181,2.121,0.,'Facet',32,bevel=.087,segs=2)
    for s in (-1,1):
        b.box(15.97,s*1.915,1.433,11.584,.257,.433,'Gunmetal',.087,2)
    b.box(14.755,0,3.316,13.325,1.094,.441,'Gunmetal',.137,3)


def shutter(b):
    # The dark underskirt joins three diagonally cut enamel scales. Shear their
    # end rings in model space so stroke and rest share the same surface normals.
    def skin(x,length,inside,outside,finish,facets):
        start=len(b.v)
        b.arc_band(x,0,1.4,length,inside,outside,-10,190,finish,n=facets,bevel=.074)
        for i in range(start,len(b.v)):
            a,y,z=b.v[i]
            b.v[i]=(a-.623*(z-1.4),y,z)
    skin(16.414,9.137,2.32,2.764,'Black',20)
    for i in range(3):
        x=13.367+3.044*i
        skin(x,2.878,2.526,3.145-.049*i,'Lacquer' if i!=1 else 'Shade',8)
        skin(x+1.321,.299,2.809,3.193-.049*i,'Lacquer',8)


def cap(b):
    # Closed graphite baffle with three concentric rings of inset dimples.
    for x,w,r,mat in [(21.993,.932,2.68,'Black'),(22.848,1.313,2.951,'Porcelain'),
                      (23.446,.294,2.691,'Gunmetal'),(23.729,.405,2.648,'Black'),
                      (24.017,.397,2.417,'Collar'),(24.404,.689,2.329,'Facet'),
                      (24.685,.28,2.134,'Black')]:
        b.cyl(x,0,1.4,w,r,0.,mat,n=40,bevel=.11,segs=3)
    b.cyl(24.713,0,1.4,.574,2.324,2.079,'Black',n=40,bevel=.096,segs=2)
    for count,radius in [(1,0.),(6,.564),(12,1.131),(18,1.708)]:
        for i in range(count):
            theta=tau*(i+.5)/count
            y,z=radius*cos(theta),1.4+radius*sin(theta)
            b.cyl(24.821,y,z,.176,.274,.207,'Facet',n=8,bevel=.016,segs=1)
            b.cyl(24.817,y,z,.068,.216,0,'Black',n=8,bevel=.016,segs=1)
    for i in range(22):
        t=tau*i/22
        b.cyl(24.387,2.316*cos(t),1.4+2.316*sin(t),.079,.236,0.,'Black',
              n=12,axis='Y',rot=(t,0,0),bevel=.022)
    for s in (-1,1):
        fastener(b,22.863,s*2.891,1.48,.321)

def make_meshes():
    body,sleeve=[forge.GeoBuilder() for _ in SUFFIXES]
    mats=palette()
    frame(body)
    shell(body)
    shutter(sleeve)
    cap(body)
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
    sc.world = bpy.data.worlds.new('Tranquilizer studio')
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
            ('pickup',(-18,37,11),(9,0,-4.8),34,None),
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
    assert abs(max(v.x for v in pts)-25.)<.001
    lip=studio.bounds([v for v in pts if v.x>24.999])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(25.,0.,1.4)[i])<.01
    for x,z in ((0,-6.5),(1.,1.2),(12.,1.2)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    assert body.ray_cast(Vector((28,0,1.4)),Vector((-1,0,0)))[0].x > 24.79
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'TranquilizerBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'TranquilizerStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'TranquilizerSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'TranquilizerBaked.blend'),compress=True)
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
    print('Tranquilizer complete',flush=True)


if __name__=='__main__':
    main()
