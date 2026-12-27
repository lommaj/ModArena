"""Flux r02. In Blender background mode set MA_ATELIER to a private folder.
Pass -- --study for the source study, -- --audit for a fresh FBX reload,
or -- --review to render the existing baked game meshes.
"""
import json
import os
from math import cos, radians, sin, sqrt, tan
from pathlib import Path
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import Glacier158 as studio
import HeroWeapons157 as forge
from SurfaceDetail158 import finish

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Flux158'
STUDY = '--study' in sys.argv
X,Z = 20.,-3.84
SOCKETS = dict(grip_r=(-2.,0.,-6.),muzzle=(28.,0.,Z))
GLOW = '26f5ff'
ION = (.02,.91,1.)


def wheel_wear(mat):
    # Measure in the plane of the wheel. The fixed fork also uses Graphite,
    # so taper the contact polish back to zero just beyond the 8 cm rim.
    tree = mat.node_tree
    nodes, links = tree.nodes, tree.links
    coord = next(n for n in nodes if n.type=='TEX_COORD').outputs['Object']
    bsdf = next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
    plane = nodes.new('ShaderNodeVectorMath')
    plane.operation = 'MULTIPLY'
    plane.inputs[1].default_value = (1.,0.,1.)
    links.new(coord,plane.inputs[0])
    axis = nodes.new('ShaderNodeVectorMath')
    axis.operation = 'DISTANCE'
    axis.inputs[1].default_value = (X,0.,Z)
    links.new(plane.outputs['Vector'],axis.inputs[0])
    radius = axis.outputs['Value']
    gap = nodes.new('ShaderNodeMath')
    gap.operation = 'SUBTRACT'
    links.new(radius,gap.inputs[0])
    gap.inputs[1].default_value = 8.
    edge = nodes.new('ShaderNodeMath')
    edge.operation = 'ABSOLUTE'
    links.new(gap.outputs[0],edge.inputs[0])

    def rub(distance,inner,outer,color,rough):
        mask = nodes.new('ShaderNodeMapRange')
        mask.inputs['From Min'].default_value = inner
        mask.inputs['From Max'].default_value = outer
        mask.inputs['To Min'].default_value = 1.
        mask.inputs['To Max'].default_value = 0.
        links.new(distance,mask.inputs['Value'])
        for key,gain in [('Base Color',color),('Roughness',(rough,)*3)]:
            port = bsdf.inputs[key]
            result = forge.make_mix_rgba(nodes,links,mask.outputs[0],port.links[0].from_socket,gain,'MULTIPLY')
            links.new(result,port)

    # Keep the grain under the bright worn tread and the oily bearing pocket.
    rub(radius,1.18,2.54,(.37,.38,.40),1.23)
    rub(edge.outputs[0],.03,.26,(4.25,3.65,3.26),.63)


def contact_finish(mat, part):
    """Local wear in centimeters. Shared normals follow the surface grain."""
    tree=mat.node_tree
    link=tree.links.new
    node=tree.nodes.new
    pos=next(n for n in tree.nodes if n.type=='TEX_COORD').outputs['Object']
    shader=next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
    bump=next(n for n in tree.nodes if n.type=='BUMP')
    split=node('ShaderNodeSeparateXYZ')
    link(pos,split.inputs[0])
    x,y,z=split.outputs
    def op(kind,a,b=None):
        n=node('ShaderNodeMath')
        n.operation=kind
        for i,arg in enumerate((a,b)):
            if isinstance(arg,(int,float)):
                n.inputs[i].default_value=arg
            elif arg is not None:
                link(arg,n.inputs[i])
        return n.outputs[0]
    def ramp(src,a,b):
        n=node('ShaderNodeMapRange')
        n.inputs['From Min'].default_value=a
        n.inputs['From Max'].default_value=b
        link(src,n.inputs['Value'])
        return n.outputs[0]
    def noise(coord,scale):
        n=node('ShaderNodeTexNoise')
        n.inputs['Scale'].default_value=scale
        n.inputs['Detail'].default_value=3.
        link(coord,n.inputs[0])
        return n.outputs['Fac']
    def mix(key,mask,color,mode='MIX'):
        port=shader.inputs[key]
        old=port.links[0].from_socket if port.is_linked else (port.default_value,)*3
        link(forge.make_mix_rgba(tree.nodes,tree.links,mask,old,color,mode),port)
    def delta(a,b): return op('ABSOLUTE',op('SUBTRACT',a,b))
    def mul(a,b): return op('MULTIPLY',a,b)
    def add(a,b): return op('ADD',a,b)
    def relief(height,amount,depth):
        link(height,bump.inputs['Height'])
        bump.inputs['Strength'].default_value=amount
        bump.inputs['Distance'].default_value=depth
    base=bump.inputs['Height'].links[0].from_socket
    edge=op('ABSOLUTE',y)
    if part=='tread':
        # A lathe leaves continuous rings across the axle, interrupted by
        # local flats. Keep the bearing and unpolished spokes separate.
        lines=noise(add(y,mul(noise(pos,.87),.026)),5.8)
        polish=ramp(edge,.84,1.285)
        steel=add(mul(lines,.52),.69)
        mix('Base Color',.9,steel,'MULTIPLY')
        mix('Roughness',.64,add(.142,mul(lines,.243)))
        mix('Roughness',polish,(.208,)*3)
        relief(add(mul(base,.12),lines),.245,.022)
    elif part=='grip':
        # Continue the 1.116 cm side rib pitch around the exposed heel.
        wrap=mul(ramp(x,-3.58,-4.18),mul(ramp(z,-5.88,-6.57),ramp(z,-14.04,-13.33)))
        phase=add(z,add(7.24,mul(y,.315)))
        ridge=op('COSINE',mul(phase,2.*np.pi/1.116))
        crest=mul(wrap,ramp(ridge,-.19,.76))
        mix('Base Color',crest,(.014,.017,.019))
        mix('Roughness',crest,(.41,)*3)
        relief(add(mul(base,.033),crest),.86,.074)
    elif part=='cap':
        rim=ramp(edge,2.19,2.53)
        step=delta(x,5.49)
        groove=ramp(step,.129,.039)
        scuff=op('MAXIMUM',rim,ramp(step,.55,.11))
        exposed=ramp(add(noise(pos,2.43),mul(scuff,.206)),.695,.749)
        mix('Base Color',exposed,(.17,.144,.106))
        mix('Metallic',exposed,(.78,)*3)
        mix('Roughness',exposed,(.31,)*3)
        mix('Base Color',groove,(.037,.032,.026))
        relief(op('SUBTRACT',mul(base,.76),add(mul(exposed,.31),groove)),.79,.039)
    elif part=='fork':
        # Small impacts on raised paint close to the three housing fixings.
        near=0.
        for sx,sz in ((.309,-3.88),(9.76,-1.05),(9.76,-4.49)):
            dx,dz=delta(x,sx),delta(z,sz)
            near=op('MAXIMUM',near,ramp(add(mul(dx,dx),mul(dz,dz)),.98,.07))
        # Protect the broad fork faces. Wear follows the two sloping rails.
        height=delta(z,Z)
        inner=delta(height,add(.86,mul(-.0625,op('SUBTRACT',x,9.58))))
        outer=delta(height,add(2.431,mul(-.142,op('SUBTRACT',x,10.24))))
        shoulder=ramp(op('MINIMUM',inner,outer),.22,.035)
        lip=op('MAXIMUM',near,mul(ramp(x,10.33,12.7),add(.23,mul(.72,shoulder))))
        wear=ramp(add(noise(pos,3.03),mul(lip,.139)),.71,.78)
        mix('Base Color',wear,(.28,.226,.179))
        mix('Metallic',wear,(.77,)*3)
        mix('Roughness',wear,(.36,)*3)
        relief(op('SUBTRACT',base,mul(wear,.5)),.4,.042)


def palette():
    forge.MAT_DEFS.update({
        'Arctic': ((.128,.332,.357),.35,.31,.47,(.78,.67,.52),2,(1,6,2),(0,0,0),0,.066,'paint'),
        'Ivory': ((.867,.768,.639),.17,.32,.48,(.44,.36,.29),2,(1,4,2),(0,0,0),0,.045,'paint'),
        'Enamel': ((.982,.957,.883),.09,.24,.42,(.883,.835,.737),2,(1,4,2),(0,0,0),0,.008,'paint'),
        'Graphite': ((.183,.209,.222),.7,.21,.44,(.79,.69,.54),3,(2,6,2),(0,0,0),0,.072,'cast'),
        'Rubber': ((.069,.078,.093),.1,.41,.64,(.21,.22,.24),2,(2,5,2),(0,0,0),0,.095,'knurl'),
        'Tire': ((.106,.119,.128),.34,.31,.54,(.43,.39,.34),2,(2,3,2),(0,0,0),0,.089,'grip'),
        'Silver': ((.502,.49,.455),.81,.20,.43,(.86,.81,.72),2,(2,9,1),(0,0,0),0,.048,'metal'),
        'Witness': ((1.,.382,.015),.31,.21,.38,(1.,.81,.56),2,(2,3,2),(.73,.088,.004),.32,.031,'paint'),
        'Cerulean': ((.041,.746,.81),.16,.21,.33,(.16,.86,.96),1,(1,1,1),(.013,.854,1.),1.9,.006,'glass'),
    })
    forge.MAT_DEFS['Tread']=forge.MAT_DEFS['Graphite']
    mats = forge.build_procedural_materials(GLOW,3)
    # Chip the deck where it steps up to the fork. The inset lettering,
    # orange sector and cyan inlays stay independent of the painted faces.
    finish(mats['Ivory'],enamel=True,span=13.,offset=(.22,.53,.34),amount=.98,seams=(5.49,))
    finish(mats['Arctic'],enamel=True,span=11.,offset=(.48,.18,.51),amount=.64)
    finish(mats['Graphite'],span=14.,offset=(.62,.44,.17),amount=.93)
    finish(mats['Silver'],span=10.,offset=(.25,.78,.61),amount=.74)
    wheel_wear(mats['Graphite'])
    finish(mats['Tread'],span=12.,amount=.68)
    wheel_wear(mats['Tread'])
    for key,part in [('Tread','tread'),('Ivory','cap'),('Rubber','grip'),('Arctic','fork')]:
        contact_finish(mats[key],part)
    return mats


def disc(b, y, depth, outer, inner, mat, n=64, bevel=.049, segments=1):
    b.cyl(X,y,Z,depth,outer,inner,mat,n=n,axis='Y',bevel=bevel,segs=segments)


def wheel(a):
    # Blunt contact edge, three curved openings and a clear bearing at center.
    disc(a,0,2.74,8.,6.89,'Tread',80,.17,3)
    disc(a,0,2.79,7.86,7.52,'Silver',80,.082,2)
    disc(a,0,2.19,7.24,6.21,'Tire',72,.105,2)
    disc(a,0,2.71,2.36,.79,'Graphite',48,.14,2)
    for turn in (0.,120.,240.):
        def point(angle,r):
            t = radians(angle+turn)
            return (X+r*cos(t),Z+r*sin(t))
        points = [point(ang,r) for ang,r in [
            (-43.,1.92),(-25.,2.91),(-16.,4.34),(-14.,5.16),(-16.,5.87),(-21.,6.39),
            (-25.,6.66),(0.,6.85),(25.,6.66),(21.,6.39),(16.,5.87),(14.,5.16),
            (16.,4.34),(25.,2.91),(43.,1.92)]]
        a.prism_xz(points,-1.1,1.1,'Graphite',.152,3)
    for s in (-1,1):
        disc(a,1.39*s,.19,7.34,6.87,'Rubber',80,.051)
        disc(a,1.483*s,.081,7.23,6.973,'Cerulean',80,.025)
        disc(a,1.363*s,.116,1.99,.86,'Silver',48,.048)
        # One amber inlay spanning the two faces of the same sector.
        a.arc_band(X,1.17*s,Z,.25,5.68,6.818,165,230,'Witness',24,.053,'Y')


def screw(b, x, y, z, size, side):
    for off,length,r,mat,n in [
            (-.043,.182,1.,'Rubber',16),(.025,.119,.79,'Silver',16),
            (.102,.088,.633,'Graphite',12),(.143,.035,.32,'Rubber',6)]:
        b.cyl(x,side*(y+off),z,length,size*r,mat=mat,n=n,axis='Y',bevel=.011)


def fork(b):
    # Central axle is fixed. Outboard supports clear the illuminated inlays
    # even with the orange index on the near side of the shield.
    disc(b,0,5.48,.589,0.,'Silver',28,.056)
    for s in (-1,1):
        disc(b,2.246*s,1.04,1.33,0.,'Graphite',36,.14,2)
        disc(b,2.78*s,.21,1.029,0.,'Silver',32,.061)
        disc(b,2.897*s,.14,.815,0.,'Rubber',28,.041)
        disc(b,2.96*s,.153,.564,0.,'Silver',12,.053)
        disc(b,3.037*s,.051,.366,0.,'Graphite',6,.02)
        for a in (-1,1):
            def prism(points,y0,y1,mat,bevel):
                b.prism_xz([(x,Z+a*z) for x,z in points],s*y0,s*y1,mat,bevel,2)
            prism([(9.14,.62),(18.61,.09),(20.27,.19),(20.34,1.21),
                   (10.22,2.78),(9.14,2.61)],1.792,2.666,'Silver',.108)
            prism([(9.58,.86),(18.84,.281),(18.962,1.193),(10.24,2.431),(9.58,2.398)],
                  2.492,2.773,'Arctic',.075)
        b.prism_xz([(9.48,-5.49),(10.63,-6.91),(11.62,-6.79),(11.62,-1.14),
                    (10.51,-.67),(9.48,-1.12)],1.738*s,3.05*s,'Graphite',.168,2)
        for z in (-5.83,-1.69):
            screw(b,10.85,3.013,z,.314,s)


def mark(b):
    # Individually inset enamel strokes on the camera-side shoulder.
    shapes = {
        'F': [[(0,0),(.177,0),(.177,.4),(.638,.4),(.638,.572),(.177,.572),
              (.177,.812),(.696,.812),(.696,1),(0,1)]],
        'L': [[(0,0),(.652,0),(.652,.162),(.196,.162),(.196,1),(0,1)]],
        'U': [[(0,.18),(.154,0),(.6,0),(.75,.18),(.75,1),(.56,1),(.56,.245),
              (.479,.165),(.27,.165),(.19,.245),(.19,1),(0,1)]],
        'X': [[(0,0),(.209,0),(.398,.332),(.585,0),(.818,0),(.504,.5),
              (.801,1),(.581,1),(.403,.672),(.221,1),(0,1),(.289,.5)]],
        '/': [[(0,0),(.169,0),(.528,1),(.363,1)]],
        '0': [[(0,.156),(.157,0),(.591,0),(.743,.156),(.743,.82),(.59,1),
              (.157,1),(0,.828),(0,.528),(.194,.528),(.194,.769),(.257,.83),(.49,.83),
              (.559,.75),(.559,.239),(.485,.17),(.247,.17),(.194,.24),(.194,.47),(0,.47)]],
        '1': [[(.202,0),(.392,0),(.392,1),(.211,1),(0,.798),(0,.61),(.202,.767)]],
    }
    x = 9.04
    for i,(letter,width) in enumerate(zip('FLUX/01',(.81,.81,.968,1.12,.88,.946,.594))):
        for stroke in shapes[letter]:
            pts = [(x-1.067*(u+.17*v),-4.07+1.067*v) for u,v in stroke]
            b.prism_xz(pts,3.389,3.477,'Enamel' if i<4 else 'Witness',0)
        x -= 1.067*width


def handle(b):
    # Broad molded stem, open behind the palm. A separate guard continues
    # around the knuckles, well ahead of the gripping fingers.
    b.box(-2.,0,-9.59,4.6,3.78,10.96,'Rubber',1.14,4)
    for i in range(7):
        for side in (-1,1):
            b.box(-2.,1.888*side,-6.56-1.116*i,3.362,.19,.489,'Tire',.078,2,(0,-.288,0))
    b.box(-2.,0,-5.78,5.22,4.24,1.49,'Graphite',.43,3)
    # Low thumb rest under the rear window, clear of the wrist and open heel.
    b.prism_xz([(-8.72,-4.403),(-8.22,-4.61),(-6.8,-4.79),(-4.42,-5.24),
                (-3.96,-3.07),(-6.6,-2.97),(-8.72,-3.43)],-1.906,1.906,'Graphite',.172,2)
    b.box(-8.7,0,-3.99,.305,3.345,.866,'Rubber',.141,3)
    b.box(-2.,0,-14.53,4.96,4.081,1.11,'Graphite',.341,3)
    guard = [(-4.496,-15.41),(6.82,-15.41),(10.36,-11.62),(10.36,-9.11),
             (6.63,-5.28),(4.841,-5.28),(9.073,-9.752),(9.073,-11.09),
             (6.113,-14.23),(-4.496,-14.23)]
    b.prism_xz(guard,-1.6,1.6,'Graphite',.231,3)
    for s in (-1,1):
        b.prism_xz([(6.74,-15.136),(10.081,-11.53),(10.081,-9.31),(6.533,-5.59),
                    (5.501,-5.59),(9.36,-9.682),(9.36,-11.2),(5.70,-15.136)],
                    s*1.56,s*1.66,'Silver',.037)
        for x,z in ((9.717,-10.391),(6.375,-14.78)):
            screw(b,x,1.66,z,.405,s)


def housing(b):
    shell = [(-6.51,-2.99),(-5.18,-4.77),(-3.61,-5.49),(9.77,-5.91),
             (11.53,-5.3),(11.53,-.9),(9.74,1.22),(6.96,1.39),
             (5.54,.386),(-4.96,.05),(-6.51,-.714)]
    b.prism_xz(shell,-2.936,2.936,'Graphite',.32,3)
    for s in (-1,1):
        b.prism_xz([(-1.62,-3.73),(.023,-5.214),(10.314,-5.538),(10.83,-4.562),
                    (10.83,-.638),(9.332,.696),(7.336,.764),(5.956,-.186),(.55,-.292),
                    (-1.62,-1.498)],s*2.586,s*3.264,'Silver',.198,2)
        b.prism_xz([(-1.34,-3.659),(.129,-5.015),(10.022,-5.272),(10.62,-4.48),
                    (10.62,-.771),(9.224,.459),(7.441,.552),(6.,-.427),(.614,-.571),
                    (-1.34,-1.624)],s*3.112,s*3.422,'Arctic',.132,2)
        for x,z in ((.309,-3.88),(9.76,-1.05),(9.76,-4.49)):
            screw(b,x,3.418,z,.305,s)
        b.box(-3.035,s*2.83,-1.95,2.84,.507,2.14,'Tire',.222)
    b.prism_xz([(-5.34,-.49),(-5.03,.164),(5.49,.624),(6.95,1.63),
                (8.862,1.55),(9.414,1.07),(7.024,.921),(5.61,.102)],
               -2.566,2.566,'Ivory',.146,2)
    b.box(7.921,0,1.65,1.572,2.845,.46,'Tire',.14,2)
    b.box(-3.22,0,.159,1.135,3.591,.417,'Rubber',.152,2)
    # Sealed one-piece cyan action window on the rear face.
    for x,y,h,w,mat,edge in [(-6.34,2.471,2.3,1.15,'Graphite',.337),
                              (-6.831,2.137,1.625,.482,'Silver',.194),
                              (-7.05,1.99,1.364,.347,'Rubber',.132),
                              (-7.214,1.603,.504,.155,'Ion',.07)]:
        b.box(x,0,-1.983,w,2*y,h,mat,edge,3)
    mark(b)


def meshes():
    b,a = forge.GeoBuilder(),forge.GeoBuilder()
    housing(b)
    handle(b)
    fork(b)
    wheel(a)
    mats = palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def spin(deg):
    base = Vector((X,0,Z))
    return Matrix.Translation(base) @ Matrix.Rotation(radians(deg),4,'Y') @ Matrix.Translation(-base)


def render(objs, folder):
    scene = bpy.context.scene
    scene.world = bpy.data.worlds.new('Flux studio')
    scene.world.color = (.041,.052,.078)
    scene.cycles.use_denoising = True
    scene.cycles.samples = 5 if STUDY else 14
    for eye,size,power,rgb in [
            ((35,36,50),39,48800,(1.,.89,.75)), ((27,-34,22),30,53500,(.58,.79,1.)),
            ((-45,24,20),24,20500,(.96,.98,1.)), ((15,18,-48),27,11500,(.82,.93,1.)),
            ((73,-11,9),21,18000,(1.,.88,.68))]:
        bpy.ops.object.light_add(type='AREA',location=eye)
        light = bpy.context.object
        light.data.energy = power
        light.data.size = size
        light.data.color = rgb
        light.rotation_euler = (Vector((17,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam = scene.camera = bpy.context.object
    cam.data.clip_start = .1
    scene.render.resolution_percentage = 100
    scene.render.resolution_x,scene.render.resolution_y = 1280,720
    shader = next(n for n in bpy.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    for key,eye,target,lens,scale in [
            ('pickup',(-38,54,14),(10,0,-5.6),51,None),
            ('side',(10,130,-5.8),(10,0,-5.8),0,41),
            ('play',None,None,0,None),
            ('front',(116,0,-4),(0,0,-5.8),0,42),
            ('rear',(-79,0,-4),(0,0,-5.8),0,42),
            ('detail',(3,37,14),(19,0,-4),43,None),
            ('pulse',(3,37,14),(19,0,-4),43,None),
            ('underside',(20,-49,-27),(11,0,-5),42,None),
            ('play-pulse',None,None,0,None)]:
        if STUDY and key=='front':
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = spin(-180 if key=='underside' else (120 if active else 0))
        shader.inputs['Emission Strength'].default_value = 5.7 if active else 1.4
        if eye is None:
            pitch,yaw,roll = -1.,-20.,-4.
            inverse = (Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @
                       Matrix.Rotation(radians(roll),3,'X')).transposed()
            cam.location = inverse @ Vector((-56.75,23.1,12.2))/.98
            fwd = inverse @ Vector((1,0,0))
            up = inverse @ Vector((0,0,1))
            cam.rotation_euler = Matrix((fwd.cross(up),up,-fwd)).transposed().to_euler()
            cam.data.type = 'PERSP'
            cam.data.sensor_fit = 'HORIZONTAL'
            cam.data.sensor_width = 36
            cam.data.lens = 18/tan(radians(38))
        else:
            forge.point_camera(cam,eye,target,lens,scale)
        scene.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
    objs[1].matrix_world = spin(0)


def configure():
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    scene.render.threads_mode = 'FIXED'
    scene.render.threads = 3
    bpy.context.preferences.filepaths.save_version = 0
    print(forge.configure_cycles(scene,samples=8,use_gpu=True), flush=True)


def measure(objs, exported=False):
    report = {}
    parts = []
    for obj in objs:
        mesh = obj.data
        mesh.calc_loop_triangles()
        bm = bmesh.new()
        bm.from_mesh(mesh)
        assert all(edge.is_manifold and edge.is_contiguous for edge in bm.edges), obj.name
        bm.free()
        pts = [obj.matrix_world @ v.co for v in mesh.vertices]
        faces = [tuple(t.vertices) for t in mesh.loop_triangles]
        shortest = min((pts[f[i]]-pts[f[i-1]]).length for f in faces for i in range(3))
        smallest = min(t.area for t in mesh.loop_triangles)
        mats = [m.name.partition('.')[0] for m in mesh.materials]
        record = dict(triangles=len(faces),bounds=studio.bounds(pts),slots=mats,
                      min_edge_cm=shortest,min_area_cm2=smallest)
        print(obj.name,record,flush=True)
        assert shortest>.001 and smallest>.000055 and all(t.normal.length>.98 for t in mesh.loop_triangles)
        if exported:
            assert len(faces)==len(mesh.polygons) and mesh.uv_layers.active
            assert all(-.001<=u<=1.001 for loop in mesh.uv_layers.active.data for u in loop.uv)
            assert sorted(mats)==['Chassis_'+NAME]+(['Ion'] if obj==objs[0] else [])
        report[obj.name] = record
        parts.append((pts,faces))
    body,action = parts
    fixed = BVHTree.FromPolygons(*body,all_triangles=True)
    # The three-spoke carrier remains in front of the mitt and between
    # the two fork cheeks at every angle. Prove the annular envelope first.
    outer = max(sqrt((p.x-X)**2 + (p.z-Z)**2) for p in action[0])
    half = max(abs(p.y) for p in action[0])
    assert abs(outer-8.)<.001
    assert abs(max(p.x for p in action[0])-SOCKETS['muzzle'][0])<.001
    def radii(points):
        local = [Vector((p.x-X,0.,p.z-Z)) for p in points]
        axis = sum(local,Vector()).normalized()
        return min(p.dot(axis) for p in local),max(p.length for p in local)
    inner = min(radii([action[0][j] for j in tri])[0] for tri in action[1])
    def gap(points):
        near,far = radii(points)
        return max(inner-far,near-outer,min(p.y for p in points)-half,-half-max(p.y for p in points))
    clearance = min(gap([body[0][j] for j in tri]) for tri in body[1])
    print('Bearing gap',inner,outer,half,clearance,flush=True)
    assert clearance>.07,clearance
    for deg in range(-360,361,5):
        turn = spin(deg)
        moved = BVHTree.FromPolygons([turn @ p for p in action[0]],action[1],all_triangles=True)
        assert not fixed.overlap(moved), ('Wheel obstruction',deg)
    grip = Vector(SOCKETS['grip_r'])
    fingers = []
    for sign in (-1,1):
        ray = Vector((0,sign,0))
        hit = fixed.ray_cast(grip-ray*8,ray,12)[0]
        assert hit and (hit-grip).length<2.5,hit
        fingers.append(list(hit))
        assert not fixed.ray_cast(Vector((5.,-8.*sign,-10.)),ray,16)[0]
    me = objs[0].data
    ion = [body[0][v] for p in me.polygons if me.materials[p.material_index].name=='Ion'
           for v in p.vertices]
    assert ion and max(v.x for v in ion)<-7.
    return dict(meshes=report,grip=fingers,ion=studio.bounds(ion),axle=(X,0,Z),
                samples=145,degrees=[-360,360],radius=[inner,outer],clearance_cm=clearance)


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
    (ROOT/'roundtrip.json').write_text(json.dumps(report,indent=2,allow_nan=False))
    return report


def save_motion(wheel):
    """Preview the stock contact, recovery and optional heavy rule in Blender."""
    scene=bpy.context.scene
    scene.render.fps=60
    scene.frame_start,scene.frame_end=0,65
    scene.render.filepath='//motion/flux-'
    # Use an axle object so interpolation also preserves the pivot between samples.
    axle=bpy.data.objects.new('Flux bearing',None)
    scene.collection.objects.link(axle)
    axle.location=(X,0,Z)
    wheel.parent=axle
    wheel.location=(-X,0,-Z)
    shader=next(n for n in bpy.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    lamp=shader.inputs['Emission Strength']
    for frame,title in [(0,'Idle'),(5,'Primary'),(26,'Recovered'),(37,'Heavy override'),(58,'Recovered')]:
        scene.timeline_markers.new(title,frame=frame)
    def turn(t):
        age=min(1.,max(0.,t/(.34*60.)))
        tail=max(0.,(age-.84)/.16)
        return (age-.08*tail*tail)/.92
    for f in range(scene.frame_end+1):
        angle=120.*turn(f-5)+360.*turn(f-37)
        axle.rotation_euler.y=radians(angle)
        axle.keyframe_insert(data_path='rotation_euler',index=1,frame=f)
        # Illustrative lamp only. In play, the actor supplies the hit cue.
        lamp.default_value=1.4+4.3*max(0.,1.-min(abs(f-6),abs(f-38))/10.)
        lamp.keyframe_insert(data_path='default_value',frame=f)
    for f,deg in ((26,120.),(58,480.),(0,0.)):
        scene.frame_set(f)
        assert np.max(np.abs(np.array(wheel.matrix_world)-np.array(spin(deg))))<.0001
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'FluxMotion.blend'),compress=True)


def main():
    if '--audit' in sys.argv:
        audit()
        return
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'FluxBaked.blend'))
        configure()
        render([bpy.data.objects['SM_'+NAME+s] for s in ('','_Action')],ROOT/'review')
        return
    folder = ROOT/('study' if STUDY else 'review')
    for d in (folder,ROOT/'fbx',ROOT/'textures'):
        d.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    configure()
    objs = meshes()
    source = measure(objs)
    if STUDY:
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'FluxStudy.blend'),compress=True)
        render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'FluxSource.blend'),compress=True)
    # Reuse the linear-to-sRGB and atlas protection shared with Pulse.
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
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'FluxBaked.blend'),compress=True)
    render(objs,folder)
    save_motion(objs[1])
    result = audit()
    rig = dict(id=NAME,**SOCKETS,ion=ION)
    for key in ('triangles','bounds'):
        rig[key] = {name:entry[key] for name,entry in result['meshes'].items()}
        for name,value in rig[key].items():
            np.testing.assert_allclose(source['meshes'][name][key],value,rtol=0,atol=.0001)
    for lower,upper in rig['bounds'].values():
        lower[1],upper[1] = -upper[1],-lower[1]
    (ROOT/'rig.json').write_text(json.dumps(rig,indent=2,allow_nan=False))


if __name__=='__main__':
    main()
