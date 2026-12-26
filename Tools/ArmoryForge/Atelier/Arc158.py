"""Arc r01. MA_ATELIER points at a private art folder.
Run in background Blender with -- --study, -- --review or -- --audit.
Without an option, bake all three pieces, export and reimport from scratch.
"""
import json
import os
import sys
from itertools import combinations
from math import cos, radians, sin, tau, tan
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import HeroWeapons157 as forge
import Glacier158 as studio
from SurfaceDetail158 import finish

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Arc158'
SUFFIXES = ('', '_Action', '_Needle')
STUDY = '--study' in sys.argv
ION = (1., .715, .39)
GLOW = 'ffdcA8'
SOCKETS = dict(grip_r=(0,0,-9.5), grip_l=(14,0,-10), muzzle=(54.50,0,-1.41))
SUPPORT = (15.6,.75,-11.55)  # Blender +Y becomes Unreal -Y.
# SK_Glove_R rest-palm center plus its first-person root offset.
REAR_PALM = (-1.,1.4,-12.)
X, Y, Z = 25., 3.55, -1.41
PIN = Vector((-6.10,0,-1.62))
SPREAD, SWING = 3., 64.
BALL = 1.54
TILT, OFFSET = (-.8,-6.2,13.), (8.75,6.7,-.22)


def patina(material, wells=False):
    # Deposit around the four countersinks or in the valleys of the fired
    # ceramic. Neither mask touches the Ion face, scale marks or red needle.
    tree = material.node_tree
    nodes, links = tree.nodes, tree.links
    coord = next(n for n in nodes if n.type=='TEX_COORD').outputs['Object']
    shader = next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
    mask = nodes.new('ShaderNodeMapRange')
    if wells:
        # Distances from the four screw axes on the rear face. The stain
        # fades into the ochre enamel within 4 mm of each metal washer.
        nearest = None
        for y,z in ((4.11,2.53),(4.85,-1.56)):
            for sign in (-1,1):
                distance = nodes.new('ShaderNodeVectorMath')
                distance.operation = 'DISTANCE'
                links.new(coord,distance.inputs[0])
                distance.inputs[1].default_value = (-6.37,sign*y,z)
                if nearest is None:
                    nearest = distance.outputs['Value']
                else:
                    closest = nodes.new('ShaderNodeMath')
                    closest.operation = 'MINIMUM'
                    links.new(nearest,closest.inputs[0])
                    links.new(distance.outputs['Value'],closest.inputs[1])
                    nearest = closest.outputs[0]
        links.new(nearest,mask.inputs['Value'])
        limits = (.36,.76,.87,0.)
        stain = (.19,.087,.039)
    else:
        # Match the actual 1.49 cm insulator pitch, including the first valley.
        split = nodes.new('ShaderNodeSeparateXYZ')
        links.new(coord,split.inputs[0])
        phase = nodes.new('ShaderNodeMath')
        phase.operation = 'MULTIPLY_ADD'
        links.new(split.outputs['X'],phase.inputs[0])
        phase.inputs[1].default_value = tau/1.49
        phase.inputs[2].default_value = -28.417*tau/1.49
        wave = nodes.new('ShaderNodeMath')
        wave.operation = 'COSINE'
        links.new(phase.outputs[0],wave.inputs[0])
        links.new(wave.outputs[0],mask.inputs['Value'])
        limits = (.42,.98,0.,.72)
        stain = (.49,.37,.25)
    for key,value in zip(('From Min','From Max','To Min','To Max'),limits):
        mask.inputs[key].default_value = value
    for name,color,blend in [('Base Color',stain,'MULTIPLY'),('Roughness',(.56,)*3,'MIX')]:
        socket = shader.inputs[name]
        result = forge.make_mix_rgba(nodes,links,mask.outputs[0],socket.links[0].from_socket,color,blend)
        links.new(result,socket)


def palette():
    forge.MAT_DEFS.update({
        'Cobalt': ((.142,.263,.456),.43,.23,.38,(.73,.54,.31),2.1,(1,5,3),(0,0,0),0,.068,'paint'),
        'Ochre': ((.964,.602,.076),.4,.25,.43,(.35,.235,.15),2.6,(2,5,3),(0,0,0),0,.074,'paint'),
        'Insulator': ((.872,.797,.682),.04,.20,.31,(.77,.67,.56),1.6,(1,4,3),(0,0,0),0,.014,'glass'),
        'Neck': ((.754,.676,.58),.12,.23,.39,(.66,.61,.51),2.1,(1,3,3),(0,0,0),0,.023,'cast'),
        'Socket': ((.235,.219,.205),.72,.27,.42,(.63,.515,.38),2.7,(1,6,2),(0,0,0),0,.05,'cast'),
        'Nickel': ((.53,.517,.511),.91,.142,.233,(.78,.75,.66),1.8,(1,8,3),(0,0,0),0,.029,'metal'),
        'Ink': ((.073,.054,.046),.01,.53,.62,(.16,.13,.09),2,(1,1,2),(0,0,0),0,.01,'grip'),
        'Hand': ((.91,.038,.018),.12,.21,.32,(.77,.125,.092),2,(1,1,1),(.5,.005,.001),.47,.015,'paint'),
    })
    mats = forge.build_procedural_materials(GLOW,.42)
    finish(mats['Cobalt'],enamel=True,span=20.,offset=(.35,.51,.49),amount=.94)
    finish(mats['Ochre'],enamel=True,span=12.5,offset=(.73,.49,.4),amount=.92)
    finish(mats['Socket'],span=17.,amount=.85)
    finish(mats['Brass'],span=10.,amount=.88)
    finish(mats['Nickel'],span=8.5,offset=(.71,.27,.48),amount=.72)
    patina(mats['Ochre'],wells=True)
    patina(mats['Insulator'])
    for mat, chip in [('Cobalt',(.46,.31,.14)),('Ochre',(.095,.075,.05)),('Socket',(.47,.39,.32))]:
        studio.scuff(mats[mat],chip)
    return mats


def dome(width, bottom, crown):
    # Upper ellipse and two radiused shoulders meeting a flat sole.
    mid = bottom+.365*(crown-bottom)
    points = [(width*cos(i*tau/48),mid+(crown-mid)*sin(i*tau/48)) for i in range(25)]
    for s in (-1,1):
        for i in range(1,8) if s<0 else range(7,0,-1):
            a = i*tau/28
            points.append((s*width*(.52+.48*cos(a)),mid-(mid-bottom)*sin(a)))
    return points


def rim(b,outer,inner,x0,x1,mat,edge):
    bm = bmesh.new()
    rings = [[bm.verts.new((x,y,z)) for y,z in dome(*shape)]
             for x,shape in ((x0,outer),(x1,outer),(x1,inner),(x0,inner))]
    for i,ring in enumerate(rings):
        last = rings[i-1]
        for j in range(len(ring)):
            bm.faces.new((last[j-1],last[j],ring[j],ring[j-1]))
    b.add_bm(bm,mat,edge,2)


def dial(b,n):
    # The housing is open. The face, scales, red hand and axle are separate
    # surfaces so there is room for an actual sweep through the glass recess.
    edge = (5.63,-3.65,5.28)
    inner = (4.42,-2.72,4.21)
    rim(b,edge,inner,-6.37,-4.16,'Ochre',.19)
    rim(b,(4.54,-2.81,4.29),(4.15,-2.47,3.97),-6.31,-5.37,'Brass',.073)
    rim(b,(4.23,-2.55,4.03),(4.03,-2.34,3.88),-6.17,-5.56,'Socket',.045)
    shape = dome(4.1,-2.43,3.94)
    b.loft_x([(-5.82,shape),(-5.33,shape)],'Ion',.04)
    for s in (-1,1):
        for y,z in ((4.11,2.53),(4.85,-1.56)):
            b.cyl(-6.38,y*s,z,.13,.364,0,'Socket',n=16,bevel=.04)
            b.cyl(-6.48,y*s,z,.14,.279,0,'Nickel',n=16,bevel=.038)
            b.box(-6.562,y*s,z,.056,.368,.071,'Ink',.014,1,(s*.62,0,0))
    for i in range(-12,13):
        a = radians(i*4.)
        major = i%4==0
        length = .576 if major else .284
        radius = 4.83-length*.5
        b.box(-5.841,radius*sin(a),PIN.z+radius*cos(a),.069,.113 if major else .064,length,
              'Hand' if i<=-10 else 'Ink',.014,1,(-a,0,0))
    # The pivot is mounted on the fixed face, with a coaxial moving cap.
    b.cyl(-5.928,0,PIN.z,.239,.51,0,'Socket',n=24,bevel=.044)
    n.cyl(-6.206,0,PIN.z,.192,.478,0,'Brass',n=24,bevel=.057)
    n.cyl(-6.3,0,PIN.z,.143,.284,0,'Socket',n=20,bevel=.038)
    n.cyl(-6.389,0,PIN.z,.088,.123,0,'Nickel',n=16,bevel=.026)
    # Cross-sections run along X, with the long axis pointing 32 degrees right.
    a = radians(32.)
    shape = [(y*cos(a)-z*sin(a),PIN.z+y*sin(a)+z*cos(a)) for y,z in
             ((-.178,0),(-.181,1.56),(-.068,4.61),(.068,4.61),(.181,1.56),(.178,0))]
    n.loft_x([(-6.218,shape),(-6.111,shape)],'Hand',.027,2)


def housing(b):
    stations = [(-4.59,5.53,-3.59,5.14),(-4.17,5.64,-3.63,5.28),
                (-2.,5.81,-3.96,5.56),(.87,5.92,-4.22,5.66),
                (3.8,5.81,-4.33,5.49),(6.29,5.53,-4.35,5.12),
                (9.5,5.07,-4.31,4.35),(13.6,4.42,-4.19,3.24),
                (17.4,3.81,-4.08,2.14),(20.5,3.48,-3.89,1.53),(22.48,3.36,-3.72,1.22)]
    b.loft_x([(x,dome(w,lo,hi)) for x,w,lo,hi in stations],'Cobalt',.123,2)
    rim(b,(5.694,-3.728,5.36),(5.23,-3.28,4.87),-4.264,-4.042,'Socket',.061)
    for s in (-1,1):
        path = []
        for x,w,lo,hi in stations[1:]:
            center = lo+.365*(hi-lo)
            z = -.97 if x<0 else min(.12,-.97+x*.30)
            z = min(z,center+.32*(hi-center))
            if z>=center:
                y = w*(1-((z-center)/(hi-center))**2)**.5
            else:
                y = w*(.52+.48*(1-((z-center)/(center-lo))**2)**.5)
            path.append((x,s*(y-.061),z))
        b.pipe(path,.148,'Brass',n=10)
    # Blackened cradle follows the underside of the bell.
    b.prism_xz([(-5.7,-3.0),(-3.74,-2.51),(1.34,-2.5),(7.9,-2.68),(14.96,-3.62),
                (15.5,-4.82),(3.59,-5.36),(-1.85,-5.49),(-4.12,-4.99)],
               -2.99,2.99,'Socket',.37,3)
    for s in (-1,1):
        for x,z in ((-2.93,-4.15),(7.35,-4.31)):
            b.cyl(x,s*3.02,z,.26,.475,0,'DarkSteel',axis='Y',n=18,bevel=.064)
            b.cyl(x,s*3.19,z,.11,.241,0,'Ink',axis='Y',n=6,bevel=.03)



def handles(b):
    # Rake the rear handle to meet both the world and camera palms.
    b.prism_xz([(-.39,-4.27),(3.94,-4.27),(2.18,-10.16),(.99,-15.16),
                (-3.25,-15.16),(-2.21,-9.5)],-1.78,1.78,'Socket',.42,3)
    b.prism_xz([(1.35,-8.01),(7.36,-7.88),(8.9,-5.05),(10.1,-4.92),
                (8.11,-8.86),(1.36,-9.05)],-.91,.91,'Socket',.184,2)
    b.prism_xz([(4.94,-4.84),(5.56,-4.84),(5.18,-6.51),(5.82,-7.36),
                (5.31,-7.35),(4.59,-6.67)],-.53,.53,'Nickel',.104,2)
    for i in range(5):
        h = -6.37-1.745*i
        b.box((h+9.5)*.265,0,h,4.55,4.01,1.86,'BlackRubber',.28,3,(0,.261,0))
    b.box(-1.37,0,-15.1,4.77,4.12,.9,'Socket',.213,3,(0,.113,0))
    # Both palms wrap the fixed post. Keep the bridge below the yaw pins.
    b.prism_xz([(11.17,-3.48),(21.52,-3.47),(26.15,-3.55),(25.61,-5.27),
                (21.49,-5.69),(17.61,-6.24),(15.81,-7.44),(11.91,-6.14)],
               -3.12,3.12,'Socket',.28,3)
    b.box(20.33,0,-5.387,6.9,6.22,.738,'BlackRubber',.213,2,(0,-.093,0))
    b.cyl(14,0,-10.57,10.72,1.95,0,'Socket',n=24,axis='Z',bevel=.19,segs=2)
    for i in range(5):
        b.cyl(14,0,-7.19-i*1.74,1.67,2.17,0,'BlackRubber',n=24,axis='Z',bevel=.165,segs=2)
    b.cyl(14,0,-15.72,.78,2.23,0,'Socket',n=24,axis='Z',bevel=.183,segs=2)
    b.cyl(14,0,-16.07,.144,1.58,1.32,'Nickel',n=24,axis='Z',bevel=.046)


def yoke(b):
    # Rounded forks surround actual cylindrical journals. Both pivots rotate
    # about Z. The lateral service covers stay attached to the casting.
    b.box(21.61,0,Z,2.49,10.97,5.76,'Socket',.54,3)
    b.box(24.17,0,Z,5.23,2.36,4.67,'Socket',.31,3)
    for s in (-1,1):
        y = Y*s
        b.box(24.23,5.93*s,Z,4.82,.91,5.76,'Socket',.31,2)
        b.cyl(24.97,6.45*s,Z,.42,1.36,0,'Nickel',n=24,axis='Y',bevel=.127,segs=2)
        b.cyl(24.97,6.73*s,Z,.261,1.056,0,'Socket',n=24,axis='Y',bevel=.106,segs=2)
        b.cyl(24.97,6.88*s,Z,.128,.722,0,'Brass',n=20,axis='Y',bevel=.044)
        b.cyl(24.97,6.957*s,Z,.122,.591,0,'Socket',n=6,axis='Y',bevel=.044)
        b.cyl(X,y,Z,5.76,.476,0,'Nickel',n=20,axis='Z',bevel=.072)
        for h in (-1,1):
            b.box(24.13,y,Z+h*2.432,5.79,5.23,1.08,'Socket',.282,3)
            b.cyl(X,y,Z+h*3.01,.42,.91,0,'Nickel',n=20,axis='Z',bevel=.12,segs=2)
            b.cyl(X,y,Z+h*3.22,.146,.475,0,'Ink',n=6,axis='Z',bevel=.036)


def electrode(a):
    # One left stalk in shared body coordinates. A proper 180-degree roll
    # through the bore replicates it on the opposite hinge, including UVs.
    a.cyl(X,Y,Z,3.53,1.711,.602,'Socket',n=28,axis='Z',bevel=.092,segs=2)
    a.cyl(27.16,Y,Z,2.76,1.56,0,'Nickel',n=24,bevel=.11,segs=2)
    a.cyl(28.24,Y,Z,.41,1.593,0,'Brass',n=24,bevel=.084,segs=2)
    a.cyl(40.93,Y,Z,25.16,1.265,0,'Neck',n=24,r_outer2=.753,bevel=.071)
    # Continuous tapered insulator with rolled shoulders on sixteen ribs.
    profile = []
    for i in range(16):
        for t,extra in ((0,.015),(.09,.11),(.24,.161),(.73,.161),(.92,.114)):
            x = 28.417+(i+t)*1.49
            radius = 1.284-.021*(x-28.417)+extra
            profile.append((x,[(Y+radius*cos(j*tau/20),Z+radius*sin(j*tau/20)) for j in range(20)]))
    a.loft_x(profile,'Insulator',0)
    a.cyl(52.678,Y,Z,1.053,.997,0,'Brass',n=24,bevel=.089,segs=2)
    a.cyl(53.108,Y,Z,.51,1.02,0,'Socket',n=24,bevel=.081,segs=2)
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm,u_segments=32,v_segments=16,radius=BALL,
                              matrix=Matrix.Translation((SOCKETS['muzzle'][0],Y,Z)))
    a.add_bm(bm,'Nickel')


def make_meshes():
    b,a,n = forge.GeoBuilder(),forge.GeoBuilder(),forge.GeoBuilder()
    housing(b)
    handles(b)
    yoke(b)
    dial(b,n)
    electrode(a)
    mats = palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a,n),SUFFIXES)]


def about(center,angle,axis):
    return Matrix.Translation(center) @ Matrix.Rotation(radians(angle),4,axis) @ Matrix.Translation(-center)


def transforms(load):
    left = about(Vector((X,Y,Z)),load*SPREAD,'Z')
    right = about(Vector((0,0,Z)),180,'X') @ left
    needle = about(PIN,-load*SWING,'X')
    return left,right,needle


def camera(cam,legacy=False):
    # Invert the Arena stable framing into Blender's right-handed space.
    pitch,yaw,roll = (-4.5,-4,-11) if legacy else (2+TILT[0],-5.5+TILT[1],-15+TILT[2])
    offset = (4.75,-1.8,-.75) if legacy else OFFSET
    ride = Vector((52.+offset[0],-16.2-offset[1],-12.25+offset[2]))
    inv = (Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @
           Matrix.Rotation(radians(roll),3,'X')).transposed()
    forward,up = inv @ Vector((1,0,0)),inv @ Vector((0,0,1))
    cam.location = inv @ (-ride)/.98
    cam.rotation_euler = Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    cam.data.type = 'PERSP'
    cam.data.sensor_fit = 'HORIZONTAL'
    cam.data.sensor_width = 36
    cam.data.lens = 18/tan(radians(38))


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Arc studio')
    sc.world.color = (.05,.078,.127)
    sc.cycles.use_denoising = True
    sc.cycles.samples = 5 if STUDY else 18
    for eye,size,power,rgb in [
            ((35,36,47),37,45000,(1.,.9,.81)), ((27,-35,21),30,62000,(.64,.82,1.)),
            ((-35,16,14),23,21000,(.96,.98,1.)), ((13,18,-48),27,13000,(.82,.93,1.)),
            ((76,-12,9),21,18000,(.98,.83,.64))]:
        bpy.ops.object.light_add(type='AREA',location=eye)
        light = bpy.context.object
        light.data.energy,light.data.size,light.data.color = power,size,rgb
        light.rotation_euler = (Vector((25,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam = sc.camera = bpy.context.object
    cam.data.clip_start = .1
    sc.render.resolution_percentage = 100
    sc.render.resolution_x,sc.render.resolution_y = 1280,720
    emission = next(n for n in bpy.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    level = emission.inputs['Emission Strength']
    twin = objs[1].copy()
    sc.collection.objects.link(twin)
    for key,eye,target,lens,scale in [
            ('play',None,None,0,None), ('side',(25,124,-4),(25,0,-4),0,69),
            ('pickup',(-30,73,25),(19,0,-3),46,None), ('play-load',None,None,0,None),
            ('rear',(-79,0,-4),(0,0,-4),0,45), ('front',(128,0,-4),(0,0,-4),0,45),
            ('legacy',None,None,0,None),('rest',(25,0,90),(25,0,0),0,69),
            ('load',(25,0,90),(25,0,0),0,69),
            ('detail',(-21,20,6),(1,0,0),49,None),
            ('hold',(67,69,13),(24,0,-4),44,None),
            ('play-sun',None,None,0,None)]:
        if STUDY and key in ('hold','play-sun','rest'):
            continue
        active = key.endswith('load')
        objs[1].matrix_world,twin.matrix_world,objs[2].matrix_world = transforms(float(active))
        level.default_value = .83 if active else .32
        if eye is None:
            camera(cam,key=='legacy')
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
    bpy.data.objects.remove(twin,do_unlink=True)
    objs[1].matrix_world = objs[2].matrix_world = Matrix.Identity(4)



def measure(objs,exported=False):
    report,pieces = {},[]
    for obj in objs:
        mesh = obj.data
        mesh.calc_loop_triangles()
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bad = [e for e in bm.edges if not (e.is_manifold and e.is_contiguous)]
        assert not bad,(obj.name,len(bad),bad[0].verts[0].co)
        bm.free()
        pts = [obj.matrix_world @ v.co for v in mesh.vertices]
        faces = [tuple(t.vertices) for t in mesh.loop_triangles]
        shortest = min((pts[tri[i]]-pts[tri[i-1]]).length for tri in faces for i in range(3))
        min_area = min(t.area for t in mesh.loop_triangles)
        mats = [m.name.partition('.')[0] for m in mesh.materials]
        report[obj.name] = dict(triangles=len(faces),bounds=studio.bounds(pts),slots=mats,
                                min_edge_cm=shortest,min_area_cm2=min_area)
        print(obj.name,report[obj.name],flush=True)
        assert shortest>.001,(obj.name,'short edge',shortest)
        assert min_area>.000055,(obj.name,'small face',min_area,min(mesh.loop_triangles,key=lambda t:t.area).center)
        assert all(t.normal.length>.98 for t in mesh.loop_triangles)
        if exported:
            assert len(faces)==len(mesh.polygons) and len(mesh.uv_layers)==(2 if obj==objs[0] else 1)
            if obj==objs[0]:
                from SurfaceDetail158 import instrument_uv
                instrument_uv(obj,prism=False)
            assert all(-.001<=u<=1.001 for l in mesh.uv_layers.active.data for u in l.uv)
            assert mats==['Chassis_'+NAME]+(['Ion'] if obj==objs[0] else []),mats
        pieces.append((pts,faces))
    body,stalk,hand = pieces
    fixed = BVHTree.FromPolygons(*body,all_triangles=True)
    grips = {}
    for key,point in [('rear',SOCKETS['grip_r']),('world',SOCKETS['grip_l']),('local',SUPPORT),
                      ('local_rear',REAR_PALM)]:
        hits = []
        for axis in ((0,-1,0),) if key.startswith('local') else ((0,1,0),(0,-1,0)):
            direction = Vector(axis)
            hit = fixed.ray_cast(Vector(point)-direction*7,direction,10)[0]
            assert hit is not None,key
            hits.append(list(hit))
            print(key,hit,flush=True)
            d = (hit-Vector(point)).length
            assert (d<1. if key.startswith('local') else 1.6<d<2.5),(key,hit)
        grips[key] = hits
    assert fixed.ray_cast(Vector((6.42,8,-6.59)),Vector((0,-1,0)),16)[0] is None
    ion = [body[0][j] for p in objs[0].data.polygons
           if objs[0].data.materials[p.material_index].name=='Ion' for j in p.vertices]
    assert ion and all(-5.83<p.x<-5.32 for p in ion)
    center = Vector((SOCKETS['muzzle'][0],Y,Z))
    rim = [p for p in stalk[0] if p.x>53.7]
    assert rim and all(abs((p-center).length-BALL)<.0001 for p in rim)
    samples = 121 if not STUDY else 9
    tips = []
    for i in range(samples):
        pose = transforms(i/(samples-1))
        mobile = []
        for index, (matrix,(pts,tris)) in enumerate(zip(pose,(stalk,stalk,hand))):
            coords = [matrix @ p for p in pts]
            tree = BVHTree.FromPolygons(coords,tris,all_triangles=True)
            hits = fixed.overlap(tree)
            if hits:
                a,c = hits[0]
                raise AssertionError(('body contact',i,index,len(hits),body[0][body[1][a][0]],coords[tris[c][0]]))
            assert all(not tree.overlap(other) for other in mobile)
            mobile.append(tree)
        left,right = pose[0]@center,pose[1]@center
        assert left.y>3.54 and right.y<-3.54
        assert ((left+right)*.5-Vector(SOCKETS['muzzle'])).length<.041
        if i in (0,samples-1):
            tips.append([list(left),list(right)])
    return dict(meshes=report,contacts=grips,ion=studio.bounds(ion),samples=samples,
                tips_blender=tips,fork_degrees=SPREAD,needle_degrees=SWING)


def atlas_gaps(objs):
    return [studio.atlas_gap(pair) for pair in combinations(objs,2)]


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
    report['atlas_gaps_px'] = atlas_gaps(objs)
    (ROOT/'roundtrip.json').write_text(json.dumps(report,indent=2))
    return report


def main():
    folder = ROOT/('study' if STUDY else 'review')
    if '--audit' in sys.argv:
        audit()
        return
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'ArcBaked.blend'))
        forge.configure_cycles(bpy.context.scene,samples=8,use_gpu=True)
        render([bpy.data.objects['SM_'+NAME+suffix] for suffix in SUFFIXES],folder)
        return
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
        render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    print('Pairwise spacing',atlas_gaps(objs),flush=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ArcSource.blend'),compress=True)
    previous = studio.NAME
    try:
        studio.NAME = NAME
        tex = studio.bake(objs)
    finally:
        studio.NAME = previous
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,.42)
    from SurfaceDetail158 import instrument_uv
    instrument_uv(objs[0],prism=False,write=True)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ArcBaked.blend'),compress=True)
    render(objs,folder)
    result = audit()
    rig = dict(id=NAME,**SOCKETS,ion=ION)
    for key in ('triangles','bounds'):
        rig[key] = {name:entry[key] for name,entry in result['meshes'].items()}
        for name,value in rig[key].items():
            original = source['meshes'][name][key]
            if key=='triangles':
                assert original==value,name
            else:
                np.testing.assert_allclose(original,value,rtol=0,atol=.0001)
    for lower,upper in rig['bounds'].values():
        lower[1],upper[1] = -upper[1],-lower[1]
    (ROOT/'rig.json').write_text(json.dumps(rig,indent=2,allow_nan=False))
    print('Arc complete',flush=True)


if __name__=='__main__':
    main()
