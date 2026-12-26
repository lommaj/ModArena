"""Build Injector r01 in background Blender with MA_ATELIER set outside Content.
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
from Vortex158 import connected, hollow, section

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Injector158'
STUDY = '--study' in sys.argv
ION = (.16,1.,.66)
GLOW = '68ffd7'
SOCKETS = dict(grip_r=(1,0,-8),grip_l=(18,0,-5),muzzle=(43.,0,1.15))
STROKE = 3.3
SUPPORT = (24.,-1.35,-4.53)


def palette():
    forge.MAT_DEFS.update({
        'Scale': ((.195,.203,.219),.06,.50,.671,(.42,.411,.323),6.32,(3,1,4),(0,0,0),0,.122,'grip'),
        'Satin': ((.683,.708,.748),.57,.226,.39,(.87,.87,.88),4.16,(5,2,1),(0,0,0),0,.059,'metal'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.397,.409,.415),.63,.266,.446,(.68,.683,.689),4.93,(1,6,3),(0,0,0),0,.051,'cast'),
        'Pad': ((.516,.218,.156),.04,.49,.727,(.85,.412,.28),4.63,(4,2,2),(0,0,0),0,.095,'grip'),
        'Blued': ((.156,.182,.244),.65,.203,.393,(.57,.56,.61),4.07,(1,3,6),(0,0,0),0,.068,'metal'),
        'Pale': ((.863,.801,.69),.09,.24,.37,(.97,.992,.92),5.,(1,2,2),(0,0,0),0,.048,'paint'),
        'Glass': ((.023,.117,.115),.38,.115,.185,(.111,.311,.264),4.71,(2,2,6),(0,0,0),0,.017,'metal'),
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


def grip(b):
    # Slim grip with molded rubber backing and an open loop guard.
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
    slope(b,-1.76,1.84,-12.04,-3.03,-1.22,1.22,'Black',.15,2)
    b.prism_xz([(-2.95,-12.01),(10.2,-12.01),(14.3,-10.55),(19.25,-6.01),(20.54,-6.49),
                (15.31,-11.66),(10.55,-13.38),(-2.95,-13.38)],-1.466,1.466,'Facet',.23,3)
    b.prism_xz([(11.14,-12.476),(9.89,-12.83),(11.36,-1.883),(13.165,-1.786)],
               -1.09,1.09,'Black',.262,2)
    b.prism_xz([(3.779,.178),(4.941,.271),(4.926,-.632),(4.491,-1.818),(3.578,-2.296),
                (4.035,-1.126)],-.398,.398,'Collar',.107,2)
    b.prism_xz([(-3.59,.426),(14.21,.426),(14.126,-2.41),(6.937,-.411),
                (2.79,-.411),(1.413,-3.98),(-1.543,-3.917),(-3.624,-1.094)],-1.65,1.65,'Black',.162,2)
    for s in (-1,1):
        b.cyl(10.68,1.409*s,-12.49,.261,.542,0.,'Satin',20,'Y',.053,2)
        b.cyl(10.68,1.541*s,-12.49,.116,.296,0.,'Black',6,'Y',.038)
    b.v=[(x+1.437,y,z-1.5) for x,y,z in b.v]


def panel(b,x,length,y,z,width,height,bevel,mat,r=.069):
    w,h=width/2,height/2
    ring=[(y+dy,z+dz) for dy,dz in [(-w+bevel,-h),(w-bevel,-h),(w,-h+bevel),(w,h-bevel),
            (w-bevel,h),(-w+bevel,h),(-w,h-bevel),(-w,-h+bevel)]]
    b.loft_x([(x-length/2,ring),(x+length/2,ring)],mat,r,2)


def toe(b):
    # Broad blunt contact face. Recessed grooves between the four ribs.
    for x,l,w,h,r,m in [(35.6,4.,9.16,14.5,2.801,'Black'),(37.7,3.72,10.1,16.,3.19,'Pale'),
                        (40.06,1.88,9.5,15.726,2.92,'Facet'),(41.17,1.758,8.74,14.76,2.526,'Black'),
                        (42.015,1.2,8.32,14.39,2.401,'Pad')]:
        panel(b,x,l,0,1.15,w,h,r,m,.219)
    for i in range(5):
        z=1.15+2.575*(i-2)
        panel(b,42.561,.878,0,z,7.84 if 0<i<4 else 5.54,2.245,.717,'Pad',.213)
    for s in (-1,1):
        b.prism_xz([(35.8,-4.875),(37.47,-5.827),(39.71,-4.007),(39.71,6.516),(37.47,8.02),
                    (35.8,6.343)],4.216*s,5.19*s,'Pale',.225,3)
        b.box(38.843,5.18*s,1.16,1.358,.368,5.422,'Black',.158,2)
        b.box(38.898,5.357*s,1.16,.593,.155,3.895,'Ion',.07,2)
        for z in (-2.722,5.04):
            bolt(b,37.478,s*5.146,z,.369)


def bolt(b,x,y,z,r):
    s=1 if y>0 else -1
    b.cyl(x,y,z,.212,r,0.,'Black',18,'Y',.041,2)
    b.cyl(x,y+s*.112,z,.102,r*.68,0.,'Satin',12,'Y',.026,1)
    b.cyl(x,y+s*.168,z,.08,r*.33,0.,'Black',6,'Y',.021)


def bridge(b):
    b.prism_xz([(-6.973,-1.306),(-6.93,3.775),(35.89,3.911),(36.036,-4.59),(17.921,-4.59),
                (16.44,-3.748),(12.93,-3.748),(10.32,-1.27)],-2.843,2.843,'Black',.319,3)
    b.box(22.94,0,-4.96,12.136,5.3,2.063,'Pad',.381,3)
    for i in range(8):
        b.box(18.056+1.383*i,0,-5.617,1.189,5.586,1.401,'Pad',.211,2)
    for s in (-1,1):
        b.prism_xz([(-6.54,.016),(-6.11,3.644),(-4.604,5.22),(1.35,5.22),(3.18,3.89),
                    (14.836,3.89),(16.008,3.096),(21.969,3.096),(22.896,3.76),
                    (31.728,3.76),(34.077,1.658),(34.077,-1.21),(31.68,-3.347),
                    (20.252,-3.347),(17.633,-.625),(9.82,-.625),(8.644,.356),
                    (2.077,.356),(.844,-.855),(-4.943,-.855)],
                    2.497*s,3.673*s,'Pale',.202,3)
        b.prism_xz([(17.947,-.382),(19.855,1.959),(32.283,1.959),(32.658,.282),(31.211,-1.963),
                    (20.139,-1.963)],3.497*s,3.832*s,'Pale',.123,2)
        for x in (22.,23.09,24.18):
            b.box(x,3.842*s,-.072,.541,.177,2.151,'Black',.081,2,(0,-.534,0))
        for x,z in [(-4.6,2.81),(12.,1.55),(30.9,.184)]:
            bolt(b,x,s*(3.813 if x>29 else 3.626),z,.395)
        b.box(19.,3.041*s,3.756,5.16,1.013,.987,'Black',.211,3)
        b.box(19.,3.582*s,3.756,3.101,.196,.327,'Ion',.088,2)
        b.prism_xz([(14.041,-1.763),(15.176,-3.11),(17.861,-3.11),(16.581,-1.763)],
                   2.741*s,2.99*s,'Facet',.116,2)
    b.box(32.924,0,4.525,6.457,5.626,2.031,'Facet',.415,3)

def capsule(b,a):
    z=7.27
    # A sealed cartridge retained by two broad ferrules and two cage hoops.
    b.cyl(20.68,0,z,19.186,2.523,0.,'Glass',32,'X',.273,3)
    b.cyl(20.68,0,z,16.894,2.582,0.,'Ion',32,'X',.346,3)
    for x,l,r in [(11.864,2.788,3.372),(18.298,.854,2.91),(23.895,.854,2.91),(29.724,2.814,3.33)]:
        b.cyl(x,0,z,l,r,0.,'Satin',32,'X',.171,3)
        if l>1.:
            b.cyl(x+.199,0,z,.993,r+.072,0.,'Facet',32,'X',.082,2)
            b.box(x,0,5.08,l,5.809,3.677,'Facet',.388,3)
            for s in (-1,1):
                bolt(b,x,3.288*s,z,.341)
    b.box(21.054,0,9.704,19.894,1.667,.691,'Facet',.227,3)
    b.box(21.054,0,10.076,19.12,.66,.128,'Collar',.059,2)
    b.box(20.87,0,4.296,18.637,5.599,.874,'Black',.189,2)
    b.cyl(32.073,0,z,2.678,2.665,0.,'Black',24,'X',.328,3)
    b.box(32.022,0,6.835,2.491,3.343,4.975,'Facet',.511,3)
    # Static silver guide. The cap rides on its outside without crossing
    # either the rear monitor or the leading ferrule at full extension.
    b.cyl(6.22,0,z,9.812,1.754,0.,'Satin',32,'X',.145,2)
    b.cyl(1.139,0,z,3.378,2.644,0.,'Black',32,'X',.32,3)
    b.box(1.056,0,5.197,3.157,4.301,3.647,'Facet',.326,3)

    def sleeve(x0,x1,r0,r1,mat):
        inner=section(r0,r0,z,1.,32)
        outer=section(r1,r1,z,1.,32)
        hollow(a,[(x0,inner),(x0,outer),(x1,outer),(x1,inner)],mat,.094,2)
    sleeve(6.589,10.128,1.923,2.612,'Facet')
    sleeve(7.134,8.427,2.469,2.94,'Black')
    sleeve(7.376,7.825,2.849,3.06,'Satin')
    sleeve(9.619,10.227,2.337,2.922,'Collar')


def display(b):
    panel(b,-5.609,4.144,0,3.913,8.86,9.415,.99,'Facet',.254)
    panel(b,-7.886,1.287,0,3.897,9.056,9.616,1.022,'Black',.189)
    panel(b,-8.406,.575,0,3.933,8.713,9.248,.909,'Collar',.119)
    panel(b,-8.636,.388,0,3.934,8.425,9.,.772,'Black',.084)
    panel(b,-8.789,.296,0,4.657,7.621,6.887,.548,'Glass',.044)
    for y in (-1.934,0,1.934):
        b.box(-8.815,y,.499,.231,1.485,.687,'Facet',.102,2)
        b.box(-8.949,y,.499,.117,1.067,.391,'Ion',.052,2)
    for s in (-1,1):
        b.box(-5.096,4.345*s,4.134,2.457,.417,7.568,'Black',.199,2)
        bolt(b,-5.364,4.507*s,6.652,.347)
        bolt(b,-5.364,4.507*s,1.293,.347)
    # Interleave columns so that an unlit segment cannot mask the other
    # waveform and neither intersects the glass of another column.
    points=[0.]*33
    points[9:23]=[.0,.135,.531,.123,0.,-.649,-.174,2.279,.513,-1.287,-.242,.218,.108,.0]
    for i in range(32):
        y=(15.5-i)*.213
        b.box(-8.963,y+.053,4.67,.144,.099,.315,'Ion',.012,1)
        dz=points[i+1]-points[i]
        b.box(-8.963,y-.053,4.67+.5*(points[i]+points[i+1]),.144,.099,.315+abs(dz),'Ion',.012,1)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    grip(b)
    bridge(b)
    capsule(b,a)
    toe(b)
    display(b)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def stroke(t):
    return Matrix.Translation((-STROKE*t,0,0))


def camera_basis(alternate=True):
    # Fitted contact tool framing and base Mender pose.
    pitch,yaw,roll = (0.,-21.,-3.) if alternate else (2.,-5.5,-15.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((57.6,-21.34,-13.69)) if alternate else Vector((52.,-16.2,-12.25))
    inverse=turn.transposed()
    return inverse@(-mount)/(.96 if alternate else 1.),inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


def pose_camera(camera,alternate=False):
    eye,forward,up=camera_basis(alternate)
    camera.location=eye
    camera.rotation_euler=Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    camera.data.type='PERSP'
    camera.data.sensor_fit='HORIZONTAL'
    camera.data.sensor_width=36
    camera.data.lens=18/tan(radians(37 if alternate else 38))


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Injector studio')
    sc.world.color = (.044,.068,.115)
    sc.cycles.use_denoising = True
    sc.cycles.samples = 6 if STUDY else 18
    for eye,size,power,rgb in [
            ((35,36,47),37,45000,(1.,.9,.81)), ((27,-35,21),30,62000,(.64,.82,1.)),
            ((-35,16,14),23,21000,(.96,.98,1.)), ((13,18,-48),27,13000,(.82,.93,1.)),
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
    # Review-only lamp masks. The two waveform columns share one Ion slot
    # in the exported mesh. Separate them for off and active studio views.
    body=objs[0].data
    off=bpy.data.materials.new('Unlit ECG')
    off.diffuse_color=(.002,.009,.009,1.)
    off_index=len(body.materials)
    body.materials.append(off)
    trace=[]
    for poly in body.polygons:
        if body.materials[poly.material_index].name!='Ion':
            continue
        x,y,z=poly.center
        if x<-8.862 and z>2.:
            col=15.5-y/.213
            trace.append((poly,poly.material_index,col>round(col)))
    for key,eye,target,lens,scale in [
            ('side',(18,145,-2),(18,0,-2),0,61),
            ('pickup',(-29,69,21),(16,0,-1.8),42,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-2),(0,0,-2),0,49),
            ('rear',(-79,0,-1),(0,0,-1),0,49),
            ('opposite',(18,-140,-5),(18,0,-5),0,58),
            ('glance',(-54,29,13),(9,0,-1),40,None),
            ('detail',(31,41,16),(17,0,-1),60,None),
            ('pulse',(31,41,16),(17,0,-1),60,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = stroke(float(active))
        level.default_value = 2.6
        for poly,slot,pulse in trace:
            poly.material_index = slot if pulse==active else off_index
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
    for poly,slot,_ in trace:
        poly.material_index=slot
    body.materials.pop(index=off_index)
    bpy.data.materials.remove(off)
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
            if tri.area<=.000055 or min((pts[tri.vertices[i]]-pts[tri.vertices[i-1]]).length for i in range(3))<=.001:
                print('small',mesh.materials[tri.material_index].name,tri.area,tri.center,flush=True)
        assert shortest>.001, (obj.name,'short edge',shortest)
        min_area = min(t.area for t in mesh.loop_triangles)
        assert min_area>.000055, (obj.name,'near-zero face normal',min_area)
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
    gap = 10.
    for i in range(166):
        turn = stroke(i/165.)
        pts=[turn @ p for p in action[0]]
        moving=BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        hits=fixed.overlap(moving)
        if hits:
            bf,af=hits[0]
            raise AssertionError(('Cap collision',i,body[0][body[1][bf][0]],pts[action[1][af][0]]))
        if i%6==0:
            gap=min(gap,min(fixed.find_nearest(v)[-1] for v in pts))
    assert gap>.065, ('cap spacing',gap)
    front = max(v.x for v in body[0])
    lip = [v for v in body[0] if v.x>=front-.01]
    low,high = studio.bounds(lip)
    assert all(abs((low[i]+high[i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    assert max(v.x for v in action[0]) < front
    grips = {}
    for key, point in [('rear',SOCKETS['grip_r']), ('world',SOCKETS['grip_l']), ('local_pad',(SUPPORT[0],0.,-5.41))]:
        hits = []
        for ray_axis in ((0,1,0),(0,-1,0)):
            direction = Vector(ray_axis)
            hit = fixed.ray_cast(Vector(point)-direction*7,direction,10)[0]
            assert hit is not None, key
            hits.append(list(hit))
            print(key,hit,flush=True)
            seat_x = SOCKETS['grip_r' if key=='rear' else 'grip_l'][0]
            if key=='rear':
                assert 1.84 < Vector((hit.x-seat_x,hit.y)).length < 2.49, (key,hit)
            else:
                assert 2.5 < abs(hit.y) < 3.3, (key,hit)
        grips[key] = hits
    eye,forward,up=camera_basis()
    side=forward.cross(up)
    def project(p):
        ray=p-eye
        f=640/tan(radians(37))/ray.dot(forward)
        return [640+ray.dot(side)*f,360-ray.dot(up)*f]
    mesh=objs[0].data
    panes=[body[0][i] for p in mesh.polygons if p.center.x<-8.9 and mesh.materials[p.material_index].name=='Ion'
           for i in p.vertices]
    assert len(panes)>0
    uv=np.asarray([project(p) for p in panes])
    assert uv.max(axis=0)[1]<624, uv.max(axis=0)
    muzzle=project(Vector(SOCKETS['muzzle']))
    print('play',muzzle,'ring',uv.min(axis=0),uv.max(axis=0),'gap',gap,flush=True)
    return dict(meshes=report,stroke_cm=STROKE,samples=166,
                min_sampled_gap_cm=gap,contacts=grips,lip=[low,high],tip720=muzzle,
                ring720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])



def meter_uv(body,write=False):
    # FBX stores the Blender V. Unreal imports V as 1 - V. The waveform
    # column runs left to right in the equipped view. Static LEDs use .5.
    mesh = body.data
    atlas = mesh.uv_layers[0]
    if write:
        assert len(mesh.uv_layers)==1
        mesh.uv_layers.new(name='ECG',do_init=False)
        mesh.uv_layers.active=atlas
        atlas.active_render=True
    assert len(mesh.uv_layers)==2
    cells=[[0]*32 for _ in range(2)]
    tags=mesh.uv_layers[1].data
    for p in mesh.polygons:
        target=(0.,1.)
        if mesh.materials[p.material_index].name.partition('.')[0]=='Ion':
            x,y,z=body.matrix_world@p.center
            if x<-8.862 and z>2.:
                pos=15.5-y/.213
                col=round(pos)
                trace=int(pos>col)
                assert 0<=col<32 and abs(pos-col)<.499
                target=((col+.5)/32,.25 if trace else .75)
                cells[trace][col]+=1
            else:
                target=(.5,.5)
        for idx in p.loop_indices:
            if write:
                tags[idx].uv=target
            assert all(abs(a-b)<1e-5 for a,b in zip(tags[idx].uv,target)),p.index
    for counts in cells:
        assert min(counts)>0 and len(set(counts))==1,counts
    return dict(cells=32,triangles=cells,channel=1)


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
    report['meter'] = meter_uv(objs[0])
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'InjectorBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'InjectorStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'InjectorSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    meter_uv(objs[0],write=True)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'InjectorBaked.blend'),compress=True)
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
    print('Injector complete',flush=True)


if __name__=='__main__':
    main()
