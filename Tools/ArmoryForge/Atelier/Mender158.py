"""Build Mender r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Mender158'
STUDY = '--study' in sys.argv
ION=(.06301,1.,.49693)
GLOW='47ffbb'
SOCKETS=dict(grip_r=(1,0,-8),grip_l=(18,0,-5),muzzle=(43,0,1.15))
SUFFIXES=('','_Action','_Lower')


def palette():
    forge.MAT_DEFS.update({
        'Cell': ((.213,.692,.563),.129,.102,.246,(.364,.918,.77),1.7,(1,2,2),(.103,.648,.364),1.19,.012,'glass'),
        'Vein': ((.547,.936,.78),.382,.166,.239,(.71,.965,.853),2,(2,3,1),(.35,.968,.669),.748,.013,'glass'),
        'Mint': ((.59,1.,.864),.135,.175,.226,(.792,.991,.839),2,(1,1,1),(.38,1.,.733),1.292,.014,'glass'),
        'Tangerine': ((.996,.486,.116),.124,.27,.405,(.983,.706,.375),3,(2,7,2),(.84,.186,.017),.36,.047,'paint'),
        'Chalk': ((.848,.801,.696),.166,.234,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Bronze': ((.796,.495,.228),.69,.24,.42,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Chalk','Char','Coal','Satin'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats


def slide_tab(t):
    return Matrix.Translation((-3.3*t,0,0))


def handle(b):
    # Shared glove geometry. The root offset aligns this grip in the medic's
    # palm, independently of the Crew injector which shares the class.
    from Skip158 import handle as compact
    n=len(b.v)
    compact(b)
    b.v[n:]=[(x,y,z-.5) for x,y,z in b.v[n:]]
    b.prism_xz([(-5.77,-1.849),(-5.427,-.344),(-3.802,.937),(.314,.937),
                (-.443,-1.921)],-2.197,2.197,'Char',.238,3)
    b.prism_xz([(-5.54,-1.885),(-5.36,-1.17),(-3.832,-.57),(-2.12,-.57),
                (-2.856,-1.885)],2.037,2.611,'BlackRubber',.119,2)
    b.box(4.52,0,-1.282,8.465,3.383,1.534,'Coal',.216)
    b.prism_xz([(8.531,-.541),(8.531,-5.142),(9.973,-5.142),(12.688,-3.587),
                (12.688,-.541)],-1.397,1.397,'Char',.134)
    # The skirting bridge and ridged rubber palm rest are always stationary.
    b.prism_xz([(-1.8,-13.47),(13.1,-13.47),(15.8,-11.47),(21.6,-11.47),
                (21.6,-9.84),(15.2,-9.84),(12.7,-12.32),(-1.8,-12.32)],-1.21,1.21,'Char',.159,2)
    for s in (-1,1):
        b.box(6.06,1.21*s,-12.88,11.83,.144,.35,'DarkSteel',.059,2)
    b.prism_xz([(10.,-.92),(18.,-.55),(36.71,-4.82),(36.71,-7.24),
                (34.28,-9.56),(14.61,-9.56),(10.,-5.29)],-1.96,1.96,'Coal',.312,3)
    b.prism_xz([(13.85,-7.06),(14.55,-10.17),(16.42,-11.64),(32.7,-11.64),
                (34.91,-10.2),(35.62,-7.06)],-2.374,2.374,'BlackRubber',.401,3)
    for s in (-1,1):
        for i in range(15):
            x=15.875+1.29*i
            b.box(x,2.36*s,-9.21,.844,.286,3.901,'Black',.127,2,(0,-.285,0))
        b.box(24.478,2.17*s,-7.337,21.84,.351,.482,'Gunmetal',.086)
    for i in range(14):
        b.box(16.77+1.172*i,0,-11.61,.753,4.166,.173,'Black',.082,2)


def casing(b):
    # Tapered graphite arch and ivory cheek. Opening at the trigger and
    # the beam of daylight above the lower grip must stay clear.
    b.prism_xz([(-9.6,1.03),(-8.45,-.29),(-5.6,-1.42),(9.18,-1.42),
                (13.15,-6.29),(18.65,-6.29),(18.65,8.88),(3.22,8.88),(-8.33,5.435)],
               -2.827,2.827,'Coal',.512,3)
    b.prism_xz([(-8.95,4.25),(-7.6,6.12),(.6,9.338),(18.495,9.338),
                (19.174,8.47),(18.31,7.359),(1.2,7.359)],-2.53,2.53,'Char',.354,3)
    b.prism_xz([(-7.35,5.03),(-6.67,6.84),(.81,9.708),(13.95,9.708),
                (15.28,8.707),(.99,8.707)],-1.889,1.889,'Gunmetal',.172,2)
    for j in range(5):
        b.box(1.998+2.175*j,0,9.706,.633,2.577,.161,'Black',.071)
    b.box(-2.341,0,8.56,3.79,2.227,.432,'Coal',.182,3,(0,-.35,0))
    b.box(-2.392,0,8.809,2.782,1.55,.254,'Satin',.1,2,(0,-.35,0))
    for j in range(5):
        b.box(-3.256+.417*j,0,8.629+.152*j,.116,1.07,.109,'Char',.041,1,(0,-.35,0))
    edge=[(-4.913,1.364),(-4.53,4.206),(-.563,6.31),(12.62,6.31),
          (15.06,4.042),(17.72,.003),(15.65,-3.9),(12.01,-4.25),(8.586,1.235)]
    for s in (-1,1):
        b.prism_xz(edge,2.232*s,3.44*s,'Char',.32,3)
        b.prism_xz([(.5+(x-.5)*.967,1+(z-1)*.939) for x,z in edge],
                   3.219*s,3.989*s,'Chalk',.213,3)
        for x in (5.2,7.3):
            b.prism_xz([(x,5.93),(x+1.527,5.93),(x+3.728,1.678),(x+2.201,1.678)],
                       3.939*s,4.034*s,'Tangerine',.025,1)
        for x,z in ((-2.825,3.221),(11.747,4.88),(13.682,-2.769)):
            fastener(b,x,3.982*s,z,.422)
        b.box(5.151,2.889*s,7.055,7.33,.572,1.235,'Black',.164,3)
        b.box(5.151,3.166*s,7.055,5.51,.319,.751,'Gunmetal',.126)
        b.box(5.151,3.321*s,7.055,4.928,.19,.526,'Mint',.074,2)
        b.box(-6.266,2.607*s,2.965,2.458,.766,4.351,'DarkSteel',.183,3,(0,.138,0))
        fastener(b,-6.629,s*2.965,3.82,.398)
    # Sole live material is the annular readout. The feed guides have
    # fixed emission baked into the same atlas as the dark metal.
    for x,w,r,inner,m in [(-8.561,3.127,3.695,0,'Char'),(-9.872,1.496,3.343,0,'Gunmetal'),
                          (-10.24,1.04,3.014,0,'Coal'),(-10.639,.497,2.722,0,'Black'),
                          (-10.835,.376,2.477,1.944,'Ion'),(-10.889,.33,1.771,0,'DarkSteel'),
                          (-11.,.209,1.61,0,'Coal')]:
        b.cyl(x,0,2.93,w,r,inner,m,48 if inner else 28,bevel=.082,segs=2)
    b.cyl(-9.344,0,2.93,1.626,4.027,0,'Coal',8,phase=.3927,bevel=.21,segs=3)
    b.cyl(-9.953,0,2.93,.38,3.811,0,'Char',8,phase=.3927,bevel=.121,segs=2)


def cartridge(b,z):
    # Glazed inserts use real ribbing, a darker center and pale specular
    # shoulders. Avoid stacked transparent surfaces and sorting artifacts.
    for x,w,r,inner,m in [(27.12,24.91,2.9,0,'Cell'),(16.285,4.561,3.365,0,'Char'),
                          (18.333,.845,3.261,0,'Gunmetal'),(18.872,.539,3.192,0,'Coal'),
                          (38.74,.646,3.011,0,'DarkSteel'),(39.982,2.056,3.223,0,'Char'),
                          (40.818,1.426,3.491,0,'Coal'),(41.703,.716,3.018,0,'Gunmetal'),
                          (42.18,1.31,2.724,0,'Char')]:
        b.cyl(x,0,z,w,r,inner,m,n=20,bevel=.096,segs=2)
    for x in (20.37,25.21,30.148,35.27,37.928):
        b.cyl(x,0,z,.228,2.948,2.809,'Vein',n=20,bevel=.039)
    for i in (-1,1):
        b.box(28.88,1.587*i,z+2.31,19.915,.247,.341,'Mint',.084,2)
        b.box(28.88,2.286*i,z-1.852,19.915,.287,.259,'Vein',.084,2)
        b.box(20.48,2.861*i,z,12.078,.664,2.916,'Char',.173,2)
        b.box(20.48,3.2*i,z,11.738,.444,2.452,'Black',.155,2)
        b.box(20.48,3.404*i,z,11.426,.239,1.452,'Gunmetal',.079,2)
    b.box(22.496,0,z+3.206,10.467,3.376,1.084,'Char',.196,2)
    b.box(25.,0,z+3.31,5.758,2.017,1.038,'Gunmetal',.144,2)
    b.box(41.01,0,z,2.396,4.117,7.381,'Coal',.46,3)
    b.box(42.142,0,z,1.58,3.961,6.761,'Gunmetal',.314,3)
    b.box(42.718,0,z,.454,3.428,5.722,'Black',.182,3)
    b.box(42.918,0,z,.128,2.817,3.284,'DarkSteel',.042,2)
    b.box(42.956,0,z,.088,2.441,2.918,'Coal',.034,1)


def tab(a,z):
    a.box(23.276,3.863,z,7.427,.489,2.146,'Char',.17,3)
    a.box(23.517,4.092,z,6.747,.275,1.826,'Gunmetal',.105,2)
    a.box(23.683,4.232,z,5.81,.217,1.507,'Satin',.092,2)
    # Opposed bevels produce alternating rows of diagonal grip cuts.
    for i in range(14):
        a.box(21.186+.376*i,4.326,z,.17,.109,1.228,'DarkSteel',.035,1,(0,.301,0))
    a.box(20.052,4.105,z,.325,.191,1.519,'Tangerine',.081,2)


def make_meshes():
    body,upper,lower=[forge.GeoBuilder() for _ in SUFFIXES]
    handle(body)
    casing(body)
    for z,block in ((5.45,upper),(-3.15,lower)):
        cartridge(body,z)
        tab(block,z)
    # The launch cue uses a fixed throat between the two feed windows.
    body.cyl(41.841,0,1.15,1.556,1.216,.731,'Char',24,bevel=.134,segs=2)
    body.cyl(42.581,0,1.15,.838,1.009,.679,'Gunmetal',24,bevel=.103,segs=2)
    body.cyl(41.514,0,1.15,.894,.862,0,'Black',24,bevel=.122,segs=2)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((body,upper,lower),SUFFIXES)]


def camera_basis(alternate=True):
    pitch,yaw,roll=(-4.1,-16.,-6.5) if alternate else (2.15,-4.,-7.)
    turn=Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((54.,-19.3,-14.3)) if alternate else Vector((56.,-19.6,-13.15))
    inverse=turn.transposed()
    return inverse@(-mount)/.98,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('Mender studio')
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
            ('side',(16,145,-2),(16,0,-2),0,60),
            ('pickup',(-34,58,18),(17,0,-3.7),40,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,52),
            ('rear',(-79,0,-1),(0,0,-1),0,52),
            ('opposite',(16,-140,-2),(16,0,-2),0,60),
            ('glance',(-65,47,17),(14,0,-1),37,None),
            ('detail',(-4,33,17),(11,0,2.8),39,None),
            ('lower',(-4,33,17),(11,0,2.8),39,None),
            ('pulse',(-4,33,17),(11,0,2.8),39,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = slide_tab(1. if active else 0.)
        objs[2].matrix_world=slide_tab(1. if key=='lower' else 0.)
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
    objs[2].matrix_world = Matrix.Identity(4)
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

    (pts,ts),(ap,af),(mp,mf)=pieces[:3]
    body=BVHTree.FromPolygons(pts,ts,all_triangles=True)
    for xyz,faces in pieces[:3]:
        print('connectivity',len(faces),flush=True)
        connected(faces,xyz,BVHTree.FromPolygons(xyz,faces,all_triangles=True))
    assert abs(max(v.x for v in pts)-43.)<.001
    lip=studio.bounds([v for v in pts if v.x>42.999])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(43.,0.,1.15)[i])<.01
    for x,z in ((1,-8),(18,-5),(31.,-8.5)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    assert max(v.z for v in mp)<min(v.z for v in ap)
    gap=10.
    for j,(xyz,faces) in enumerate(pieces[1:]):
        for i in range(105):
            turn=slide_tab(i/104.)
            vs=[turn@v for v in xyz]
            moving=BVHTree.FromPolygons(vs,faces,all_triangles=True)
            hits=body.overlap(moving)
            assert not hits,('tab collision',j,i,pts[ts[hits[0][0]][0]],vs[faces[hits[0][1]][0]])
            if i%4==0:gap=min(gap,min(body.find_nearest(v)[-1] for v in vs))
    assert gap>.06,gap
    print('tab clearance',gap,flush=True)
    return dict(meshes=report,tab_gap_cm=gap,tab_samples_each=105,lip=lip)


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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'MenderBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'MenderStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'MenderSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'MenderBaked.blend'),compress=True)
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
    print('Mender complete',flush=True)


if __name__=='__main__':
    main()
