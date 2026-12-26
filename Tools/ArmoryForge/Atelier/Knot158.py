"""Build Knot r01 in background Blender with MA_ATELIER set outside Content.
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
from Vortex158 import connected

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Knot158'
STUDY = '--study' in sys.argv
ION = (.82,.13,.014)
GLOW = 'ea6520'
SOCKETS = dict(grip_r=(0,0,-5),muzzle=(22,0,5))
RAKE = Matrix.Translation(SOCKETS['grip_r']) @ Matrix.Rotation(-atan2(10.,22.),4,'Y')
AXLE = (-6.15,0.,-2.42)
PIVOT = RAKE @ Vector(AXLE)
STROKE = 18.


def palette():
    forge.MAT_DEFS.update({
        'Scale': ((.247,.246,.176),.06,.50,.671,(.42,.411,.323),6.32,(3,1,4),(0,0,0),0,.122,'grip'),
        'Satin': ((.749,.746,.739),.71,.174,.352,(.87,.87,.88),4.16,(5,2,1),(0,0,0),0,.059,'metal'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.397,.409,.415),.63,.266,.446,(.68,.683,.689),4.93,(1,6,3),(0,0,0),0,.051,'cast'),
        'Cord': ((.802,.328,.118),.016,.52,.69,(.935,.475,.235),4.1,(5,1,6),(0,0,0),0,.137,'grip'),
        'Black': ((.112,.117,.13),.36,.30,.47,(.194,.196,.203),4.42,(1,2,4),(0,0,0),0,.061,'cast'),
    })
    mats=forge.build_procedural_materials(GLOW,0)
    for name in ('Facet','Collar','Satin'):
        studio.scuff(mats[name],(.645,.634,.612))
    # Molded crosshatch, baked into the olive scales. Object-space
    # coordinates keep the grain consistent across UV seams.
    tree=mats['Scale'].node_tree
    nodes,link=tree.nodes,tree.links.new
    base=next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
    uv=next(n for n in nodes if n.type=='TEX_COORD').outputs['Object']
    wave=[]
    for axis in [(23.,4.,-10.),(14.,-7.,21.)]:
        dot=nodes.new('ShaderNodeVectorMath')
        dot.operation='DOT_PRODUCT'
        dot.inputs[1].default_value=axis
        link(uv,dot.inputs[0])
        sin_node=nodes.new('ShaderNodeMath')
        sin_node.operation='SINE'
        link(dot.outputs['Value'],sin_node.inputs[0])
        wave.append(sin_node.outputs[0])
    groove=nodes.new('ShaderNodeMath')
    groove.operation='MINIMUM'
    for i,out in enumerate(wave):
        link(out,groove.inputs[i])
    shade=nodes.new('ShaderNodeMath')
    shade.operation='MULTIPLY_ADD'
    link(groove.outputs[0],shade.inputs[0])
    shade.inputs[1].default_value=.36
    shade.inputs[2].default_value=1.085
    ink=nodes.new('ShaderNodeVectorMath')
    ink.operation='SCALE'
    link(base.inputs['Base Color'].links[0].from_socket,ink.inputs[0])
    link(shade.outputs[0],ink.inputs['Scale'])
    link(ink.outputs[0],base.inputs['Base Color'])
    ribs=nodes.new('ShaderNodeBump')
    ribs.inputs['Strength'].default_value=.41
    ribs.inputs['Distance'].default_value=.047
    link(groove.outputs[0],ribs.inputs['Height'])
    link(base.inputs['Normal'].links[0].from_socket,ribs.inputs['Normal'])
    link(ribs.outputs[0],base.inputs['Normal'])
    return mats


def blade(b):
    # One continuous closed surface with a dark flat, polished spine and
    # satin lower facet. The two orange inset marks use an unlit ID slot.
    rings=[]
    for x,top,lip,belly,edge,depth in (
            (6.81,1.757,1.61,-.79,-1.85,.266),(7.51,1.757,1.61,-.64,-1.72,.266),
            (8.25,1.744,1.60,-.627,-1.705,.266),(10.4,1.71,1.568,-.635,-1.724,.266),
            (14.55,1.64,1.49,-.64,-1.73,.266),(16.63,1.53,1.323,-.607,-1.678,.244),
            (18.51,1.20,.924,-.577,-1.523,.216),(20.23,.84,.57,-.471,-1.29,.176),
            (21.68,.532,.322,-.378,-.944,.131),(23.04,.239,.131,-.207,-.482,.084),
            (23.83,.075,.035,-.074,-.16,.046)):
        pts=[(depth*.59,top),(depth,lip),(depth,belly),(.022,edge)]
        rings.append(list(range(len(b.v),len(b.v)+8)))
        b.v.extend([(x,y,z) for y,z in pts]+[(x,-y,z) for y,z in reversed(pts)])
    b.f.append(tuple(rings[0]))
    b.m.append('Facet')
    tip=len(b.v)
    b.v.append((584.**.5,0.,0.))
    for k,ring in enumerate(rings):
        for i in range(8):
            j=(i+1)%8
            nxt=(rings[k+1][i],rings[k+1][j]) if k+1<len(rings) else (tip,)
            b.f.append((ring[i],*nxt,ring[j]))
            b.m.append('Facet' if i in (1,5) else 'Satin')
    for s in (-1,1):
        lo,hi=sorted((s*.215,s*.285))
        b.prism_xz([(9.152,1.313),(9.601,1.313),(10.509,-.294),(10.06,-.294)],lo,hi,'Ion',.012,1)


def corner(w,h,c):
    return [(w-c,h),(-w+c,h),(-w,h-c),(-w,-h+c),(-w+c,-h),(w-c,-h),(w,-h+c),(w,h-c)]


def hilt(b):
    # An internal tang joins the olive scales, guard and pommel.
    b.loft_x([(x,corner(w,h,c)) for x,w,h,c in [
        (-7.07,.948,1.23,.456),(-6.46,1.196,1.49,.55),(-4.8,1.239,1.62,.591),
        (5.83,1.31,1.693,.6),(6.36,1.633,2.34,.664),(6.91,1.647,2.478,.702),
        (7.156,1.42,2.379,.61)]],'Collar',.067,2)
    b.loft_x([(6.86,corner(1.694,2.518,.727)),(7.001,corner(1.694,2.518,.727)),
              (7.155,corner(1.465,2.42,.671))],'Satin',.024,2)
    profile=[(-5.79,1.38,1.54,-1.53),(-5.35,1.658,1.823,-1.827),(-4.95,1.779,1.85,-1.858),
             (-4.51,1.811,1.842,-1.765),(-3.88,1.824,1.774,-1.726),(-2.7,1.824,1.76,-1.716),
             (.1,1.824,1.76,-1.789),(1.82,1.824,1.76,-1.906),(2.14,1.824,1.76,-1.993),
             (2.73,1.824,1.76,-1.749),(3.45,1.824,1.773,-1.665),(4.38,1.824,1.814,-1.716),
             (5.1,1.824,1.899,-1.823),(5.74,1.799,1.918,-1.999),(6.061,1.584,1.794,-1.879)]
    rings=[]
    for x,w,t,u in profile:
        rings.append((x,[(y,z+(t+u)/2) for y,z in corner(w,(t-u)/2,.609)]))
    b.loft_x(rings ,'Scale',.101,3)
    for s in (-1,1):
        for x in (-3.148,3.475):
            # Counterbore, liner and recessed dark hex.
            for y,length,r,inner,material,n in (
                    (1.803,.19,.646,.436,'Black',28),(1.896,.111,.565,.4,'Collar',28),
                    (1.814,.132,.417,.22,'Black',24),(1.854,.105,.244,0.,'Gunmetal',6)):
                b.cyl(x,s*y,.132,length,r,inner,material,n,'Y',.022,1)
    for s in (-1,1):
        b.box(-6.96,s*.668,0.,.867,.81,1.667,'Black',.161,3)
    # Pommel is a slotted metal bridge.
    b.loft_x([(-7.958,corner(.867,.839,.336)),(-7.648,corner(1.12,1.114,.385)),
              (-7.52,corner(1.119,1.081,.401))],'Collar',.035,1)
    for s in (-1,1):
        b.prism_xz([(-7.79,.76*s),(-7.58,1.062*s),(-6.83,1.479*s),
                    (-6.74,.721*s),(-7.42,.592*s)],-1.115,1.115 ,'Collar',.051,1)
    b.loft_x([(-7.093,corner(1.146,1.315,.36)),(-6.749,corner(1.359,1.508,.451)),
              (-5.045,corner(1.565,1.689,.55))],'Black',.058,2)


def lashing(b,a):
    # Tubular wraps textured by interwoven ridges. Each closed loop is
    # continuous across its seam. The projecting tips alone move.
    for index,x in enumerate((-6.82,-6.265,-5.71)):
        count=96
        sides=12
        root=len(b.v)
        for i in range(count):
            t=tau*i/count
            co,si=cos(t),sin(t)
            def square(v):
                return (-1 if v<0 else 1)*abs(v)**.726
            center=Vector((x+.083*co,1.478*square(co),1.662*square(si)))
            out=Vector((0,co,si))
            for j in range(sides):
                u=tau*j/sides
                radius=.267+.027*cos(3*u-32*t)
                b.v.append(tuple(center+radius*(Vector((cos(u),0.,0.))+out*sin(u))))
                offset=lambda m,n:root+(m%count)*sides+(n%sides)
                b.f.append((offset(i,j),offset(i,j+1),offset(i+1,j+1),offset(i+1,j)))
                b.m.append('Cord')
    x,_,z=AXLE
    for s in (-1,1):
        b.cyl(x,.625*s,z,.245,.369,.217,'Black',28,'Y',.029,2)
        b.box(x,.625*s,-1.858,.587,.253,.776,'Black',.081,2)
    a.cyl(x,0.,z,1.655,.167,0.,'Collar',24,'Y',.031,2)
    for s in (-1,1):
        a.cyl(x,s*.195,z,.317,.292,0.,'Cord',22,'Y',.052,3)
        root=Vector((x,.183*s,z-.113))
        end=Vector((x+.185+.431*s,s*.421,z-1.28-.24*s))
        axis=end-root
        a.rod(root,end,.166,'Cord',16)
        for j in range(6):
            t=(j+1)/8.
            a.rod(root+t*axis,root+(t+.041)*axis,.177,'Cord',16)
        a.rod(root+.887*axis,root+1.167*axis,.191,'Black',16)


def swing(degrees):
    return Matrix.Translation(PIVOT) @ Matrix.Rotation(radians(degrees),4,'Y') @ Matrix.Translation(-PIVOT)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    blade(b)
    hilt(b)
    lashing(b,a)
    mats=palette()
    for g in b,a:
        g.v=[tuple(RAKE @ Vector(p)) for p in g.v]
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def camera_basis(alternate=True):
    # Use the game eye at 16:9, with the original mount for comparison.
    pitch,yaw,roll = (0.,-26.,16.) if alternate else (.2,-1.5,-11.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((52.,-16.2,-10.36)) if alternate else Vector((55.,-20.35,-11.5))
    inverse=turn.transposed()
    return inverse@(-mount)/.894,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


def pose_camera(camera,alternate=False):
    eye,forward,up=camera_basis(alternate)
    camera.location=eye
    camera.rotation_euler=Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    camera.data.type='PERSP'
    camera.data.sensor_fit='HORIZONTAL'
    camera.data.sensor_width=36
    camera.data.lens=18/tan(radians(37))


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Knot studio')
    sc.world.color = (.044,.068,.115)
    sc.cycles.use_denoising = True
    sc.cycles.samples = 6 if STUDY else 16
    for eye,size,power,rgb in [
            ((35,36,47),37,45000,(1.,.9,.81)), ((27,-35,21),30,62000,(.64,.82,1.)),
            ((-35,16,14),23,21000,(.96,.98,1.)), ((13,18,-48),27,13000,(.82,.93,1.)),
            ((76,-12,9),21,18000,(.98,.83,.64))]:
        bpy.ops.object.light_add(type='AREA',location=eye)
        light = bpy.context.object
        light.data.energy = power
        light.data.size = size
        light.data.color = rgb
        light.rotation_euler = (Vector((4,0,-3))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam = sc.camera = bpy.context.object
    cam.data.clip_start = .1
    sc.render.resolution_percentage = 100
    sc.render.resolution_x,sc.render.resolution_y = 1280,720
    emission = next(n for n in bpy.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    level = emission.inputs['Emission Strength']
    for key,eye,target,lens,scale in [
            ('side',(7,145,-2),(7,0,-2),0,38),
            ('pickup',(-13,38,5),(5.7,0,-3.7),41,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(140,0,56),(2,0,-4.1),0,16),
            ('rear',(-111,0,-54),(0,0,-5),0,16),
            ('opposite',(7,-140,-2),(7,0,-2),0,38),
            ('glance',(-33,24,6),(6,0,-3),42,None),
            ('detail',(-13,19,-4),(-2,0,-7),50,None),
            ('swing',(-13,19,-4),(-2,0,-7),50,None),
            ('play-swing',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-swing','play-sun'):
            continue
        active = key in ('swing','play-swing')
        objs[1].matrix_world = swing(STROKE if active else 0.)
        level.default_value = 0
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
    level.default_value = 0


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
            if tri.area<=.00009 or min((pts[tri.vertices[i]]-pts[tri.vertices[i-1]]).length for i in range(3))<=.001:
                print('small',mesh.materials[tri.material_index].name,tri.area,tri.center,flush=True)
        assert shortest>.002, (obj.name,'short edge',shortest)
        min_area = min(t.area for t in mesh.loop_triangles)
        assert min_area>.00009, (obj.name,'near-zero face normal',min_area)
        assert all(t.normal.length>.98 for t in mesh.loop_triangles)
        mats = [m.name.partition('.')[0] for m in mesh.materials]
        if exported:
            assert len(faces)==len(mesh.polygons) and mesh.uv_layers.active
            assert all(-.001<=u<=1.001 for l in mesh.uv_layers.active.data for u in l.uv)
            expected = ['Chassis_'+NAME]+(['Ion'] if obj==objs[0] else [])
            assert sorted(mats)==expected, mats
        report[obj.name] = dict(triangles=len(faces),bounds=studio.bounds(pts),slots=mats,
                                min_edge_cm=shortest,min_area_cm2=min_area)
        print(obj.name,report[obj.name],flush=True)
        pieces.append((pts,faces))
    body,action = pieces
    fixed = BVHTree.FromPolygons(*body,all_triangles=True)
    connected(body[1],body[0],fixed)
    connected(action[1],action[0],BVHTree.FromPolygons(*action,all_triangles=True))
    gap=10.
    for i in range(145):
        xform=swing(STROKE*(i/72.-1))
        pts=[xform@v for v in action[0]]
        tree=BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        hits=fixed.overlap(tree)
        if hits:
            bf,af=hits[0]
            raise AssertionError(('swing overlap',i,body[0][body[1][bf][0]],pts[action[1][af][0]]))
        if i%12==0:
            gap=min(gap,min(fixed.find_nearest(v)[-1] for v in pts))
    assert gap>.025,('tail clearance',gap)
    front=max(body[0],key=lambda v:v.x)
    assert (front-Vector(SOCKETS['muzzle'])).length<.001
    assert max(p.x for p in action[0]) < 0.
    grips=[]
    for side in (-1,1):
        p=fixed.ray_cast(Vector((0,side*7,-5)),Vector((0,-side,0)))[0]
        assert p and 1.4<abs(p.y)<2.1,p
        grips.append(list(p))
    eye,forward,up=camera_basis()
    side=forward.cross(up)
    def project(p):
        ray=p-eye
        f=640/tan(radians(37))/ray.dot(forward)
        return [640+ray.dot(side)*f,360-ray.dot(up)*f]
    mesh=objs[0].data
    uv=np.asarray([project(body[0][i]) for p in mesh.polygons if mesh.materials[p.material_index].name=='Ion'
                   for i in p.vertices])
    tip=project(front)
    print('play',tip,'slash',uv.min(axis=0),uv.max(axis=0),'gap',gap,flush=True)
    return dict(meshes=report,stroke_deg=STROKE,samples=145,pivot=list(PIVOT),contacts=grips,
                min_sampled_gap_cm=gap,tip720=tip,slash720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


def audit():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    objs = []
    for suffix in ('','_Action'):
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
    if '--audit' in sys.argv:
        audit()
        return
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'KnotBaked.blend'))
        forge.configure_cycles(bpy.context.scene,samples=8,use_gpu=True)
        render([bpy.data.objects['SM_'+NAME+suffix] for suffix in ('','_Action')],ROOT/'review')
        return
    folder = ROOT/('study' if STUDY else 'review')
    for d in (folder,ROOT/'fbx',ROOT/'textures'):
        d.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = .01
    bpy.context.preferences.filepaths.save_version = 0
    forge.configure_cycles(sc,samples=8,use_gpu=True)
    objs = make_meshes()
    source = measure(objs)
    if STUDY:
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'KnotStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'KnotSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,0)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'KnotBaked.blend'),compress=True)
    render(objs,folder)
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
    print('Knot complete',flush=True)


if __name__=='__main__':
    main()
