"""Build Veil r01 in background Blender with MA_ATELIER set outside Content.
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
NAME = 'Veil158'
STUDY = '--study' in sys.argv
ION = (.18116,.72306,.58408)
GLOW = '76ddc9'
SOCKETS = dict(grip_r=(0,0,-6.5),grip_l=(4,-1.5,-7.5),muzzle=(28.5,0,.6))
STROKE = 2.6
SUFFIXES = ('_Open','_Action','_Mag')
MAG_GRIP = Vector((-4.1,1.,-12.2))


def palette():
    forge.MAT_DEFS.update({
        'Scale': ((.247,.246,.176),.06,.50,.671,(.42,.411,.323),6.32,(3,1,4),(0,0,0),0,.122,'grip'),
        'Satin': ((.749,.746,.739),.71,.174,.352,(.87,.87,.88),4.16,(5,2,1),(0,0,0),0,.059,'metal'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.397,.409,.415),.63,.266,.446,(.68,.683,.689),4.93,(1,6,3),(0,0,0),0,.051,'cast'),
        'Jade': ((.214,.612,.521),.384,.22,.352,(.574,.912,.767),5.,(4,2,1),(0,0,0),0,.082,'paint'),
        'Blued': ((.156,.182,.244),.65,.203,.393,(.57,.56,.61),4.07,(1,3,6),(0,0,0),0,.068,'metal'),
        'Pale': ((.867,.889,.845),.09,.24,.37,(.97,.992,.92),5.,(1,2,2),(.62,.673,.543),.47,.048,'paint'),
        'Black': ((.112,.117,.13),.36,.30,.47,(.194,.196,.203),4.42,(1,2,4),(0,0,0),0,.061,'cast'),
    })
    mats=forge.build_procedural_materials(GLOW,1.8)
    for name in ('Facet','Collar','Satin','Blued'):
        studio.scuff(mats[name],(.558,.546,.528))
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


def mag_x(z):
    return .27*(z+6.5)-.476


def slope(b,x0,x1,z0,z1,y0,y1,material,bevel=.06,segments=2):
    points=[(mag_x(z)+x,z) for x,z in ((x0,z0),(x1,z0),(x1,z1),(x0,z1))]
    b.prism_xz(points,y0,y1,material,bevel,segments)


def grip(b,m):
    # The fixed palm and backstrap surround an open recess. Both loaded and
    # split views share the same vertices, tangents and texture islands.
    for s in (-1,1):
        slope(b,-2.18,2.196,-12.08,-3.73,s*1.073,s*1.729,'Facet',.162,3)
        slope(b,-2.037,1.784,-11.873,-4.831,s*1.42,s*1.844,'Scale',.151,3)
        x,z=mag_x(-4.474)-1.181,-4.474
        b.cyl(x,1.717*s,z,.182,.292,0.,'Black',18,'Y',.033,2)
        b.cyl(x,1.789*s,z,.112,.164,0.,'Collar',6,'Y',.028,1)
        for i in range(4):
            z=-5.499-.394*i
            slope(b,1.57,1.999,z-.119,z+.103,1.648*s,1.874*s,'Black',.059,2)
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
    m.box(mag_x(-12.122),0.,-12.586,4.818,3.673,.714,'Black',.16,3)
    m.box(mag_x(-12.144),0.,-12.884,4.547,3.542,.374,'Facet',.141,3)
    m.box(mag_x(-12.154),0.,-13.014,3.416,2.413,.219,'Black',.084,2)


def icon(b):
    # Fixed inset just below the moving face. On the rear view the positive
    # Blender Y side reads left. A single planar arrow and three hatch marks
    # are tagged independently so the blocked state is visible without hue.
    b.box(-5.295,0.,-1.323,1.296,3.757,2.692,'Facet',.317,3)
    b.box(-5.816,0.,-1.232,.541,3.471,2.273,'Blued',.198,3)
    b.box(-6.066,0.,-1.209,.148,3.128,1.965,'Black',.057,2)
    # Local YZ extrusions, viewed along +X.
    def glyph(points,arrow=False):
        if arrow:
            points=[(.821*x+.225,y) for x,y in points]
        turn=Matrix.Translation((-6.131,0.,-1.196))@Matrix.Rotation(radians(90),4,'Z')
        b.prism_xz(points,-.029,.059,'Ion',.012,1,turn)
    glyph([(1.386,.324),(.829,.793),(.829,.484),(-.234,.484),(-.527,.395),(-.701,.164),
           (-.738,-.144),(-.641,-.449),(-.386,-.656),(.498,-.656),(.498,-.386),(-.283,-.386),
           (-.408,-.276),(-.444,-.112),(-.417,.075),(-.272,.197),(.829,.197),(.829,-.126)],True)
    for i in range(3):
        x=-.831-.281*i
        glyph([(x-.003,-.513),(x+.296,.513),(x+.144,.513),(x-.155,-.513)])


def frame(b):
    b.prism_xz([(-5.425,.036),(17.775,.036),(17.498,-1.966),(16.731,-2.741),(10.04,-2.741),
                (9.364,-3.411),(4.138,-3.411),(2.857,-4.513),(-1.784,-4.513),
                (-2.872,-3.18),(-4.963,-2.966)],-1.645,1.645,'Facet',.198,3)
    b.box(6.161,0.,-.342,22.931,3.684,.774,'Black',.118,3)
    b.box(13.486,0.,-2.66,6.757,2.834,.672,'Blued',.168,3)
    for s in (-1,1):
        b.box(13.593,s*1.488,-2.405,6.478,.407,.607,'Black',.068,2)
        b.box(13.691,s*1.683,-2.603,5.76,.156,.209,'Collar',.048,1)
        b.box(2.993,s*1.744,-1.152,2.481,.402,.886,'Black',.138,3)
        b.box(3.02,s*1.902,-1.083,2.28,.259,.623,'Collar',.11,2)
        for i in range(3):
            b.box(3.105,s*2.019,-.876-.184*i,1.768,.124,.104,'Black',.029,1)
        b.prism_xz([(7.119,-.687),(8.702,-.687),(9.079,-1.419),(7.553,-1.419)],
                   s*1.491,s*1.983,'Blued',.094,3)
        for x in (.449,10.112):
            b.cyl(x,s*1.569,-1.276,.349,.247,0.,'Gunmetal',20,'Y',.047,2)
    # A strap between two finger pads and a recessed lever.
    b.prism_xz([(5.987,-6.374),(7.487,-6.374),(8.844,-5.64),(9.693,-1.305),
                (8.706,-1.305),(7.94,-5.113),(7.233,-5.513),(6.114,-5.686)],
               -.669,.669,'Facet',.135,3)
    b.box(3.951,0,-6.074,4.88,.294,.124,'Facet',.047,2)
    b.prism_xz([(3.226,-1.395),(4.998,-1.395),(5.38,-2.757),(5.041,-3.41),
                (4.317,-3.879),(4.794,-3.1),(4.326,-2.493)],
               -.429,.429,'Collar',.105,2)
    b.prism_xz([(-5.494,-1.562),(-2.814,-1.508),(.343,-1.636),(.367,-4.797),
                (-1.779,-4.797),(-2.995,-3.191),(-5.25,-2.811)],-1.485,1.485,'Black',.202,3)
    icon(b)


def nose(b):
    b.box(17.596,0.,-.956,1.258,2.85,1.877,'Blued',.186,3)
    b.cyl(18.649,0,.6,1.458,1.082,0.,'Collar',36,'X',.097,3)
    b.cyl(18.982,0,.6,.85,1.565,0.,'Black',36,'X',.101,3)
    b.cyl(23.673,0,.6,9.455,2.035,1.175,'Black',48,'X',.14,3)
    b.cyl(26.988,0,.6,2.305,1.348,.755,'Blued',48,'X',.096,3)
    b.cyl(25.937,0,.6,.417,1.358,0.,'Black',36,'X',.055,2)
    b.cyl(28.197,0,.6,.606,2.045,1.348,'Collar',48,'X',.097,3)
    b.cyl(19.637,0,.6,1.357,2.063,1.914,'Facet',44,'X',.055,2)
    b.cyl(21.813,0,.6,.633,2.086,1.937,'Jade',48,'X',.045,2)
    for x in (21.386,22.245):
        b.cyl(x,0,.6,.152,2.07,1.962,'Blued',48,'X',.029,2)
    for i in range(32):
        q=tau*i/32.
        b.box(19.693,2.011*cos(q),.6+2.011*sin(q),.775,.187,.122,'Blued',.032,1,(q,0.,0.))


def slide(a):
    # Separate crown, including the crisp side flutes and pale sight dots.
    cross=[(-1.795,.171),(1.795,.171),(1.855,1.942),(1.432,2.743),
           (.928,3.046),(-.928,3.046),(-1.432,2.743),(-1.855,1.942)]
    a.loft_x([(x,[(y*scale,z) for y,z in cross]) for x,scale in
              [(-5.51,.842),(-4.995,1.),(16.774,1.),(17.638,.861)]],'Blued',.113,3)
    a.box(-5.445,0.,1.543,.426,2.797,1.947,'Black',.146,3)
    for side in (-1,1):
        for i in range(6):
            x=-4.517+i*.731
            a.prism_xz([(x,.409),(x+.381,.409),(x+.986,2.335),(x+.605,2.335)],
                       side*1.534,side*1.883,'Black',.067,2)
            a.prism_xz([(x+.027,.459),(x+.122,.459),(x+.697,2.311),(x+.601,2.311)],
                       side*1.805,side*1.915,'Collar',.025,1)
        a.box(9.328,side*1.621,2.383,15.54,.203,.125,'Collar',.039,2,
              (radians(-side*58),0.,0.))
    a.box(5.755,0.,3.017,5.096,1.924,.209,'Facet',.082,2)
    a.box(-3.967,0.,2.983,2.565,2.615,.436,'Black',.118,3)
    for side in (-1,1):
        a.prism_xz([(-4.986,3.045),(-4.835,4.09),(-3.694,4.09),(-3.073,3.045)],
                   side*.354,side*1.233,'Blued',.134,3)
        a.cyl(-4.846,side*.816,3.681,.246,.207,0.,'Pale',20,'X',.043,2)
    a.box(16.061,0.,3.134,2.027,1.484,.415,'Black',.098,3)
    a.prism_xz([(15.361,3.104),(15.43,4.09),(16.347,4.09),(16.847,3.104)],
               -.313,.313,'Blued',.101,3)
    a.cyl(15.419,0.,3.651,.242,.19,0.,'Pale',20,'X',.043,2)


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
    view=angles(16.,-19.+4.*pull,56.)
    rest=Vector((2.,17.,-27.)) if held else view.inverted() @ Vector((0.,17.,-43.))
    grip=(MAG_GRIP+Vector((-.27,0.,-1.))*9.5*slide).lerp(rest,away)
    return Matrix.Translation(grip) @ angles(-12*away,8*away,15*away) @ Matrix.Translation(-MAG_GRIP)


def camera_basis(alternate=True):
    turn=angles(3.5,-15.,-8.) if alternate else angles(2.,-6.5,-10.)
    mount=Vector((52.,-15.33,-10.51)) if alternate else Vector((55.,-16.7,-12.55))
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
    sc.world = bpy.data.worlds.new('Veil studio')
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
    # The three UV1 states are previewed independently of the baked chassis.
    mesh=objs[0].data
    ready=bpy.data.materials['Ion']
    dark=ready.copy()
    amber=ready.copy()
    for mat,rgb,glow in [(dark,(.124,.139,.153),.01),(amber,(.94,.325,.025),2.9)]:
        node=next(n for n in mat.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
        node.inputs['Base Color'].default_value=(*rgb,1.)
        node.inputs['Emission Color'].default_value=(*rgb,1.)
        node.inputs['Emission Strength'].default_value=glow
    group=[(p,p.center.y<-.466) for p in mesh.polygons if mesh.materials[p.material_index]==ready]
    slot=mesh.materials.find(ready.name)
    mesh.materials.append(dark)
    mesh.materials.append(amber)
    inactive=len(mesh.materials)-2
    for key,eye,target,lens,scale in [
            ('side',(10,145,-4),(10,0,-4),0,40),
            ('pickup',(-18,42,9),(8,0,-3.8),43,None),
            ('play',None,None,0,None),('spent',None,None,0,None),('blocked',None,None,0,None),
            ('front',(132,0,-4),(0,0,-4),0,35),('rear',(-128,0,-4),(0,0,-4),0,35),
            ('opposite',(10,-140,-4),(10,0,-4),0,40),
            ('exchange',(-18,52,7),(8,0,-8.7),46,None),
            ('rack',(-18,42,9),(8,0,-3.8),43,None),
            ('play-rack',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('rear','opposite','play-sun','rack','spent'):
            continue
        for p,hatch in group:
            p.material_index=inactive+1 if key=='blocked' else inactive if hatch or key=='spent' else slot
        objs[1].matrix_world=rack(float('rack' in key))
        objs[2].matrix_world=magazine(.255) if key=='exchange' else Matrix.Identity(4)
        if eye is None:
            pose_camera(cam,True)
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
    for p,hatch in group:
        p.material_index=slot
    mesh.materials.pop(index=inactive+1)
    mesh.materials.pop(index=inactive)


def tags(ob,write=False):
    mesh=ob.data
    if write:
        if len(mesh.uv_layers)==1:
            mesh.uv_layers.new(name='Recall',do_init=False)
        mesh.uv_layers.active_index=0
        mesh.uv_layers[0].active_render=True
    assert len(mesh.uv_layers)==2
    data=mesh.uv_layers[1].data
    triangles=[0,0]
    for p in mesh.polygons:
        target=(0.,0.)
        if mesh.materials[p.material_index].name.partition('.')[0]=='Ion':
            group=int(p.center.y<-.466)
            assert all((mesh.vertices[i].co.y<-.466)==bool(group) for i in p.vertices)
            target=(.75 if group else .25,.5)
            triangles[group]+=len(p.vertices)-2
        for i in p.loop_indices:
            if write:
                data[i].uv=target
            assert all(abs(x-y)<.00001 for x,y in zip(data[i].uv,target))
    assert min(triangles)>0
    return triangles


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
    grip=[]
    for side in (-1,1):
        hit=fixed.ray_cast(Vector((0,side*7,-6.5)),Vector((0,-side,0)))[0]
        assert hit and 1.48<abs(hit.y)<2.13,hit
        grip.append(list(hit))
    rows=None
    if exported:
        rows=tags(objs[0])
        assert tags(objs[3])==rows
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
    screen=project((-6.159,0.,-1.196))
    print('play',tip,'icon',screen,'clearances',slide_gap,mag_gap,flush=True)
    return dict(meshes=report,stroke_cm=STROKE,samples=121,mag_samples=241,contacts=grip,
                min_slide_gap_cm=slide_gap,min_mag_gap_cm=mag_gap,tip720=tip,icon720=screen,uv1=rows)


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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'VeilBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VeilStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VeilSource.blend'),compress=True)
    print('All atlas pairs',atlas_clearance(objs))
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,1.8)
    tags(objs[0],True)
    complete=assemble(objs)
    # Joining a single-UV insert can initialize extra corners with UV0.
    tags(complete,True)
    complete.hide_set(False)
    for obj in [*objs,complete]:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    complete.hide_set(True)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VeilBaked.blend'),compress=True)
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
    print('Veil complete',flush=True)


if __name__=='__main__':
    main()
