"""SaltFlash r01 Modern Strike equipment. Run in background Blender with MA_ATELIER set.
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
NAME = 'SaltFlash158'
STUDY = '--study' in sys.argv
ION=(1.,.27,.035)
GLOW='ff8e35'
SUFFIXES=('',)


def palette():
    forge.MAT_DEFS.update({
        'Amber': ((.526,.292,.063),.374,.15,.22,(.753,.337,.066),4.1,(4,5,5),(0,0,0),0,.025,'metal'),
        'Enamel': ((.913,.917,.947),.062,.362,.48,(.946,.946,.967),4.1,(4,5,5),(0,0,0),0,.025,'cast'),
        'Cobalt': ((.115,.222,.502),.274,.341,.51,(.432,.637,.721),3.37,(4,5,5),(0,0,0),0,.121,'cast'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.327,.321,.314),.52,.287,.451,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.209,.222,.246),.451,.322,.433,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Steel': ((.438,.436,.412),.682,.29,.415,(.636,.627,.607),4.33,(2,4,3),(0,0,0),0,.136,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Steel','Char','Coal','Satin','Cobalt','Facet'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats




def shell(b):
    # Hexagonal end caps around a graphite barrel, using the original
    # gallery silhouette and the ground contact plane of the game prop.
    def hexagon(z,h,mat,rx,ry,r2=1.):
        start=len(b.v)
        b.cyl(0,0,z,h,2.848,0,mat,n=6,axis='Z',bevel=.069,segs=2,
              phase=radians(11.),r_outer2=2.848*r2)
        x0=max(abs(p[0]) for p in b.v[start:])
        y0=max(abs(p[1]) for p in b.v[start:])
        for i in range(start,len(b.v)):
            x,y,t=b.v[i]
            b.v[i]=(x*rx/x0,y*ry/y0,t)
    hexagon(.452,.904,'Char',2.71,2.8379)
    hexagon(9.926,.912,'Char',2.71,2.8379)
    hexagon(10.71,.76,'Facet',2.663,2.79,.386)
    b.cyl(0,0,5.18,9.148,2.365,0,'Coal',n=64,axis='Z',bevel=.079,segs=2)
    for z in (.965,9.425):
        b.cyl(0,0,z,.157,2.39,2.224,'Black',n=48,axis='Z',bevel=.039,segs=1)
    b.cyl(0,0,5.21,1.582,2.431,2.227,'Facet',n=64,axis='Z',bevel=.046,segs=2)
    b.cyl(0,0,5.21,1.474,2.467,2.243,'Cobalt',n=64,axis='Z',bevel=.039,segs=1)
    # Staggered amber lenses on a dark seat. The four highlighted
    # windows share a light instance, the other glass stays unlit.
    for z,pair in ((1.97,False),(3.403,True),(6.951,False),(8.382,True)):
        for j in range(8):
            t=radians(11.25+(22.5 if pair else 0.)+45.*j)
            def lens(d,w,r,inner,material,bevel):
                b.cyl(d*sin(t),-d*cos(t),z,w,r,inner,material,n=18,axis='Y',
                      rot=(0.,0.,t),bevel=bevel,segs=1)
            # Leave the narrow service side free beneath the keeper.
            if sin(t)>.91:continue
            lens(2.351,.198,.497,.386,'Char',.028)
            lens(2.371,.102,.415,0,'Black',.026)
            live=pair and j in (0,7)
            lens(2.398,.074,.329,0,'Amber',.025)
            if live:lens(2.429,.047,.235,0,'Ion',.012)


def badge(b):
    # White enamel is part of the bake. The star must stay pale even
    # when the glass is dark.
    start=len(b.v)
    b.prism_xz([(0.,.561),(.141,.153),(.602,0.),(.141,-.153),
                (0.,-.561),(-.141,-.153),(-.602,0.),(-.141,.153)],
               -2.505,-2.316,'Enamel',.023,1)
    for i in range(start,len(b.v)):
        x,y,z=b.v[i]
        t=radians(11.25)
        y+=.164*x*x
        b.v[i]=(x*cos(t)-y*sin(t),x*sin(t)+y*cos(t),z+5.21)


def cap(b):
    outline=[(-.756,12.764),(-.756,13.03875),(.667,13.03875),(1.12,12.867),
             (1.353,12.645),(2.325,11.03),(2.941,10.393),(3.096,10.012),
             (3.096,3.155),(2.843,3.155),(2.843,9.948),(2.695,10.252),
             (2.102,10.853),(1.096,12.462),(.724,12.736)]
    b.prism_xz(outline,-.702,.702,'Steel',.072,2)
    b.box(.019,0,11.732,1.684,1.675,1.855,'Char',.137,3)
    b.box(-.093,-.1,12.115,1.421,1.616,1.329,'Facet',.113,3)
    b.box(.009,-.897,12.358,.468,.407,.475,'Steel',.102,2)
    b.cyl(3.052,0,3.714,.141,.243,0,'Char',n=24,bevel=.037,segs=2)
    # Oblique loop with an opening visible above the cap at the play angle.
    n=len(b.v)
    b.cyl(.009,-1.081,11.478,.203,.96,.757,'Satin',n=44,axis='Y',bevel=.073,segs=2)
    for i in range(n,len(b.v)):
        x,y,z=b.v[i]
        b.v[i]=(x,y-.648*(12.326-z),z)


def make_meshes():
    b=forge.GeoBuilder()
    shell(b)
    badge(b)
    cap(b)
    return [b.to_object('SM_'+NAME,palette())]


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('SaltFlash studio')
    sc.world.color = (.044,.068,.115)
    sc.cycles.use_denoising = True
    sc.cycles.samples = 6 if STUDY else 18
    for eye,size,power,rgb in [
            ((35,-36,47),37,5100,(1.,.9,.81)), ((27,35,21),30,5200,(.64,.82,1.)),
            ((-35,-16,14),23,7200,(.96,.98,1.)), ((13,18,-48),27,13000,(.82,.93,1.)),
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
            ('side',(0,-100,.1),27.5), ('front',(-96,0,0),27.5), ('rear',(96,0,0),27.5),
            ('pickup',(19,-65,21),27.5),('glance',(-45,63,24),27.5),
            ('play',(16,-65,21),48.), ('ground',(28,-61,27),39.),('pulse',(16,-65,21),48.),
            ('distant',(21,-72,25),98.),('detail',(34,-108,34),27.5)]:
        if STUDY and key not in ('side','play','pickup','ground'):
            continue
        level.default_value = 4.3 if key=='pulse' else .1
        if key=='ground':
            bpy.ops.mesh.primitive_plane_add(size=390,location=(0,0,0))
            floor=bpy.context.object
            mat=bpy.data.materials.new('Test surface')
            mat.diffuse_color=(.117,.142,.151,1.)
            floor.data.materials.append(mat)
        forge.point_camera(cam,eye,(0,0,6.52),0,size)
        sc.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
        if key=='ground':
            bpy.data.objects.remove(floor,do_unlink=True)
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
    np.testing.assert_allclose(studio.bounds(pts),[[-2.71,-2.8379,0.],[3.1225,2.8379,13.03875]],atol=.006)
    luminous=[mesh.vertices[i].co for p in mesh.polygons if mats[p.material_index]=='Ion' for i in p.vertices]
    assert min(v.z for v in luminous)>3.1 and max(v.z for v in luminous)<8.66
    assert max(v.y for v in luminous)<-1.78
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'SaltFlashBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SaltFlashStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SaltFlashSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SaltFlashBaked.blend'),compress=True)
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
    print('SaltFlash complete',flush=True)


if __name__=='__main__':
    main()
