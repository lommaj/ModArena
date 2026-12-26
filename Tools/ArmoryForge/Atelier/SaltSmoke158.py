"""SaltSmoke r01 Modern Strike equipment. Run in background Blender with MA_ATELIER set.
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
NAME = 'SaltSmoke158'
STUDY = '--study' in sys.argv
ION=(.773,.801,.805)
GLOW='e4e7e8'
SUFFIXES=('',)


def palette():
    forge.MAT_DEFS.update({
        'Petrol': ((.159,.421,.448),.274,.341,.51,(.432,.637,.721),3.37,(4,5,5),(0,0,0),0,.121,'cast'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.327,.321,.314),.52,.287,.451,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.209,.222,.246),.451,.322,.433,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Diamond': ((.242,.251,.254),.476,.297,.395,(.413,.392,.35),4.33,(2,4,3),(0,0,0),0,.371,'knurl'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Diamond','Char','Coal','Satin','Petrol','Collar'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    knurl(mats['Diamond'])
    return mats




def knurl(material):
    # Cross two oppositely pitched waves in object space. An integral
    # angular frequency closes the pattern at the back of the cuff.
    tree=material.node_tree
    nodes,links=tree.nodes,tree.links
    coord=nodes.new('ShaderNodeTexCoord')
    xyz=nodes.new('ShaderNodeSeparateXYZ')
    links.new(coord.outputs['Object'],xyz.inputs[0])
    def calc(op,*inputs):
        node=nodes.new('ShaderNodeMath')
        node.operation=op
        for pin,x in zip(node.inputs,inputs):
            if isinstance(x,(int,float)):
                pin.default_value=x
            else:
                links.new(x,pin)
        return node.outputs[0]
    az=calc('MULTIPLY',calc('ARCTAN2',xyz.outputs['Y'],xyz.outputs['X']),54.)
    ht=calc('MULTIPLY',xyz.outputs['Z'],17.4)
    left=calc('COSINE',calc('ADD',az,ht))
    right=calc('COSINE',calc('SUBTRACT',az,ht))
    grooves=calc('MINIMUM',left,right)
    bump=next(n for n in nodes if n.type=='BUMP')
    bump.inputs['Strength'].default_value=.46
    bump.inputs['Distance'].default_value=.052
    links.new(grooves,bump.inputs['Height'])


def shell(b):
    def ring(z,h,r,inner,mat,bevel,**options):
        b.cyl(0,0,z,h,r,inner,mat,n=48,axis='Z',bevel=bevel,segs=2,**options)
    # One pigment band and a restrained, pale cloud on blackened metal.
    ring(5.924,11.586,3.062,0,'Coal',.128)
    ring(.264,.528,3.217,0,'Char',.121)
    ring(.317,.276,3.232,3.08,'Facet',.047)
    ring(1.908,2.994,3.146,2.943,'Diamond',.095)
    for z in (.537,3.327):
        ring(z,.206,3.178,2.957,'Char',.058)
    ring(3.512,.183,3.092,2.981,'Black',.034)
    ring(7.298,2.356,3.091,2.957,'Facet',.046)
    ring(7.298,2.232,3.117,2.966,'Petrol',.046)
    ring(9.352,.356,3.098,2.893,'Black',.051)
    ring(10.446,2.011,3.199,2.946,'Coal',.079)
    ring(11.386,.362,3.28,2.942,'Char',.107)
    ring(11.619,.349,3.228,0,'Char',.126,r_outer2=2.883)
    ring(11.776,.143,2.774,2.59,'Black',.051)
    for t in (106,236):
        b.arc_band(0,0,10.392,.527,3.033,3.233,t-17,t+17,'Char',n=12,bevel=.062,axis='Z')
        b.arc_band(0,0,10.392,.419,3.136,3.263,t-15,t+15,'Black',n=12,bevel=.042,axis='Z')
    ring(11.846,.247,1.414,0,'Facet',.096)
    ring(12.791,1.819,.876,0,'Coal',.168)
    ring(12.088,.361,1.01,.64,'Char',.109)


def glyph(b):
    # Follow the radius so the cloud remains legible at grazing angles.
    points=[]
    for cx,cz,r,a0,a1,n in ((.737,-.154,.389,-90,106,9),
                             (0.,.076,.581,11,169,12),
                             (-.737,-.154,.389,74,270,9)):
        for i in range(n+1):
            t=radians(a0+(a1-a0)*i/n)
            points.append((cx+r*cos(t),cz+r*sin(t)))
    start=len(b.v)
    b.prism_xz(points,-3.196,-2.791,'Ion',.012,1)
    for i in range(start,len(b.v)):
        x,y,z=b.v[i]
        t=radians(7.)
        y+=.041*x*x
        b.v[i]=(x*cos(t)-y*sin(t),x*sin(t)+y*cos(t),z+7.281)


def cap(b):
    outline=[(-.956,13.759),(-.956,14.53875),(.739,14.53875),(1.281,14.271),
             (2.594,12.657),(3.222,12.151),(3.51375,11.643),(3.51375,4.461),
             (3.174,4.461),(3.174,11.551),(3.016,11.812),(2.294,12.256),
             (1.031,13.679),(.657,13.791)]
    b.prism_xz(outline,-.684,.684,'Char',.126,3)
    b.box(3.457,0,8.044,.103,1.124,6.921,'Coal',.042,2)
    b.cyl(3.278,0,4.641,.458,.674,0,'Char',n=32,bevel=.136,segs=3)
    b.cyl(3.448,0,4.641,.119,.282,0,'Satin',n=24,bevel=.041,segs=2)
    b.box(-.442,0,13.88,.883,1.876,.862,'Facet',.159,3)
    b.box(-.442,-.98,13.796,.677,.386,.689,'Char',.107,2)
    n=len(b.v)
    b.cyl(-.461,-1.219,12.785,.206,1.165,.947,'Satin',n=44,axis='Y',bevel=.079,segs=2)
    for i in range(n,len(b.v)):
        x,y,z=b.v[i]
        b.v[i]=(x,y-.34*(13.71-z),z)


def make_meshes():
    b=forge.GeoBuilder()
    shell(b)
    glyph(b)
    cap(b)
    return [b.to_object('SM_'+NAME,palette())]


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('SaltSmoke studio')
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
            ('pickup',(19,-65,21),31.),('glance',(-45,63,24),31.),
            ('play',(16,-65,21),48.), ('ground',(28,-61,27),39.),
            ('distant',(21,-72,25),98.),('detail',(34,-108,34),31.)]:
        if STUDY and key not in ('side','play','pickup','ground'):
            continue
        level.default_value = .1
        if key=='ground':
            bpy.ops.mesh.primitive_plane_add(size=390,location=(0,0,0))
            floor=bpy.context.object
            mat=bpy.data.materials.new('Test surface')
            mat.diffuse_color=(.117,.142,.151,1.)
            floor.data.materials.append(mat)
        forge.point_camera(cam,eye,(0,0,7.265),0,size)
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
    np.testing.assert_allclose(studio.bounds(pts),[[-3.28,-3.28,0.],[3.51375,3.28,14.53875]],atol=.006)
    luminous=[mesh.vertices[i].co for p in mesh.polygons if mats[p.material_index]=='Ion' for i in p.vertices]
    assert min(v.z for v in luminous)>6.58 and max(v.z for v in luminous)<8.12
    assert max(v.y for v in luminous)<-2.45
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'SaltSmokeBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SaltSmokeStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SaltSmokeSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SaltSmokeBaked.blend'),compress=True)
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
    print('SaltSmoke complete',flush=True)


if __name__=='__main__':
    main()
