"""CrewNapalm r01 Relay gadget. Run in background Blender with MA_ATELIER set.
--study previews the source. --audit validates a fresh FBX read.
"""
import json
import os
from math import radians, sin, cos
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
NAME = 'CrewNapalm158'
STUDY = '--study' in sys.argv
ION=(1.,.256,.012)
GLOW='ff8a1d'
SUFFIXES=('',)


def palette():
    forge.MAT_DEFS.update({
        'Petrol': ((.134,.326,.354),.538,.223,.467,(.432,.637,.721),3.37,(4,5,5),(0,0,0),0,.121,'cast'),
        'Facet': ((.314,.323,.353),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Ember': ((.754,.178,.117),.22,.268,.517,(.942,.562,.452),4.71,(2,2,2),(0,0,0),0,.068,'paint'),
        'Bronze': ((.77,.583,.349),.715,.297,.42,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.734,.717,.698),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Copper': ((.979,.552,.277),.693,.209,.366,(.674,.413,.339),3.9,(3,2,7),(0,0,0),0,.07,'metal'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Copper','Char','Coal','Satin','Petrol','Ember'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.92
    return mats




def shell(b):
    def ring(z,h,r,ri,material,bevel,n=48,steps=1,**kw):
        b.cyl(0,0,z,h,r,ri,material,n=n,axis='Z',bevel=bevel,segs=steps,**kw)
    # Tapered graphite foot with red ceramic extending above the ribs.
    ring(-1.417,8.836,3.149,0,'Coal',.193)
    ring(-6.406,1.408,3.061,0,'Coal',.119,steps=3,r_outer2=3.684)
    ring(-5.871,.213,3.721,3.449,'Char',.056)
    ring(-5.118,1.283,3.651,2.883,'Ember',.163,steps=3,r_outer2=3.849)
    ring(2.723,2.161,3.782,0,'Ember',.381,steps=4,r_outer2=2.545)
    ring(3.812,.774,2.588,0,'Coal',.141,steps=2)
    ring(3.947,.586,2.672,2.225,'Satin',.094)
    ring(4.469,.991,2.227,0,'Black',.102,r_outer2=2.123)
    ring(4.739,.471,2.138,1.865,'Facet',.108)
    ring(5.17,.638,1.481,0,'Coal',.105)
    # The twin strips in each collar merge at play distance.
    ring(-1.46,5.158,3.671,2.986,'Petrol',.103)
    for z in (-4.31,1.39):
        ring(z,.791,3.798,3.061,'Black',.072)
        for s in (-1.,1.):
            ring(z+s*.327,.161,3.96,3.623,'Facet',.046)
            ring(z+s*.096,.174,3.901,3.63,'Ion',.035)
    # Leave a negative-space panel on the facing quadrant.
    for i in range(4):
        z=-3.231+i*1.181
        b.arc_band(0,0,z,.422,3.451,3.96,211.,509.,'Petrol',n=48,bevel=.117,axis='Z')
        b.arc_band(0,0,z+.079,.18,3.761,3.907,210.,510.,'Facet',n=48,bevel=.051,axis='Z')


def glyph(b):
    # Two enamel tongues with a deliberate countershape between them.
    shapes=[
        [(-.39,-2.05),(-.86,-1.71),(-1.19,-1.31),(-1.38,-.87),
         (-1.407,-.47),(-1.316,.003),(-1.024,.542),(-.838,.788),
         (-.94,.341),(-.905,-.016),(-.78,-.204),(-.688,.197),
         (-.497,.51),(-.115,.962),(.042,1.243),(.097,1.569),
         (.012,2.09),(.376,1.696),(.569,1.313),(.611,.953),
         (.536,.613),(.318,.313),(-.115,-.02),(-.46,-.346),
         (-.624,-.614),(-.737,-.935),(-.725,-1.31),(-.605,-1.704)],
        [(.177,-2.057),(.102,-1.706),(.166,-1.409),(.355,-.986),
         (.27,-.937),(-.105,-1.162),(-.039,-.811),(.187,-.472),
         (.574,-.029),(.866,.453),(.974,.858),(1.168,.448),
         (1.255,.047),(1.173,-.343),(1.431,-.155),(1.402,-.641),
         (1.249,-1.008),(.971,-1.299),(.466,-1.626)]]
    for shape in shapes:
        k=len(b.v)
        b.prism_xz(shape,-3.82,-3.457,'Ion',.036,1)
        for i in range(k,len(b.v)):
            x,y,z=b.v[i]
            b.v[i]=(x,y+.064*x*x,z-1.46)


def make_meshes():
    # The shared crew cap keeps matching field hardware across equipment.
    from CrewConc158 import arch
    b=forge.GeoBuilder()
    shell(b)
    glyph(b)
    n=len(b.v)
    arch(b)
    b.v[n:]=[(x+.149752*max(0.,-x-1.73)/2.517,y,z+.41) for x,y,z in b.v[n:]]
    return [b.to_object('SM_'+NAME,palette())]


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('CrewNapalm studio')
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
            ('side',(0,-100,.1),31.), ('front',(-96,0,0),31.), ('rear',(96,0,0),31.),
            ('pickup',(19,-65,22),31.),('glance',(-45,63,24),31.),
            ('play',(16,-65,16),48.), ('pulse',(16,-65,16),48.),
            ('distant',(21,-72,25),98.),('detail',(34,-108,34),31.)]:
        if STUDY and key not in ('side','play','pickup'):
            continue
        level.default_value = 6.2 if key=='pulse' else .21
        forge.point_camera(cam,eye,(0,0,-.09),0,size)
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
    np.testing.assert_allclose(studio.bounds(pts),[[-4.097248,-3.96,-7.11],[5.46364,3.96,6.81]],atol=.006)
    luminous=[mesh.vertices[i].co for p in mesh.polygons if mats[p.material_index]=='Ion' for i in p.vertices]
    flame=[v for v in luminous if -3.92<v.z<1.0]
    assert min(v.z for v in flame)<-3.33 and max(v.z for v in flame)>.46
    assert max(v.y for v in flame)<-3.12
    for z in (-4.31,1.39):
        for dz in (-.096,.096):
            assert any(abs(v.z-z-dz)<.087 for v in luminous)
    assert all(abs(v.z+4.31)<.21 or abs(v.z-1.39)<.21 or v.y<-3.12 for v in luminous)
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'CrewNapalmBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewNapalmStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewNapalmSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewNapalmBaked.blend'),compress=True)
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
    print('CrewNapalm complete',flush=True)


if __name__=='__main__':
    main()
