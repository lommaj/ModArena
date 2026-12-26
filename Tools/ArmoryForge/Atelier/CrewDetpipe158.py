"""CrewDetpipe r01 Relay gadget. Run in background Blender with MA_ATELIER set.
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
NAME = 'CrewDetpipe158'
STUDY = '--study' in sys.argv
ION=(.015,.805,1.)
GLOW='21e8ff'
SUFFIXES=('',)


def palette():
    forge.MAT_DEFS.update({
        'Petrol': ((.094,.301,.358),.538,.223,.467,(.432,.637,.721),3.37,(4,5,5),(0,0,0),0,.121,'cast'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Chalk': ((.945,.94,.898),.219,.336,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Bronze': ((.77,.583,.349),.715,.297,.42,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Copper': ((.823,.589,.311),.693,.209,.366,(.674,.413,.339),3.9,(3,2,7),(0,0,0),0,.07,'metal'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Copper','Char','Coal','Satin','Petrol','Collar'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats




def spool(b):
    # The six silver strips are set in shallow, rolled graphite bezels.
    def hoop(x,w,r,ri,mat,bevel,n=40,segs=1):
        b.cyl(x,0,0,w,r,ri,mat,n=n,bevel=bevel,segs=segs)
    hoop(0,16.7,3.584,0,'Black',.22)
    hoop(0,6.386,4.139,3.373,'Petrol',.182,48,3)
    for i in range(6):
        a=radians(i*60.)
        for d,w,z,mat,r in [(4.087,4.32,1.079,'Black',.117),
                            (4.169,4.138,.915,'Char',.074),
                            (4.215,3.978,.802,'Collar',.07)]:
            b.box(0,d*cos(a),d*sin(a),w,.269,z,mat,r,2,(a,0,0))
    # Distinct dark buffers meet the surface along local -Z. Their
    # outer cylindrical rims keep the original envelope on either end.
    for sign in (-1,1):
        def rim(x,w,r,ri,mat,bevel):
            hoop(sign*x,w,r,ri,mat,bevel)
        rim(3.24,1.014,4.174,3.42,'Black',.129)
        rim(3.196,.688,4.28,3.987,'Satin',.11)
        rim(4.795,2.623,3.832,3.354,'Facet',.153)
        rim(4.713,.919,3.958,3.684,'Black',.092)
        rim(4.713,.618,4.021,3.656,'Ion',.116)
        rim(6.143,.885,4.292,3.338,'Char',.129)
        rim(6.534,.932,4.551,4.051,'Copper',.092)
        rim(7.561,1.567,4.589,3.401,'Black',.156)
        rim(8.381,.771,4.66,3.348,'Facet',.136)
        rim(8.667,.263,4.562,4.173,'Char',.114)
        rim(8.67,.682,4.075,0,'Coal',.18)
        rim(8.988,.234,3.935,3.672,'Char',.083)
    # The rear cap stays dark. Only the +X face shares the collar cue.
    hoop(-9.024,.452,2.509,0,'Facet',.173)
    hoop(-9.127,.217,2.58,2.207,'Satin',.077)
    hoop(9.006,.386,1.924,0,'Black',.132)
    hoop(9.1,.265,1.677,1.426,'Char',.078)
    hoop(9.128,.244,1.498,0,'Ion',.095)
    for j in range(6):
        a=radians(60*j+30)
        y,z=2.866*cos(a),2.866*sin(a)
        b.box(8.978,y,z,.34,.872,.982,'Black',.104,2,(a,0,0))
        b.box(9.086,y,z,.299,.621,.786,'Satin',.106,2,(a,0,0))
        b.cyl(-8.989,3.13*cos(a),3.13*sin(a),.192,.142,0,'Black',n=12,bevel=.044)


def make_meshes():
    b=forge.GeoBuilder()
    spool(b)
    return [b.to_object('SM_'+NAME,palette())]


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('CrewDetpipe studio')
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
            ('side',(0,-100,.1),23.), ('front',(96,0,0),21.), ('rear',(-96,0,0),21.),
            ('pickup',(19,-65,22),25.),('glance',(-45,63,24),27.),
            ('play',(26,-65,12),48.), ('pulse',(26,-65,12),48.),
            ('distant',(21,-72,25),141.),('latched',(34,-108,34),34.),('travel',(34,-108,34),34.)]:
        if STUDY and key not in ('side','pickup','latched'):
            continue
        level.default_value = 3.2 if key in ('travel','pulse') else .67
        if key=='latched':
            # Local +Z is the contact normal. Keep the long axis tangent.
            bpy.ops.mesh.primitive_cube_add(size=1,location=(0,6,-9.66))
            lip=bpy.context.object
            lip.dimensions=(62,31,10.)
            mat=bpy.data.materials.new('Test ledge')
            mat.diffuse_color=(.152,.159,.174,1.)
            lip.data.materials.append(mat)
        forge.point_camera(cam,eye,(0,0,0),0,size)
        sc.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
        if key=='latched':
            bpy.data.objects.remove(lip,do_unlink=True)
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
    np.testing.assert_allclose(studio.bounds(pts),[[-9.25,-4.66,-4.66],[9.25,4.66,4.66]],atol=.006)
    luminous=[mesh.vertices[i].co for p in mesh.polygons if mats[p.material_index]=='Ion' for i in p.vertices]
    assert all(4.35<abs(v.x)<5.08 or v.x>8.97 for v in luminous)
    assert any(v.x>9.219 for v in luminous)
    for sign in (-1,1):
        assert any(sign*v.x>4.4 and sign*v.x<5. for v in luminous)
        assert min(v.z for v in pts if sign*v.x>8.1)<-4.659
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'CrewDetpipeBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewDetpipeStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewDetpipeSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewDetpipeBaked.blend'),compress=True)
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
    print('CrewDetpipe complete',flush=True)


if __name__=='__main__':
    main()
