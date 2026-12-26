"""CrewEMP r01 Relay gadget. Run in background Blender with MA_ATELIER set.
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
NAME = 'CrewEMP158'
STUDY = '--study' in sys.argv
ION=(.243,.722,1.)
GLOW='87ddff'
SUFFIXES=('',)


def palette():
    forge.MAT_DEFS.update({
        'Petrol': ((.134,.326,.354),.538,.223,.467,(.432,.637,.721),3.37,(4,5,5),(0,0,0),0,.121,'cast'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Chalk': ((.945,.94,.898),.219,.336,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Bronze': ((.77,.583,.349),.715,.297,.42,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Copper': ((.979,.552,.277),.693,.209,.366,(.674,.413,.339),3.9,(3,2,7),(0,0,0),0,.07,'metal'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Copper','Char','Coal','Satin','Petrol','Collar'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats




def shell(b):
    # Teal enamel cuffs over a dark recess, with the light caught by six
    # rolled copper ribs. Only the raised lightning mark uses the Ion slot.
    def ring(z,h,r,inner,mat,bevel,**options):
        b.cyl(0,0,z,h,r,inner,mat,n=48,axis='Z',bevel=bevel,segs=2,**options)
    ring(-.917,11.957,3.617,0,'Coal',.152)
    for h,z in [(2.522,3.082),(2.427,-5.472)]:
        ring(z,h,4.126,3.348,'Petrol',.115)
    for z in (-4.179,1.87):
        ring(z,.52,4.188,3.338,'Char',.102)
        ring(z,.274,4.203,4.015,'Satin',.062)
    for i in range(6):
        z=-3.452+.917*i
        ring(z,.664,4.079,3.392,'Copper',.16)
    # Raised bumpers, spaced in thirds, with the foremost pad centered
    # just left of the badge in the equipment gallery.
    for azimuth in (-87.,33.,153.):
        phi=radians(azimuth)
        for r,w,d,h,mat in ((4.022,.712,.931,7.346,'Black'),(4.182,.472,.812,7.232,'Char'),
                            (4.382,.095,.486,6.971,'Facet')):
            b.box(r*cos(phi),r*sin(phi),-1.173,w,d,h,mat,min(.158,w*.344),2,(0,0,phi))
    # Graphite foot and shoulders. The footprint and silhouette remain
    # registered to the original gallery origin.
    ring(-6.917,.786,4.44146,0,'Coal',.132)
    ring(-6.591,.195,4.328,3.869,'Char',.062)
    ring(4.422,.663,4.337,0,'Coal',.137)
    ring(4.836,.536,4.216,0,'Char',.116,r_outer2=3.42)
    ring(5.241,.446,2.632,0,'Black',.092)
    ring(5.364,.311,2.61,2.321,'Satin',.086)
    ring(5.672,.582,2.125,0,'Coal',.134,r_outer2=1.933)


def glyph(b):
    # Small contrasting rim around a single blue-white state mark.
    centered=Matrix.Translation((0,0,3.101))
    plane=Matrix.Rotation(radians(18.),4,'Z') @ centered
    shape=[(.137,.754),(.554,.792),(.138,.197),(.615,.201),
           (-.441,-.918),(-.217,-.137),(-.621,-.18)]
    for scale,start,end,mat,bevel in [(1.174,-4.194,-3.94,'Black',.046),
                                       (1.088,-4.243,-4.11,'Bronze',.031),
                                       (.952,-4.294,-4.172,'Ion',.027)]:
        b.prism_xz([(x*scale,z*scale) for x,z in shape],start,end,mat,bevel,1,plane)


def make_meshes():
    # The shared crew cap keeps matching field hardware across equipment.
    from CrewConc158 import arch
    b=forge.GeoBuilder()
    shell(b)
    glyph(b)
    n=len(b.v)
    arch(b)
    b.v[n:]=[(x,y,z+.73) for x,y,z in b.v[n:]]
    return [b.to_object('SM_'+NAME,palette())]


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('CrewEMP studio')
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
        if STUDY and key not in ('side','play','pickup','rear'):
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
    np.testing.assert_allclose(studio.bounds(pts),[[-4.44146,-4.44146,-7.31],[5.46364,4.44146,7.13]],atol=.006)
    luminous=[mesh.vertices[i].co for p in mesh.polygons if mats[p.material_index]=='Ion' for i in p.vertices]
    assert min(v.z for v in luminous)>2.1 and max(v.z for v in luminous)<4.12
    assert max(v.y for v in luminous)<-3.75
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'CrewEMPBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewEMPStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewEMPSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewEMPBaked.blend'),compress=True)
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
    print('CrewEMP complete',flush=True)


if __name__=='__main__':
    main()
