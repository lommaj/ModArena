"""CrewMIRV r01 Relay gadget. Run in background Blender with MA_ATELIER set.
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
NAME = 'CrewMIRV158'
STUDY = '--study' in sys.argv
ION=(.035,.79,.88)
GLOW='35e6f1'
SUFFIXES=('',)


def palette():
    forge.MAT_DEFS.update({
        'Petrol': ((.134,.326,.354),.538,.223,.467,(.432,.637,.721),3.37,(4,5,5),(0,0,0),0,.121,'cast'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Amber': ((.963,.634,.233),.348,.246,.349,(.975,.734,.247),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Bronze': ((.77,.583,.349),.715,.297,.42,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Copper': ((.979,.552,.277),.693,.209,.366,(.674,.413,.339),3.9,(3,2,7),(0,0,0),0,.07,'metal'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Amber','Copper','Char','Coal','Satin','Petrol'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats




def shell(b):
    # Six connected, rounded enamel panels. A single stripe continues over
    # the curved face of each panel, unlike the straight rim markings.
    def ring(z,h,r,inner,mat,bevel,n=48,**options):
        b.cyl(0,0,z,h,r,inner,mat,n=n,axis='Z',bevel=bevel,segs=2,**options)
    ring(-.244,8.844,3.394,0,'Black',.17)
    for j in range(6):
        a=j*tau/6.
        x,y=3.682*cos(a),3.682*sin(a)
        def panel(z,h,outer,inner,mat,bevel,n=32):
            b.cyl(x,y,z,h,outer,inner,mat,n=n,axis='Z',bevel=bevel,segs=2)
        panel(-.227,7.151,1.916,0,'Petrol',.151)
        panel(-.227,.971,1.954,1.796,'Ion',.048)
        panel(-4.412,.951,1.597,0,'Coal',.131)
        panel(-4.818,.485,1.409,0,'Char',.121)
        panel(3.94,.512,1.442,0,'Char',.094)
        panel(4.186,.547,1.207,0,'Amber',.129)
    # Match the gallery footprint without stretching the round badges.
    for z in (-4.041,3.434):
        start=len(b.v)
        ring(z,1.089,5.8321924,0,'Char',.141,n=64)
        for k in range(start,len(b.v)):
            x,y,h=b.v[k]
            b.v[k]=(x,y*5.6216879/5.8321924,h)
    ring(-4.93,1.481,3.786,0,'Coal',.157)
    ring(-5.773,1.144,3.591,0,'Char',.104)
    ring(-6.319,.922,3.297,0,'Black',.157)
    ring(-6.139,.221,3.622,3.204,'Satin',.053)
    # A narrow cyan shoulder mark above each peak, visible in a foreshortened view.
    for j in range(6):
        az=j*tau/6.
        if not j%3:continue
        for dist,w,d,h,m,r in ((5.697,.196,1.36,.433,'Black',.088),
                               (5.773,.161,.99,.206,'Ion',.069)):
            b.box(dist*cos(az),dist*sin(az),3.477,w,d,h,m,r,2,(0,0,az))
    ring(4.473,1.253,2.938,0,'Coal',.139)
    ring(5.221,1.435,2.861,0,'Char',.137,r_outer2=2.544)
    ring(5.893,.389,2.307,0,'Black',.107)
    ring(6.285,.766,1.669,0,'Satin',.132,r_outer2=1.457)
    ring(6.729,.482,1.404,0,'Coal',.134)


def make_meshes():
    from CrewConc158 import arch
    b=forge.GeoBuilder()
    shell(b)
    # Use the family keeper at the angle between the two back scallops.
    # Both the open loop and its return remain above the amber faces.
    n=len(b.v)
    arch(b)
    a=radians(38.)
    for j in range(n,len(b.v)):
        x,y,z=b.v[j]
        x=x+max(0.,x-1.73)*.204
        b.v[j]=(x*cos(a)-y*sin(a),x*sin(a)+y*cos(a),z+2.02)
    return [b.to_object('SM_'+NAME,palette())]


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('CrewMIRV studio')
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
            ('play',(16,-65,16),48.), ('pulse',(16,-65,16),48.), ('child',(16,-65,16),70.588),
            ('distant',(21,-72,25),98.),('detail',(34,-108,34),31.)]:
        if STUDY and key not in ('side','play','pickup','rear'):
            continue
        level.default_value = 1.56 if key=='pulse' else .61
        forge.point_camera(cam,eye,(0,0,.82),0,size)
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
    np.testing.assert_allclose(studio.bounds(pts),[[-5.8321924,-5.6216879,-6.78],[5.8321924,5.6216879,8.42]],atol=.006)
    luminous=[mesh.vertices[i].co for p in mesh.polygons if mats[p.material_index]=='Ion' for i in p.vertices]
    assert min(v.z for v in luminous)>-.721 and max(v.z for v in luminous)<3.60
    assert min(v.y for v in luminous)<-5.1 and max(v.y for v in luminous)>5.1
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'CrewMIRVBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewMIRVStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewMIRVSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'CrewMIRVBaked.blend'),compress=True)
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
    print('CrewMIRV complete',flush=True)


if __name__=='__main__':
    main()
