"""SaltC4 r01 Modern Strike equipment. Run in background Blender with MA_ATELIER set.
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
NAME = 'SaltC4158'
STUDY = '--study' in sys.argv
ION=(1.,.029,.014)
GLOW='ff2f20'
SUFFIXES=('',)


def palette():
    forge.MAT_DEFS.update({
        'Ochre': ((.92,.677,.364),.214,.28,.333,(.99,.748,.436),4.1,(4,5,5),(0,0,0),0,.023,'metal'),
        'Glass': ((.112,.134,.138),.32,.211,.275,(.122,.156,.169),3.5,(1,1,1),(0,0,0),0,.018,'cast'),
        'Cord': ((.179,.155,.144),.012,.615,.818,(.329,.297,.262),7.,(3,3,3),(0,0,0),0,.092,'grip'),
        'Earth': ((.266,.251,.185),.225,.482,.56,(.422,.402,.334),3.37,(4,5,5),(0,0,0),0,.116,'cast'),
        'Olive': ((.334,.322,.224),.278,.397,.489,(.524,.501,.375),3.37,(4,5,5),(0,0,0),0,.121,'cast'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.327,.321,.314),.52,.287,.451,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.209,.222,.246),.451,.322,.433,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Steel': ((.552,.521,.476),.637,.298,.391,(.719,.698,.643),4.33,(2,4,3),(0,0,0),0,.062,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Steel','Char','Coal','Satin','Olive','Earth','Facet'):
        studio.scuff(mats[name],(.522,.479,.397))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    weave(mats['Cord'])
    return mats




def weave(material):
    # Wrapped bands share their running direction over the lid and sides.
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
    warp=calc('COSINE',calc('MULTIPLY',xyz.outputs['X'],32.))
    weft=calc('COSINE',calc('MULTIPLY',calc('ADD',xyz.outputs['Z'],xyz.outputs['Y']),24.))
    grooves=calc('MULTIPLY',warp,weft)
    bump=next(n for n in nodes if n.type=='BUMP')
    bump.inputs['Strength'].default_value=.52
    bump.inputs['Distance'].default_value=.044
    links.new(grooves,bump.inputs['Height'])


def case(b):
    # Two olive plates, one dark seam, boxed corners with contrasting shoes.
    b.box(0,0,2.31,21.33,12.42,4.28,'Earth',.42,3)
    b.box(0,0,4.372,21.27,12.38,.319,'Black',.136,2)
    b.box(0,0,5.157,21.36,12.49,1.326,'Olive',.218,3)
    panel=[(-9.26,1.82),(-8.56,.997),(-2.41,.997),(-1.72,1.726),
           (1.72,1.726),(2.41,.997),(8.56,.997),(9.26,1.82),
           (9.26,3.66),(8.77,4.146),(-8.77,4.146),(-9.26,3.66)]
    side=[(-4.86,1.48),(-4.26,.82),(-2.71,.82),(-2.21,1.445),
          (2.21,1.445),(2.71,.82),(4.26,.82),(4.86,1.48),
          (4.86,3.622),(4.38,4.122),(3.07,4.122),(2.61,3.624),
          (-2.61,3.624),(-3.07,4.122),(-4.38,4.122),(-4.86,3.622)]
    for a in (-1,1):
        b.prism_xz(panel,6.164*a-.126,6.164*a+.126,'Olive',.064,2)
        b.prism_xz(side,10.636*a-.118,10.636*a+.118,'Olive',.072,2,
                   Matrix.Rotation(radians(90),4,'Z'))
        b.box(a*8.457,0,5.753,.64,12.12,.193,'Earth',.081,2)
        for d in (-1,1):
            x,y=9.899*a,5.549*d
            b.box(x,y,2.94,1.873,1.969,5.69,'Coal',.411,2)
            for z in (.713,5.166):
                b.box(x,y,z,2.202,2.21,1.426,'Char',.41,2)
                b.cyl(9.62*a,6.639*d,z,.121,.227,0,'Satin',16,'Y',.033,2)
                b.cyl(9.62*a,6.696*d,z,.062,.124,0,'Black',6,'Y',.014,1)
            b.cyl(9.498*a,5.555*d,5.854,.124,.219,0,'Satin',16,'Z',.032,1)
            b.cyl(9.498*a,5.555*d,5.916,.072,.11,0,'Black',6,'Z',.014,1)


def straps(b):
    for a in (-1,1):
        x=a*4.846
        b.box(x,0,3.024,2.527,13.517,6.031,'Cord',.418,4)
        b.box(x,6.783,2.806,2.668,.474,1.203,'Cord',.187,3)
        for i in (-1,1):
            b.box(x+1.184*i,0,3.027,.156,13.436,5.973,'Cord',.066,2)
            b.box(x+1.269*i,-6.742,2.372,.323,.556,1.76,'Steel',.108,3)
            b.box(x,-6.747,2.372+.749*i,2.725,.532,.286,'Steel',.09,2)


def lid(b):
    # Recess the glass. Leave the perimeter low enough to keep the icon
    # legible when viewed obliquely. Only the diamond receives live tint.
    b.box(0,0,6.179,13.52,7.013,.774,'Black',.162,2)
    b.prism_xz([(-6.648,6.35),(6.645,6.35),(6.645,7.185),
                (4.02,8.013),(-5.202,8.013),(-6.648,7.125)],
               -3.435,3.435,'Char',.143,3)
    b.box(-1.1,0,7.992,7.082,6.326,.208,'Coal',.08,2)
    b.box(-1.1,-.34,8.047,6.737,4.981,.12,'Black',.039,1)
    b.box(-1.1,-.34,8.09,6.413,4.627,.091,'Glass',.031,1)
    b.cyl(-1.1,-.34,8.107,.108,1.54,1.207,'Ion',4,'Z',.028,1)
    b.box(-1.1,2.634,8.047,2.58,.575,.143,'Black',.051,2)
    b.box(-1.1,2.634,8.11,2.124,.296,.103,'Ochre',.033,1)
    for a in (-1,1):
        b.box(-1.1+3.684*a,0,8.06,.375,6.848,.424,'Facet',.097,2)
        b.box(-1.1,3.14*a,8.076,7.192,.513,.394,'Char',.081,2)
        b.box(-1.1,3.365*a,7.272,6.157,.25,.896,'Coal',.093,2)
        for x in (-5.386,3.448):
            b.cyl(x,3.416*a,7.104,.139,.232,0,'Satin',16,'Y',.031,2)
            b.cyl(x,3.484*a,7.104,.077,.123,0,'Black',6,'Y',.017,1)
    b.box(3.382,0,7.991,.977,5.821,.197,'Black',.081,2)
    for n in range(-3,4):
        b.box(3.373,.741*n,8.076,.703,.378,.159,'Char',.058,2)
    for n in range(-2,3):
        b.box(5.238,1.03*n,7.588,1.844,.573,.176,'Black',.076,2,(0,.305,0))
    # Keep a continuous plinth below the glass and the old height limit.
    for i,(x,y,z) in enumerate(b.v):
        if z>6.25:
            b.v[i]=(x,y,6.25+(z-6.25)*(8.11-6.25)/(8.273-6.25))


def make_meshes():
    b=forge.GeoBuilder()
    case(b)
    straps(b)
    lid(b)
    return [b.to_object('SM_'+NAME,palette())]


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('SaltC4 studio')
    sc.world.color = (.044,.068,.115)
    sc.cycles.use_denoising = True
    sc.cycles.samples = 6 if STUDY else 18
    for eye,size,power,rgb in [
            ((35,-36,47),37,5100,(1.,.9,.81)), ((27,35,21),30,5200,(.64,.82,1.)),
            ((-35,-16,14),23,7200,(.96,.98,1.)), ((13,18,-48),27,13000,(.82,.93,1.)),
            ((76,-12,9),21,18000,(.98,.83,.64))]:
        bpy.ops.object.light_add(type='AREA',location=eye)
        light = bpy.context.object
        light.data.energy = 1.58*power
        light.data.size = size
        light.data.color = rgb
        light.rotation_euler = (Vector((0,0,4))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam = sc.camera = bpy.context.object
    cam.data.clip_start = .1
    sc.render.resolution_percentage = 100
    sc.render.resolution_x,sc.render.resolution_y = 1280,720
    emission = next(n for n in bpy.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    level = emission.inputs['Emission Strength']

    for key,eye,size in [
            ('side',(0,-95,7),35.), ('rear',(0,95,14),39.),
            ('pickup',(27,-68,40),43.),('glance',(-45,63,24),44.),
            ('top',(39,-65,126),46.), ('ground',(28,-61,24),48.),
            ('distant',(23,-74,42),120.), ('active',(28,-61,24),48.),
            ('planted',(37,-61,51),48.), ('detail',(34,-108,77),42.)]:
        if STUDY and key not in ('active','top','pickup','ground'):
            continue
        active=key in ('active','planted','distant')
        emission.inputs['Emission Color'].default_value = (*ION,1.) if active else (.16,.19,.21,1.)
        emission.inputs['Base Color'].default_value = (.014,.015,.017,1.)
        level.default_value = 2.6 if active else 1.
        if key in ('ground','active','planted','distant'):
            bpy.ops.mesh.primitive_plane_add(size=390,location=(0,0,0))
            floor=bpy.context.object
            mat=bpy.data.materials.new('Test surface')
            mat.diffuse_color=(.117,.142,.151,1.)
            floor.data.materials.append(mat)
        forge.point_camera(cam,eye,(0,0,3.92),0,size)
        sc.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
        if key in ('ground','active','planted','distant'):
            bpy.data.objects.remove(floor,do_unlink=True)
    level.default_value = 3
    emission.inputs["Emission Color"].default_value=(*ION,1.)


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
            if tri.area<=.0001 or min((pts[tri.vertices[i]]-pts[tri.vertices[i-1]]).length for i in range(3))<=.01:
                print('small',mesh.materials[tri.material_index].name,tri.area,tri.center,flush=True)
        assert shortest>.01, (obj.name,'short edge',shortest)
        min_area = min(t.area for t in mesh.loop_triangles)
        assert min_area>.00020, (obj.name,'near-zero face normal',min_area)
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
    np.testing.assert_allclose(studio.bounds(pts),[[-11.,-7.02,0.],[11.,7.02,8.11]],atol=.006)
    luminous=[mesh.vertices[i].co for p in mesh.polygons if mats[p.material_index]=='Ion' for i in p.vertices]
    assert min(v.z for v in luminous)>7.75 and max(v.z for v in luminous)<8.03
    assert max(abs(v.y) for v in luminous)<2.09 and max(abs(v.x+1.1) for v in luminous)<1.75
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'SaltC4Baked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SaltC4Study.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SaltC4Source.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'SaltC4Baked.blend'),compress=True)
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
    print('SaltC4 complete',flush=True)


if __name__=='__main__':
    main()
