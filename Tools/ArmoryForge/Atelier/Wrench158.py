"""Build Wrench r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Wrench158'
STUDY = '--study' in sys.argv
ION = (1.,.6376,.14703)
GLOW = 'ffd16b'
SOCKETS = dict(grip_r=(0,0,-5),muzzle=(32,0,0))
RAKE = Matrix.Translation(SOCKETS['grip_r'])
STROKE = 1.7


def palette():
    forge.MAT_DEFS.update({
        'Scale': ((.152,.15,.152),.06,.50,.671,(.245,.24,.236),6.32,(3,1,4),(0,0,0),0,.122,'grip'),
        'Satin': ((.749,.746,.739),.71,.174,.352,(.87,.87,.88),4.16,(5,2,1),(0,0,0),0,.059,'metal'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.397,.409,.415),.63,.266,.446,(.68,.683,.689),4.93,(1,6,3),(0,0,0),0,.051,'cast'),
        'Enamel': ((.636,.095,.074),.19,.34,.52,(.825,.155,.084),5.8,(1,4,6),(0,0,0),0,.091,'cast'),
        'Ochre': ((.776,.463,.161),.46,.375,.621,(.981,.725,.302),4.3,(6,3,4),(0,0,0),0,.113,'cast'),
        'Bronze': ((.763,.44,.192),.68,.262,.422,(.949,.65,.381),3.6,(2,5,3),(0,0,0),0,.076,'metal'),
        'Black': ((.112,.117,.13),.36,.30,.47,(.194,.196,.203),4.42,(1,2,4),(0,0,0),0,.061,'cast'),
    })
    mats=forge.build_procedural_materials(GLOW,0)
    for name in ('Facet','Collar','Satin','Enamel','Ochre'):
        studio.scuff(mats[name],(.645,.634,.612))
    # Molded crosshatch, baked into the charcoal pad. Object-space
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


def corner(w,h,c):
    return [(w-c,h),(-w+c,h),(-w,h-c),(-w,-h+c),(-w+c,-h),(w-c,-h),(w,-h+c),(w,h-c)]


def hilt(b):
    # The red spine, pad and lanyard eye share the right-hand contact frame.
    b.loft_x([(x,corner(w,h,c)) for x,w,h,c in [
        (-6.61,1.11,1.37,.484),(-5.42,1.285,1.51,.51),
        (5.51,1.26,1.57,.562),(6.29,1.254,1.45,.561)]],'Enamel',.068,2)
    profile=[(-5.79,1.38,1.54,-1.53),(-5.35,1.658,1.823,-1.827),(-4.95,1.779,1.85,-1.858),
             (-4.51,1.811,1.842,-1.765),(-3.88,1.824,1.774,-1.726),(-2.7,1.824,1.76,-1.716),
             (.1,1.824,1.76,-1.789),(1.82,1.824,1.76,-1.906),(2.14,1.824,1.76,-1.993),
             (2.73,1.824,1.76,-1.749),(3.45,1.824,1.773,-1.665),(4.38,1.824,1.814,-1.716),
             (5.1,1.824,1.899,-1.823),(5.74,1.799,1.918,-1.999),(6.061,1.584,1.794,-1.879)]
    rings=[]
    for x,w,t,u in profile:
        rings.append((x,[(y,z+(t+u)/2) for y,z in corner(w-.10,(t-u)/2,.609)]))
    b.loft_x(rings,'Scale',.101,3)
    for side in (-1,1):
        for i in range(-4,5):
            b.box(.82*i,1.763*side,0.,.642,.255,2.58,'Black',.088,2)
        for x in (-4.62,4.69):
            fastener(b,x,side,1.71,-.16,.392)
    # Single ring beam around a true square through opening.
    bm=bmesh.new()
    loops=[]
    for width,height,chamfer in [(1.99,1.654,.61),(1.16,.987,.242)]:
        loops.append([[bm.verts.new((x-7.963,y,z)) for x,z in corner(width,height,chamfer)]
                      for y in (-1.147,1.147)])
    for outer,inner in (loops,list(zip(*loops))):
        for ring,other in ((outer[0],inner[0]),(outer[1],inner[1])):
            for i in range(8):
                bm.faces.new([ring[i],ring[i-1],other[i-1],other[i]])
    b.add_bm(bm,'Enamel',.112,2)
    # Grip to steel head. The actual I-section leaves a recess on either side.
    b.prism_xz([(5,-1.33),(6.36,-1.8),(13.9,-1.8),(15.82,-2.25),
                (15.82,2.25),(13.9,1.8),(6.36,1.8),(5,1.33)],-.65,.65,'Enamel',.113,2)
    for s in (-1,1):
        b.prism_xz([(5.05,1.18*s),(13.51,1.18*s),(14.18,.97*s),(16.13,.97*s),
                    (16.13,2.69*s),(14.35,2.69*s),(13.49,2.16*s),(6.13,2.16*s),
                    (5.05,1.69*s)],-1.39,1.39,'Enamel',.134,2)
    b.v=[tuple(RAKE@Vector(p)) for p in b.v]


def fastener(b,x,side,y,z,r):
    for offset,height,outer,inner,metal,n in [
            (-.015,.16,1.,.60,'Black',24),(.045,.117,.84,.56,'Collar',24),
            (.015,.087,.603,0,'Black',24),(.039,.083,.38,0,'Facet',6)]:
        b.cyl(x,side*(y+offset),z,height,r*outer,r*inner,metal,n,'Y',.016,1)


def wheel(b):
    # Raised, alternating diamond facets in the bronze roller. Rows
    # interlock around the full wheel, including the hidden underside.
    b.cyl(20.52,0,-4.42,5.35,.746,0,'Facet',32,'X',.07,2)
    for side in (-1,1):
        b.cyl(20.52+side*1.235,0,-4.42,.315,2.149,0,'Bronze',40,'X',.052,2)
        b.cyl(20.52+side*1.456,0,-4.42,.194,1.783,0,'Collar',40,'X',.037,1)
    bm=bmesh.new()
    rows=[]
    for j in range(11):
        ring=[]
        for i in range(24):
            angle=(i+.5*(j%2))*tau/24
            ring.append(bm.verts.new((19.344+.2352*j,2.206*cos(angle),-4.42+2.206*sin(angle))))
        rows.append(ring)
    # Each diamond joins adjacent rows, with half diamonds at the bearings.
    for j,ring in enumerate(rows):
        for i in range(24):
            v=ring[i]
            w=ring[i-1]
            k=i-1+j%2
            if j in (0,10):
                bm.faces.new((v,w,rows[1 if j==0 else 9][k]))
            else:
                t=bm.verts.new((v.co+w.co)*.5)
                t.co.y*=1.081
                t.co.z=(t.co.z+4.42)*1.081-4.42
                diamond=(v,rows[j-1][k],w,rows[j+1][k])
                for idx in range(4):
                    bm.faces.new((diamond[idx],diamond[idx-1],t))
    bm.faces.new(rows[0])
    bm.faces.new(rows[-1])
    b.add_bm(bm,'Bronze')


def head(b,a):
    # The rear bezel carries the single, fixed upgrade indicator.
    for x,depth,width,height,mat in [(15.512,.38,1.953,3.37,'Facet'),
                                    (16.61,2.05,2.188,3.846,'Ochre'),
                                    (17.476,.31,2.224,3.89,'Bronze')]:
        b.loft_x([(u,[(y,z-4.62) for y,z in corner(width,height,.945)])
                  for u in (x-depth*.5,x+depth*.5)],mat,.111,2)
    for sign in (-1,1):
        b.box(16.54,sign*2.193,-5.39,1.23,.24,2.48,'Black',.094,2)
        b.box(16.54,sign*2.309,-5.39,1.021,.098,2.157,'Bronze',.044,1)
        if sign==1:
            b.box(16.54,2.358,-5.39,.886,.098,1.96,'Ion',.041,2)
        else:
            fastener(b,16.54,-1,2.358,-5.39,.357)
    # Bridge bars leave an open through window to the roller.
    b.box(18.006,0,-4.55,1.294,3.879,8.75,'Facet',.171,2)
    b.box(22.855,0,-4.15,1.11,3.609,7.142,'Facet',.159,2)
    b.prism_xz([(17.33,-1.49),(17.33,.16),(18.22,.16),(19.04,-.61),
                    (22.841,-.61),(23.36,-1.213),(22.89,-1.75),(18.95,-1.75)],
                   -2.088,2.088,'Collar',.109,2)
    b.box(20.487,0,-7.60,5.71,3.842,1.197,'Facet',.112,2)
    for sign in (-1,1):
        for x,z,r in [(18.2,-7.83,.391),(22.759,-7.473,.359),(22.759,-1.192,.327)]:
            fastener(b,x,sign,2.06 if z>-2 else 1.91,z,r)
        # External guide rails flank the jaw stem, with a working slot.
        b.box(23.327,sign*1.74,-4.746,1.826,.584,6.24,'Collar',.092,2)
    wheel(b)
    b.prism_xz([(19.57,-.977),(19.57,-.453),(21.0,-.26),(23.89,2.655),
                (29.17,2.655),(32,.55),(32,-.756),(31.624,-.997),
                (29.09,-.299),(26.018,-.299),(24.941,-1.277),
                (24.941,-3.743),(23.161,-3.743),(22.438,-1.28)],
               -1.551,1.551,'Collar',.207,3)
    b.prism_xz([(28.804,-.221),(31.611,-.902),(31.47,-1.184),(28.871,-.56)],
               -1.467,1.467,'Satin',.055,2)
    # Dark moving carriage. The front half is a comb, with cast-in
    # heel recesses and a brighter serrated contact line above.
    a.box(23.981,0,-6.393,.921,2.544,4.891,'Black',.108,2)
    a.prism_xz([(24.184,-5.079),(31.538,-5.079),(31.538,-6.26),(29.779,-8.097),
                (24.184,-9.042)],-1.416,1.416,'Facet',.151,2)
    for i in range(9):
        x=24.682+i*.788
        a.prism_xz([(x-.359,-5.238),(x-.201,-4.789),(x+.126,-4.789),(x+.332,-5.238)],
                   -1.378,1.378,'Collar',.06,2)
    for sign in (-1,1):
        for i in range(6):
            x=24.897+i*.955
            a.box(x,sign*1.421,-7.283+.162*i,.443,.177,2.048,'Black',.068,2,(0,.106,0))


def swing(distance):
    return Matrix.Translation((0,0,-distance))


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    hilt(b)
    head(b,a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def camera_basis(alternate=True):
    # Use the game eye at 16:9, with the original mount for comparison.
    pitch,yaw,roll = (6.25,-25.,-5.) if alternate else (2.,-6.5,-10.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((50.,-18.8,-11.8)) if alternate else Vector((55.,-16.7,-12.55))
    inverse=turn.transposed()
    return inverse@(-mount)/(.92 if alternate else 1.),inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('Wrench studio')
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
            ('side',(11,145,-4),(11,0,-4),0,47),
            ('pickup',(-17,39,8),(8.6,0,-3.7),37,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(140,0,3),(12,0,-3.5),0,28),
            ('rear',(-111,0,-9),(0,0,-4),0,28),
            ('opposite',(11,-140,-4),(11,0,-4),0,47),
            ('glance',(-33,24,6),(6,0,-3),42,None),
            ('detail',(18,26,1),(23,0,-4),43,None),
            ('swing',(18,26,1),(23,0,-4),43,None),
            ('play-swing',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-swing','play-sun'):
            continue
        active = key in ('swing','play-swing')
        objs[1].matrix_world = swing(STROKE if active else 0.)
        level.default_value = 2.3 if active else .16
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
    for i in range(171):
        xform=swing(STROKE*i/170.)
        pts=[xform@v for v in action[0]]
        tree=BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        hits=fixed.overlap(tree)
        if hits:
            bf,af=hits[0]
            raise AssertionError(('swing overlap',i,body[0][body[1][bf][0]],pts[action[1][af][0]]))
        if i%10==0:
            gap=min(gap,min(fixed.find_nearest(v)[-1] for v in pts))
    assert gap>.06,('jaw clearance',gap)
    front=fixed.ray_cast(Vector((36,0,0)),Vector((-1,0,0)))[0]
    assert (front-Vector(SOCKETS['muzzle'])).length<.001
    assert max(p.x for p in action[0]) < 32.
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
    print('play',tip,'lamp',uv.min(axis=0),uv.max(axis=0),'gap',gap,flush=True)
    return dict(meshes=report,stroke_cm=STROKE,samples=171,contacts=grips,
                min_sampled_gap_cm=gap,tip720=tip,lamp720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'WrenchBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'WrenchStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'WrenchSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,0)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'WrenchBaked.blend'),compress=True)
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
    print('Wrench complete',flush=True)


if __name__=='__main__':
    main()
