"""Build Deagle r01 in background Blender with MA_ATELIER set outside Content.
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
from Vortex158 import connected, hollow

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Deagle158'
STUDY = '--study' in sys.argv
ION = (.92,.82,.52)
GLOW = 'f6eaBF'
SOCKETS = dict(grip_r=(0,0,-6.5),grip_l=(4,-1.5,-7.5),muzzle=(24.5,0,2.8))
STROKE = 3.6
SUFFIXES = ('_Open','_Action','_Mag')
MAG_GRIP = Vector((-2.,1.,-13.))


def palette():
    forge.MAT_DEFS.update({
        'Scale': ((.195,.203,.219),.06,.50,.671,(.42,.411,.323),6.32,(3,1,4),(0,0,0),0,.122,'grip'),
        'Satin': ((.683,.708,.748),.57,.226,.39,(.87,.87,.88),4.16,(5,2,1),(0,0,0),0,.059,'metal'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.397,.409,.415),.63,.266,.446,(.68,.683,.689),4.93,(1,6,3),(0,0,0),0,.051,'cast'),
        'Brass': ((.811,.612,.384),.81,.17,.335,(.838,.755,.609),2.9,(3,5,4),(0,0,0),0,.055,'metal'),
        'Blued': ((.156,.182,.244),.65,.203,.393,(.57,.56,.61),4.07,(1,3,6),(0,0,0),0,.068,'metal'),
        'Pale': ((.867,.889,.845),.09,.24,.37,(.97,.992,.92),5.,(1,2,2),(0,0,0),0,.048,'paint'),
        'Black': ((.112,.117,.13),.36,.30,.47,(.194,.196,.203),4.42,(1,2,4),(0,0,0),0,.061,'cast'),
    })
    mats=forge.build_procedural_materials(GLOW,1.8)
    for name in ('Facet','Collar','Satin','Blued'):
        studio.scuff(mats[name],(.558,.546,.528))
    # Molded crosshatch, baked into the graphite scales. Object-space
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


def mag_x(z):
    return .27*(z+6.5)-.437


def slope(b,x0,x1,z0,z1,y0,y1,material,bevel=.06,segments=2):
    points=[(mag_x(z)+x,z) for x,z in ((x0,z0),(x1,z0),(x1,z1),(x0,z1))]
    b.prism_xz(points,y0,y1,material,bevel,segments)


def grip(b,m):
    # The fixed palm and backstrap surround an open recess. Both loaded and
    # split views share the same vertices, tangents and texture islands.
    for s in (-1,1):
        slope(b,-2.18,2.196,-12.08,-3.73,s*1.073,s*1.729,'Facet',.162,3)
        slope(b,-2.073,1.912,-11.873,-4.831,s*1.42,s*1.953,'Scale',.151,3)
        x,z=mag_x(-4.474)-1.181,-4.474
        b.cyl(x,1.717*s,z,.182,.292,0.,'Black',18,'Y',.033,2)
        b.cyl(x,1.789*s,z,.112,.164,0.,'Collar',6,'Y',.028,1)
        for i in range(4):
            z=-5.499-.394*i
            slope(b,1.534,2.085,z-.119,z+.103,1.648*s,1.984*s,'Black',.059,2)
    slope(b,-2.305,-1.524,-12.08,-3.007,-1.497,1.497,'Black',.189,3)
    slope(b,1.538,2.304,-12.084,-3.011,-1.564,1.564,'Facet',.213,3)
    for i in range(13):
        z=-5.375-.498*i
        slope(b,-2.453,-2.056,z-.148,z+.139,-1.512,1.512,'Scale',.126,2)
    slope(m,-1.351,1.357,-12.659,-5.32,-.891,.891,'Collar',.134,3)
    slope(m,-1.097,1.118,-5.739,-5.029,-.805,.805,'Black',.121,3)
    for s in (-1,1):
        slope(m,-.941,.916,-11.95,-5.557,s*.86,.954*s,'Blued',.03,1)
        for i in range(5):
            z=-6.31-i*1.237
            m.cyl(mag_x(z),s*.94,z,.073,.178,0.,'Black',18,'Y',.022,1)
    m.box(mag_x(-12.122),0.,-12.586,5.086,3.724,.714,'Black',.16,3)
    m.box(mag_x(-12.144),0.,-12.884,4.998,3.619,.374,'Facet',.141,3)
    m.box(mag_x(-12.154),0.,-13.014,3.416,2.413,.219,'Black',.084,2)


def frame(b):
    b.prism_xz([(-4.767,.352),(21.932,.352),(21.174,-.689),(13.587,-.68),(11.638,-1.513),
                (7.341,-1.513),(6.612,-.481),(2.617,-.428),(1.554,-3.903),
                (-1.722,-3.935),(-3.228,-1.929),(-4.348,-1.152)],-1.711,1.711,'Facet',.17,3)
    b.box(8.254,0,.127,26.834,3.873,.485,'Black',.149,3)
    b.box(17.733,0.,-.755,7.037,2.668,.687,'Facet',.18,3)
    for s in (-1,1):
        b.box(17.772,s*1.244,-.835,6.661,.432,.559,'Black',.106,2)
        for i in range(5):
            b.box(15.074+i*1.337,s*1.467,-.871,.645,.167,.323,'Blued',.076,2)
        b.box(1.15,s*1.833,-.431,1.821,.644,.797,'Black',.166,3)
        for i in range(8):
            b.box(.505+i*.187,s*2.16,-.436,.113,.132,.572,'Collar',.042,2)
        b.prism_xz([(8.622,-.053),(12.23,-.053),(11.67,-.971),(8.912,-.971)],
                   s*1.531,s*1.986,'Black',.084,2)
        b.box(10.291,s*1.972,-.534,1.446,.136,.303,'Facet',.056,2)
        x=mag_x(-10.857)-1.209
        b.cyl(x,1.934*s,-10.857,.203,.347,0.,'Collar',22,'Y',.041,2)
        b.cyl(x,2.016*s,-10.857,.083,.176,0.,'Black',6,'Y',.024,1)
    # Retain the raised guard and trigger envelope of the fitted rifle glove.
    b.prism_xz([(1.866,-3.731),(6.037,-3.731),(7.132,-2.62),(7.132,.029),
                (6.421,.029),(6.421,-2.327),(5.735,-3.086),(1.937,-3.086)],
               -.872,.872,'Black',.129,2)
    b.prism_xz([(3.779,.178),(4.941,.271),(4.926,-.632),(4.491,-1.818),(3.578,-2.296),
                (4.035,-1.126)],-.398,.398,'Collar',.107,2)


def nose(b):
    # The fixed dark core remains visible through the translating carriage.
    b.cyl(19.165,0,2.8,10.219,.953,.759,'Blued',n=40,bevel=.051,segs=2)
    b.cyl(23.961,0,2.8,1.078,1.068,.781,'Black',n=40,bevel=.059,segs=3)
    b.cyl(24.16,0,2.8,.385,1.079,.991,'Collar',n=40,bevel=.034)
    b.cyl(15.618,0,2.8,.934,.839,mat='Black',n=36,bevel=.092)
    core=circle(1.)
    hollow(b,[(22.223,core),(22.223,octagon(1.951,.615,4.985,.83)),
              (23.465,octagon(1.951,.615,4.985,.83)),(24.362,octagon(1.541,1.063,4.537,.679)),
              (24.362,core)],'Satin',.072,2)
    b.box(22.315,0,.124,1.152,2.379,.629,'Facet',.171,3)
    b.box(22.557,0,.517,.612,1.994,.683,'Facet',.092,2)
    b.prism_xz([(22.25,4.774),(22.337,5.972),(22.731,5.972),(22.941,4.774)],
               -.271,.271,'Black',.084,2)
    b.cyl(22.331,0,5.639,.193,.177,mat='Ion',n=18,bevel=.064,segs=2)


def octagon(width,z0,z1,cut):
    return [(width,z0+cut),(width,z1-cut),(width-cut,z1),(-width+cut,z1),
            (-width,z1-cut),(-width,z0+cut),(-width+cut,z0),(width-cut,z0)]


def circle(radius):
    return [(radius*cos(tau*i/8-tau/16),2.8+radius*sin(tau*i/8-tau/16)) for i in range(8)]


def slide(a):
    bore=circle(1.278)
    middle=octagon(2.044,.52,4.923,.837)
    hollow(a,[(5.061,bore),(5.061,middle),(21.739,middle),(22.04,octagon(1.941,.616,4.81,.791)),(22.04,bore)],
           'Satin',.083,3)
    a.loft_x([(x,ring) for x,ring in [(-5.464,octagon(1.891,.703,4.18,.484)),
              (-3.859,octagon(2.162,.54,5.19,.722)),(.645,octagon(2.162,.54,5.19,.722)),
              (2.681,middle),(5.285,middle)]],'Satin',.067,2)
    # The two sloping graphite terraces and pale points share the moving assembly.
    a.prism_xz([(-6.498,1.09),(-5.803,3.203),(-4.305,4.299),(-3.96,3.479),
                (-4.754,.667),(-6.457,.743)],-1.649,1.649,'Black',.151,3)
    a.prism_xz([(-6.521,1.832),(-5.237,1.877),(-5.063,3.412),(-5.763,3.443),(-6.568,2.379)],
               -1.596,1.596,'Facet',.132,2)
    a.prism_xz([(-5.897,3.538),(-4.196,3.582),(-2.661,4.633),(-4.911,4.846)],
               -1.49,1.49,'Black',.102,2)
    a.box(-3.122,0,5.041,3.297,2.91,.603,'Blued',.125,2)
    for s in (-1,1):
        a.prism_xz([(-4.928,5.013),(-4.674,5.934),(-4.28,6.15),(-3.591,6.15),
                    (-2.732,5.167)],.246*s,1.243*s,'Black',.117,3)
        a.cyl(-4.727,s*.769,5.641,.374,.253,mat='Pale',n=20,bevel=.068,segs=2)
        a.prism_xz([(-4.913,1.154),(-3.962,3.63),(-.123,3.63),(1.335,1.154)],
                   1.937*s,2.192*s,'Collar',.074,3)
        a.prism_xz([(-3.704,1.572),(-3.122,3.149),(.175,3.149),(-.803,1.572)],
                   2.102*s,2.274*s,'Brass',.078,3)
        for x,z in [(-3.244,1.821),(-2.889,2.904),(-.312,2.9),(-.923,1.823)]:
            a.cyl(x,2.273*s,z,.096,.092,mat='Black',axis='Y',n=12,bevel=.031)
        a.prism_xz([(13.831,1.531),(20.893,1.531),(21.194,1.78),(21.194,2.088),
                    (20.966,2.353),(13.887,2.353),(13.581,2.066),(13.581,1.783)],
                   1.946*s,2.116*s,'Facet',.078,2)
        a.box(17.39,s*2.095,1.942,6.809,.136,.516,'Black',.066,2)
        a.prism_xz([(6.487,3.528),(11.831,3.528),(12.416,4.087),(5.897,4.087)],
                   1.981*s,2.122*s,'Blued',.051,2)
        a.box(9.186,s*2.106,3.84,4.634,.087,.171,'Black',.036,1)
        a.box(2.557,s*2.05,2.371,.165,.183,3.14,'Facet',.052,2,(0,-.611,0))
    a.box(8.512,0,4.909,6.98,1.99,.22,'Facet',.073,2)
    a.box(8.649,0,5.007,6.071,1.518,.134,'Black',.048,2)


def make_meshes():
    b,a,m=forge.GeoBuilder(),forge.GeoBuilder(),forge.GeoBuilder()
    frame(b)
    nose(b)
    grip(b,m)
    slide(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a,m),SUFFIXES)]


def angles(pitch,yaw,roll):
    return (Matrix.Rotation(radians(-yaw),4,'Z') @ Matrix.Rotation(radians(-pitch),4,'Y') @
            Matrix.Rotation(radians(roll),4,'X'))


def rack(t):
    return Matrix.Translation((-STROKE*t,0.,0.))


def magazine(t,held=False):
    # ArenaReloadMotion.cpp, including both exchange paths in reflected Y.
    def step(a,b):
        u=max(0.,min(1.,(t-a)/(b-a)))
        return u*u*(3.-2.*u)
    slide=step(.16,.255)-step(.535,.64)
    away=step(.255,.345)-step(.38,.535)
    pull=step(.17,.27)-step(.27,.47)
    seat=step(.56,.64)-step(.64,.735)
    rack_phase=step(.725,.785)-step(.785,.86)
    view=angles(16.+1.8*seat-3.*rack_phase,-19.+4.*pull,56.+3.*seat-6.*rack_phase)
    rest=Vector((2.,17.,-27.)) if held else view.inverted() @ Vector((0.,17.,-43.))
    grip=(MAG_GRIP+Vector((-.27,0.,-1.))*10.*slide).lerp(rest,away)
    return Matrix.Translation(grip) @ angles(-12*away,8*away,15*away) @ Matrix.Translation(-MAG_GRIP)


def camera_basis(alternate=True):
    turn=angles(1.,-16.,-5.) if alternate else angles(2.,-6.5,-10.)
    mount=Vector((55.,-16.7,-12.35)) if alternate else Vector((55.,-16.7,-12.55))
    inverse=turn.to_3x3().transposed()
    return inverse@(-mount)/.965,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('Deagle studio')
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
    for key,eye,target,lens,scale in [
            ('side',(10,145,-4),(10,0,-4),0,40),
            ('pickup',(-18,42,9),(8,0,-3.8),40,None),
            ('play',None,None,0,None),('ads',None,None,0,None),
            ('front',(132,0,-4),(0,0,-4),0,35),('rear',(-128,0,-4),(0,0,-4),0,35),
            ('opposite',(10,-140,-4),(10,0,-4),0,40),
            ('exchange',(-18,52,7),(8,0,-8.7),46,None),
            ('rack',(-18,42,9),(8,0,-3.8),40,None),
            ('play-rack',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('rear','opposite','play-sun','rack'):
            continue
        objs[1].matrix_world=rack(float('rack' in key))
        objs[2].matrix_world=magazine(.255) if key=='exchange' else Matrix.Identity(4)
        if eye is None:
            pose_camera(cam,True)
            if key=='ads':
                cam.location=Vector((-54,0,9.05))
                cam.rotation_euler=Matrix(((0,-1,0),(0,0,1),(-1,0,0))).transposed().to_euler()
        else:
            forge.point_camera(cam,eye,target,lens,scale)
        if key=='play-sun':
            sc.world.color=(.47,.61,.83)
            bpy.ops.object.light_add(type='SUN')
            sun=bpy.context.object
            sun.rotation_euler=(.46,-.36,.18)
            sun.data.energy=3.4
        sc.render.filepath=str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
    objs[1].matrix_world=objs[2].matrix_world=Matrix.Identity(4)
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
            expected = ['Chassis_'+NAME]+(['Ion'] if obj==objs[0] or obj==objs[-1] else [])
            assert sorted(mats)==expected, mats
        report[obj.name] = dict(triangles=len(faces),bounds=studio.bounds(pts),slots=mats,
                                min_edge_cm=shortest,min_area_cm2=min_area)
        print(obj.name,report[obj.name],flush=True)
        pieces.append((pts,faces))
    body,action,mag=pieces[:3]
    fixed=BVHTree.FromPolygons(*body,all_triangles=True)
    connected(body[1],body[0],fixed)
    for points,faces in (action,mag):
        connected(faces,points,BVHTree.FromPolygons(points,faces,all_triangles=True))
    def sweep(part,matrices):
        gap=100.
        for i,xform in enumerate(matrices):
            pts=[xform@v for v in part[0]]
            tree=BVHTree.FromPolygons(pts,part[1],all_triangles=True)
            hits=fixed.overlap(tree)
            if hits:
                bf,af=hits[0]
                raise AssertionError(('overlap',i,body[0][body[1][bf][0]],pts[part[1][af][0]]))
            if i%30==0:gap=min(gap,min(fixed.find_nearest(v)[-1] for v in pts))
        assert gap>.031,('close',gap)
        return gap
    slide_gap=sweep(action,(rack(i/120.) for i in range(121)))
    mag_gap=[sweep(mag,(magazine(.16+i*.002,held) for i in range(241))) for held in (False,True)]
    front=max(v.x for v in body[0])
    lower,upper=studio.bounds([v for v in body[0] if v.x>front-.01])
    assert all(abs((lower[i]+upper[i])*.5-SOCKETS['muzzle'][i])<.01 for i in range(3))
    lower,upper=studio.bounds([v for v in body[0] if v.x>=front-1.5])
    assert abs((lower[2]+upper[2])*.5-2.8)<.12 and abs(lower[1]+upper[1])<.02
    grip=[]
    for side in (-1,1):
        hit=fixed.ray_cast(Vector((0,side*7,-6.5)),Vector((0,-side,0)))[0]
        assert hit and 1.48<abs(hit.y)<2.13,hit
        grip.append(list(hit))
    if exported:
        def signatures(components):
            def point(p):return tuple(round(c,4) for c in p)
            return sorted(tuple(sorted(point(pts[i]) for i in face)) for pts,faces in components for face in faces)
        assert signatures([body,mag])==signatures([pieces[3]]),'split mismatch'
    eye,forward,up=camera_basis()
    side=forward.cross(up)
    def project(p):
        ray=Vector(p)-eye
        f=640/tan(radians(37))/ray.dot(forward)
        return [640+ray.dot(side)*f,360-ray.dot(up)*f]
    tip=project(SOCKETS['muzzle'])
    screen=project((-4.727,0.,5.641))
    print('play',tip,'sight',screen,'clearances',slide_gap,mag_gap,flush=True)
    return dict(meshes=report,stroke_cm=STROKE,samples=121,mag_samples=241,contacts=grip,
                min_slide_gap_cm=slide_gap,min_mag_gap_cm=mag_gap,tip720=tip,rear720=screen)


def atlas_clearance(parts):
    # The complete body is a union of two already packed meshes.
    return min(studio.atlas_gap([parts[i],parts[j]]) for i,j in ((0,1),(1,2),(0,2)))


def assemble(parts):
    bpy.ops.object.select_all(action='DESELECT')
    for part in [parts[2],parts[0]]:
        new=part.copy()
        new.data=part.data.copy()
        bpy.context.collection.objects.link(new)
        new.select_set(True)
    bpy.context.view_layer.objects.active=new
    bpy.ops.object.join()
    new.name='SM_'+NAME
    new.hide_render=True
    new.hide_set(True)
    return new


def audit():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    objs = []
    for suffix in SUFFIXES+('',):
        name = 'SM_'+NAME+suffix
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=str(ROOT/'fbx'/(name+'.fbx')),use_custom_normals=True)
        added = set(bpy.data.objects)-before
        assert len(added)==1
        obj = added.pop()
        assert obj.name==name and obj.type=='MESH'
        objs.append(obj)
    report = measure(objs,exported=True)
    report['atlas_gap_px'] = atlas_clearance(objs)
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'DeagleBaked.blend'))
        forge.configure_cycles(bpy.context.scene,samples=8,use_gpu=True)
        render([bpy.data.objects['SM_'+NAME+suffix] for suffix in SUFFIXES],ROOT/'review')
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'DeagleStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'DeagleSource.blend'),compress=True)
    print('All atlas pairs',atlas_clearance(objs))
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,1.8)
    complete=assemble(objs)
    complete.hide_set(False)
    for obj in [*objs,complete]:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    complete.hide_set(True)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'DeagleBaked.blend'),compress=True)
    render(objs,folder)
    result = audit()
    rig = dict(id=NAME,**SOCKETS,ion=ION)
    for key in ('triangles','bounds'):
        rig[key] = {name:entry[key] for name,entry in result['meshes'].items()}
        for name,value in rig[key].items():
            if name=='SM_'+NAME:
                if key=='triangles':
                    assert value==rig[key][name+'_Open']+rig[key][name+'_Mag']
                continue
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
    print('Deagle complete',flush=True)


if __name__=='__main__':
    main()
