"""CrewConc r01 Relay jump prop. Run in background Blender with MA_ATELIER set.
--study previews the source. --audit validates a fresh FBX read.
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
from Vortex158 import connected

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'CrewConc158'
STUDY = '--study' in sys.argv
ION=(.015,.805,1.)
GLOW='21e8ff'
SUFFIXES=('',)


def palette():
    forge.MAT_DEFS.update({
        'Petrol': ((.084,.307,.416),.475,.181,.368,(.432,.637,.721),3.37,(2,3,1),(0,0,0),0,.056,'paint'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Chalk': ((.945,.94,.898),.219,.336,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Bronze': ((.77,.583,.349),.715,.297,.42,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.197,.211,.232),.102,.484,.607,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Copper': ((.903,.494,.225),.752,.176,.348,(.674,.413,.339),3.9,(3,2,7),(0,0,0),0,.07,'metal'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Chalk','Char','Coal','Satin','Petrol','Collar'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats



def shell(b):
    # Preserve the legacy vertical centerline and footprint. Rounded end
    # profiles are uninterrupted around Z so the prop reads while tumbling.
    def cap(profile,m):
        start=len(b.v)
        b.loft_x([(z,[(r*cos(i*tau/48),r*sin(i*tau/48)) for i in range(48)]) for z,r in profile],m,0.)
        b.v[start:]=[(u,v,z) for z,u,v in b.v[start:]]
    cap([(-6.,.67),(-5.919,1.279),(-5.701,1.923),(-5.341,2.586),(-4.933,3.012),
         (-4.349,3.45),(-3.782,3.648),(-3.26,3.689),(2.873,3.61),(3.219,3.545),
         (3.481,3.281),(4.284,2.889),(4.462,2.595)],'Petrol')
    for s in (-1,1):
        for z,h,r,m,bev in [
                (1.055,.518,4.82,'Char',.099),(1.367,.216,4.544,'Gunmetal',.06),
                (1.549,.265,4.341,'Black',.079),(2.08,1.064,4.235,'Ion',.147),
                (2.633,.221,4.144,'Facet',.063),(2.89,.413,4.063,'Black',.107),
                (3.143,.226,3.861,'Char',.059),(3.342,.232,3.836,'Gunmetal',.081),
                (3.397,.087,3.824,'Satin',.031)]:
            b.cyl(0,0,z*s,h,r,0.,m,n=48,axis='Z',bevel=bev,segs=2)
    b.cyl(0,0,-5.93,.127,1.035,0.,'Black',n=32,axis='Z',bevel=.045)
    b.cyl(0,0,4.44,.176,2.692,0.,'Black',n=40,axis='Z',bevel=.058)
    b.cyl(0,0,4.703,.574,2.079,0.,'Satin',n=40,axis='Z',bevel=.157,segs=3,r_outer2=1.763)
    b.cyl(0,0,4.943,.174,1.568,0.,'Collar',n=40,axis='Z',bevel=.084,segs=2)
    for i in range(8):
        t=i*tau/8
        b.box(3.299*cos(t),3.299*sin(t),-4.426,.297,.63,1.044,
              'Char',.109,2,(0,.492,t))


def tread(b):
    # Four repeats mean the double white arrow is always seen from
    # playable oblique angles, including the reverse view.
    b.cyl(0,0,0,1.978,4.492,0,'Black',n=48,axis='Z',bevel=.119,segs=2)
    def tile(path,a,lo,hi,mat,r):
        start=len(b.v)
        b.prism_xz(path,lo,hi,mat,r,2)
        for i in range(start,len(b.v)):
            x,y,z=b.v[i]
            t=a-x/4.76
            b.v[i]=(y*cos(t),y*sin(t),z)
    for j in range(4):
        a=j*tau/4
        tile([(-1.27,-.053),(-1.033,.785),(1.033,.785),(1.27,-.053),
              (1.033,-.782),(-1.033,-.782)],a,4.3,4.738,'Coal',.07)
        for h in (-.323,.314):
            tile([(-.852,h-.328),(0,h+.082),(.852,h-.328),(.852,h+.018),
                  (0,h+.449),(-.852,h+.018)],a,4.603,4.817,'Chalk',.036)
        for sign in (-1,1):
            for k in range(2):
                c=1.883+1.14*k
                tile([((c+d)*sign,z) for d,z in [
                    (-.657,.726),(.339,.726),(.515,0.),(.339,-.726),
                    (-.657,-.726),(-.451,0.)]],a,4.303,4.781,'Coal',.056)
        tile([(3.46,.716),(4.08,.716),(3.947,0.),(4.08,-.716),
              (3.46,-.716),(3.579,0.)],a,4.316,4.781,'Coal',.049)


def arch(b):
    # The short blackened arch retains a visible strip of daylight above
    # the power bands. Its graphite face is framed by titanium returns.
    b.box(.219,0,5.212,2.255,1.381,1.067,'Black',.226,3)
    b.box(.002,0,5.724,3.456,1.544,.873,'Char',.167,3,(0,.074,0))
    outline=[(.876,5.645),(.927,6.374),(2.339,6.219),(3.437,5.863),(4.505,5.246),
             (5.097,4.643),(5.363,3.757),(5.46364,2.106),(5.46364,-.42),
             (4.931,-.42),(4.931,1.71),(4.781,3.084),(4.624,3.649),
             (4.314,4.273),(3.127,5.069),(2.294,5.4)]
    b.prism_xz(outline,-.872,.872,'Char',.103,3)
    for s in (-1,1):
        channel=[(1.074,5.707),(1.119,6.179),(2.291,6.066),(3.333,5.713),
                 (4.359,5.116),(4.936,4.544),(5.203,3.71),(5.341,2.123),
                 (5.341,-.216),(5.057,-.216),(5.057,1.711),(4.931,3.103),
                 (4.765,3.721),(4.441,4.387),(3.195,5.211),(2.351,5.548)]
        b.prism_xz(channel,.735*s,.936*s,'Gunmetal',.064,2)
    b.box(5.379,0,1.377,.163,1.209,3.217,'Coal',.072,2)
    b.box(-1.229,0,5.852,.707,1.657,.961,'Copper',.137,3,(0,.069,0))
    b.cyl(-1.451,0,5.636,1.928,.463,0.,'Copper',n=24,axis='Y',bevel=.086,segs=2)
    b.cyl(-1.451,0,5.636,2.013,.271,0.,'Char',n=24,axis='Y',bevel=.082,segs=2)
    # Open circular silhouette on the opposite shoulder.
    start=len(b.v)
    b.cyl(-2.688,.453,4.841,.26,1.559,1.312,'Satin',n=40,axis='Y',bevel=.092,segs=3)
    for i in range(start,len(b.v)):
        x,y,z=b.v[i]
        b.v[i]=(x,y+.293*(x+2.688),z)


def make_meshes():
    b=forge.GeoBuilder()
    shell(b)
    tread(b)
    arch(b)
    return [b.to_object('SM_'+NAME,palette())]


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('CrewConc studio')
    sc.world.color = (.044,.068,.115)
    sc.cycles.use_denoising = True
    sc.cycles.samples = 6 if STUDY else 18
    for eye,size,power,rgb in [
            ((35,36,47),37,5100,(1.,.9,.81)), ((27,-35,21),30,5200,(.64,.82,1.)),
            ((-35,16,14),23,7200,(.96,.98,1.)), ((13,18,-48),27,13000,(.82,.93,1.)),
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

    for key,eye,size in [
            ('side',(0,-100,.1),16.), ('front',(-96,0,0),16.), ('rear',(96,0,0),16.),
            ('pickup',(19,-65,22),16.4),('glance',(-45,63,24),16.),
            ('play',(16,-65,16),48.), ('pulse',(16,-65,16),48.),
            ('distant',(21,72,25),98.),('detail',(34,108,34),16.)]:
        if STUDY and key not in ('side','play','pickup','rear'):
            continue
        level.default_value = 4.5 if key=='pulse' else 1.45
        forge.point_camera(cam,eye,(0,0,.2),0,max(27.,size) if key!="detail" else size)
        sc.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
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

    pts,ts=pieces[0]
    connected(ts,pts,BVHTree.FromPolygons(pts,ts,all_triangles=True))
    np.testing.assert_allclose(studio.bounds(pts),[[-4.82,-4.82,-6.],[5.46364,4.82,6.4]],atol=.006)
    luminous=[mesh.vertices[i].co for p in mesh.polygons if mats[p.material_index]=='Ion' for i in p.vertices]
    assert min(abs(v.z) for v in luminous)>1.4
    assert min(v.z for v in luminous)<-2.5 and max(v.z for v in luminous)>2.5
    return dict(meshes=report,ion_spans=studio.bounds(luminous))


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
    (ROOT/'roundtrip.json').write_text(json.dumps(report,indent=2))
    return report

def bake(objs):
    # The shared helper writes to a byte-backed Blender image. Its pixels
    # setter stores raw byte values, but Cycles provides scene-linear data.
    # Encode color passes once. ORM and DirectX normals stay untouched.
    write = forge.save_image_array
    bake_pass = forge.bake_pass_to_array
    def padded_pass(*args, **kwargs):
        kwargs['margin'] = 5
        return bake_pass(*args, **kwargs)
    def write_color(rgb, path, colorspace='sRGB'):
        if colorspace=='sRGB':
            rgb = np.clip(rgb, 0., 1.)
            rgb = np.where(rgb<=.0031308, 12.92*rgb, 1.055*rgb**(1/2.4)-.055)
        write(rgb, path, colorspace)
    forge.save_image_array = write_color
    forge.bake_pass_to_array = padded_pass
    try:
        return forge.bake_weapon_pbr(NAME,objs,ROOT/'textures',res=2048,samples=12)
    finally:
        forge.save_image_array = write
        forge.bake_pass_to_array = bake_pass


def main():
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'CrewConcBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewConcStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.003)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewConcSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewConcBaked.blend'),compress=True)
    if "--fast" not in sys.argv:render(objs,folder)
    result = audit()
    rig = dict(id=NAME,ion=ION)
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
    print('CrewConc complete',flush=True)


if __name__=='__main__':
    main()
