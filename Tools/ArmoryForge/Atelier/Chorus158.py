"""Chorus r01. Blender 5.3, cm, +X forward, positive Y is the player's left.
Set MA_ATELIER to a private stage. Pass -- --study for development renders,
-- --audit for a clean FBX reload, -- --review for the baked views.
"""
import json
import os
import sys
from math import cos, radians, sin, sqrt, tan, tau
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import HeroWeapons157 as forge
import Glacier158 as studio
from Flux158 import configure, screw
from SurfaceDetail158 import finish

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Chorus158'
STUDY = '--study' in sys.argv
Z = -2.22
PIVOT = Vector((29.,0.,Z))
SOCKETS = dict(grip_r=(2.,0.,-9.),grip_l=(19.,0.,-6.5),muzzle=(46.5,0.,Z))
GLOW = '53ffb6'
ION = (.086,1.,.47)


def worked_finish(material):
    """Surface wear in the rest frame of each component, dimensions in cm."""
    tree = material.node_tree
    node, link = tree.nodes.new, tree.links.new
    pos = next(n for n in tree.nodes if n.type=='TEX_COORD').outputs['Object']
    bsdf = next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
    bump = next(n for n in tree.nodes if n.type=='BUMP').inputs['Height']
    xyz = node('ShaderNodeSeparateXYZ')
    link(pos,xyz.inputs[0])
    x,y,z = xyz.outputs

    def op(kind,a,b=None):
        n = node('ShaderNodeMath')
        n.operation = kind
        for index,v in enumerate((a,b)):
            if isinstance(v,float):
                n.inputs[index].default_value = v
            elif v is not None:
                link(v,n.inputs[index])
        return n.outputs[0]

    def ramp(a,start,end,lo=0.,hi=1.):
        n = node('ShaderNodeMapRange')
        link(a,n.inputs[0])
        for socket,value in zip(list(n.inputs)[1:5],(start,end,lo,hi)):
            socket.default_value = value
        return n.outputs['Result']

    def grain(axis):
        scale = node('ShaderNodeVectorMath')
        scale.operation = 'MULTIPLY'
        link(pos,scale.inputs[0])
        scale.inputs[1].default_value = axis
        noise = node('ShaderNodeTexNoise')
        link(scale.outputs[0],noise.inputs[0])
        noise.inputs['Scale'].default_value = 1.
        noise.inputs['Detail'].default_value = 3.
        return noise.outputs['Fac']

    def layer(key,fac,color,blend='MIX'):
        dest = bsdf.inputs[key]
        link(forge.make_mix_rgba(tree.nodes,tree.links,fac,dest.links[0].from_socket,color,blend),dest)

    if material.name=='Silver':
        # Long draw marks in the exposed steel faces. Leave the screw heads alone.
        brush = grain((.31,6.6,5.8))
        fin = op('MULTIPLY',ramp(z,1.,1.6),ramp(x,25.,24.))
        layer('Base Color',fin,ramp(brush,.30,.70,.51,1.36),'MULTIPLY')
        layer('Roughness',fin,ramp(brush,.30,.70,1.53,.61),'MULTIPLY')
        # The metal under the guide shroud must not outshine either idle bank.
        seat = ramp(x,32.,33.85)
        layer('Base Color',seat,(.12,.148,.173),'MULTIPLY')
        layer('Roughness',seat,(.43,)*3)
        relief = op('MULTIPLY',fin,op('MULTIPLY',brush,.64))
    elif material.name=='Copper':
        # Circumferential tool grain with a polished shoulder beside each window row.
        grain_x = grain((6.1,.55,.55))
        edge = op('ABSOLUTE',op('SUBTRACT',x,29.))
        rim = ramp(op('ABSOLUTE',op('SUBTRACT',edge,3.25)),.49,.18)
        rub = op('MULTIPLY',rim,ramp(grain_x,.29,.75,.18,.88))
        layer('Base Color',.58,ramp(grain_x,.31,.7,.51,1.48),'MULTIPLY')
        layer('Base Color',rub,(.88,.42,.195))
        layer('Roughness',rub,(.196,)*3)
        relief = op('MULTIPLY',grain_x,.42)
    elif material.name=='Graphite':
        # Recessed ceramic seats where each bank meets the graphite guide.
        bank = op('ABSOLUTE',op('SUBTRACT',z,Z))
        lip = ramp(op('ABSOLUTE',op('SUBTRACT',bank,2.247)),1.81,.96)
        seat = op('MULTIPLY',lip,ramp(x,32.9,33.75))
        layer('Base Color',seat,(.003,.005,.007))
        layer('Roughness',seat,(.48,)*3)
        relief = op('MULTIPLY',seat,-.28)
    else:
        # Pigment loss on the upper panels and the edge of the removable aft dome.
        speck = grain((2.8,4.3,4.8))
        shoulder = ramp(z,.14,1.65)
        rear = ramp(x,-4.71,-5.54)
        seam = ramp(op('ABSOLUTE',op('SUBTRACT',x,2.96)),.62,.09)
        exposed = op('MAXIMUM',rear,op('MAXIMUM',seam,op('MULTIPLY',shoulder,.47)))
        wear = op('ADD',speck,op('MULTIPLY',exposed,.125))
        primer = ramp(wear,.682,.736)
        polish = ramp(wear,.751,.795)
        layer('Base Color',primer,(.18,.101,.079))
        layer('Base Color',polish,(.48,.398,.345))
        layer('Metallic',polish,(.85,)*3)
        layer('Roughness',primer,(.53,)*3)
        layer('Roughness',polish,(.27,)*3)
        relief = op('MULTIPLY',primer,-.35)
        bump.node.inputs['Distance'].default_value = .030
    link(op('ADD',bump.links[0].from_socket,relief),bump)


def palette():
    forge.MAT_DEFS.update({
        'Garnet': ((.455,.166,.191),.54,.265,.45,(.94,.65,.47),2.3,(1,5,2),(0,0,0),0,.056,'paint'),
        'Merlot': ((.309,.112,.142),.57,.30,.46,(.82,.53,.42),3,(1,7,2),(0,0,0),0,.057,'paint'),
        'Copper': ((.821,.444,.268),.81,.231,.37,(1.,.798,.581),2,(1,3,2),(0,0,0),0,.048,'metal'),
        'Edge': ((.983,.64,.41),.82,.21,.38,(1.,.93,.78),2,(1,4,1),(0,0,0),0,.036,'metal'),
        'Graphite': ((.175,.188,.208),.67,.25,.52,(.64,.61,.57),3,(2,5,2),(0,0,0),0,.067,'cast'),
        'Rubber': ((.064,.071,.079),.08,.48,.64,(.22,.228,.241),2,(2,5,2),(0,0,0),0,.089,'knurl'),
        'Tread': ((.136,.15,.157),.12,.425,.59,(.37,.39,.407),2,(2,6,3),(0,0,0),0,.088,'grip'),
        'Silver': ((.721,.759,.809),.78,.181,.43,(.961,.877,.805),2,(2,11,1),(0,0,0),0,.028,'metal'),
        'Marker': ((.99,.973,.878),.24,.19,.38,(.945,.916,.86),1,(1,1,1),(.94,.836,.761),.82,.015,'paint'),
        'Halo': ((1.,.566,.085),.21,.17,.33,(1.,.75,.32),2,(1,1,1),(1.,.26,.006),3.,.004,'glass'),
        'Tally': ((1.,.637,.143),.44,.19,.38,(1.,.82,.56),2,(2,3,1),(1.,.496,.056),1.185,.026,'glass'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    finish(mats['Garnet'],enamel=True,span=16.,offset=(.35,.57,.11),amount=.75)
    finish(mats['Merlot'],enamel=True,span=13.,offset=(.63,.54,.28),amount=.62)
    finish(mats['Copper'],span=16.,offset=(.36,.73,.29),amount=.67)
    finish(mats['Edge'],span=9.,amount=.48)
    finish(mats['Graphite'],span=14.,offset=(.13,.54,.62),amount=.79)
    finish(mats['Silver'],span=15.,offset=(.59,.26,.51),amount=.43)
    finish(mats['Rubber'],span=7.,amount=.074)
    finish(mats['Tread'],span=6.,amount=.115)
    for key in ('Garnet','Merlot','Copper','Graphite','Silver'):
        worked_finish(mats[key])
    return mats


def collar(a):
    # Four recessed graphite windows cut into a warm copper jacket. The
    # ceramic witness is unique, midway between adjacent openings.
    def band(x,w,r,inner,mat,edge=.046,n=48,steps=1):
        a.cyl(x,0,Z,w,r,inner,mat,n=n,bevel=edge,segs=steps)
    band(29.,7.682,6.523,5.467,'Graphite',.121,steps=2)
    band(29.,6.924,6.726,6.375,'Copper',.103,steps=2)
    for side in (-1,1):
        band(29.+side*3.291,.619,6.94,6.381,'Copper',.103,steps=2)
        band(29.+side*3.23,.235,6.976,6.815,'Edge',.049)
        band(29.+side*2.516,.228,6.804,6.46,'Merlot',.051)
    for i in range(4):
        angle = 38.+i*90.
        for w,r0,r1,d,mat in [(4.34,6.536,6.882,17.,'Edge'),(4.029,6.62,6.931,15.55,'Graphite'),
                              (3.68,6.716,6.949,14.02,'Rubber')]:
            a.arc_band(29.,0,Z,w,r0,r1,angle-d,angle+d,mat,12,.073)
    a.arc_band(29.,0,Z,4.512,6.552,6.856,-10.7,-3.3,'Graphite',7,.05)
    a.arc_band(29.,0,Z,4.218,6.739,6.978,-9.61,-4.39,'Marker',6,.058)


def emitters(b):
    # Two stationary ceramic light guides each with a continuous exposed
    # front and side. The front center between them remains the effect origin.
    b.cyl(28.449,0,Z,10.202,5.241,mat='Graphite',n=56,bevel=.158,segs=2)
    for x in (24.828,33.153):
        b.cyl(x,0,Z,.474,5.912,4.793,'Rubber',n=64,bevel=.105,segs=2)
        b.cyl(x,0,Z,.156,5.944,5.668,'Silver',n=64,bevel=.039)
    b.box(39.23,0,Z,12.524,4.3,1.265,'Rubber',.379,3)
    for side in (-1,1):
        z = Z+2.247*side
        b.box(39.743,0,z,12.85,8.097,3.972,'Graphite',1.62,5)
        b.box(39.944,0,z,12.828,8.33,2.832,'Rubber',1.214,4)
        b.box(39.89,0,z,12.817,8.544,2.066,'Silver',.889,4)
        b.box(39.867,0,z,13.266,8.697,1.555,'Ion',.727,5)
        for sign in (-1,1):
            b.prism_xz([(44.656,z+1.514),(45.432,z+1.506),(46.458,z+.616),(46.458,z-.526),
                        (45.105,z-1.68),(44.176,z-1.668),(45.21,z-.689),(45.23,z+.451)],
                       sign*3.211,sign*4.497,'Graphite',.138,3)
        # Bumper rails flank each face, raked into the light guides.
        for sign in (-1,1):
            zz = z+1.574*sign
            studio.shell(b,[(33.144,3.973,zz-.527,zz+.527,.308),
                            (43.456,3.942,zz-.5,zz+.5,.316),
                            (46.435,3.469,zz-.324,zz+.324,.176)],'Graphite',.064)
        b.box(39.019,0,z+side*2.072,10.7,4.346,.538,'Graphite',.218,3)
        for i in range(4):
            b.box(35.312+i*1.847,0,z+side*2.356,.416,3.478,.182,'Rubber',.069,2)


def grip(b):
    # A stepped, oval rubber handle under the aft dome. The open arch
    # deliberately leaves room for a curled index finger.
    b.box(2,0,-12.67,4.36,3.59,11.994,'Rubber',1.31,5)
    for i in range(7):
        b.box(2,0,-10.093-i*1.188,4.355,3.707,1.031,'Tread',.47,4)
    b.box(1.83,0,-18.335,5.093,4.114,1.156,'Graphite',.399,3)
    b.box(1.858,0,-18.588,5.197,4.22,.864,'Rubber',.33,3)
    b.box(2,0,-18.97,3.38,2.884,.225,'Tread',.102,2)
    for s in (-1,1):
        b.box(2,2.116*s,-18.41,2.438,.161,.342,'Tally',.067,2)
    # Recessed thumb saddle underneath the aft cap.
    b.prism_xz([(-6.433,-6.403),(-4.132,-6.503),(-2.167,-6.89),(.454,-8.251),
                (2.018,-7.771),(1.773,-4.172),(-5.016,-3.927)],
               -3.319,3.319,'Graphite',.33,3)
    b.box(2,0,-7.996,5.169,4.213,1.632,'Graphite',.531,4)
    b.prism_xz([(3.,-6.),(3.919,-8.84),(6.751,-8.843),(8.165,-6.343)],-1.928,1.928,'Graphite',.299,3)
    b.prism_xz([(6.127,-6.973),(7.517,-7.558),(8.117,-8.901),(7.997,-9.85),
                (9.056,-8.812),(9.173,-6.028),(6.128,-5.102)],-.683,.683,'Tread',.174,3)
    b.prism_xz([(7.656,-8.443),(7.155,-7.455),(7.984,-7.28),(9.572,-10.86),
                (13.041,-10.718),(16.323,-7.127),(18.002,-7.132),
                (13.812,-11.692),(8.859,-11.978),(8.201,-11.608),(7.971,-10.474)],-1.296,1.296,'Graphite',.136,3)


def pad(b):
    # Fixed at the world contact and extended back underneath the moving
    # assembly. Every part spanning a collar station stays below its OD.
    b.prism_xz([(15.637,-6.088),(17.053,-10.879),(24.744,-11.042),(24.589,-5.446),
                (22.831,-4.749),(17.41,-4.686)],-3.011,3.011,'Graphite',.402,3)
    b.prism_xz([(16.274,-9.884),(17.014,-13.084),(35.404,-13.082),(39.517,-10.259),
                (39.103,-9.614),(17.418,-9.582)],-3.365,3.365,'Rubber',.244,4)
    b.prism_xz([(16.234,-9.478),(16.949,-10.625),(37.816,-10.694),(39.742,-9.828),
                (39.233,-9.462)],-3.543,3.543,'Graphite',.244,3)
    for s in (-1,1):
        for i in range(8):
            b.box(21.461+1.813*i,s*3.348,-11.773,.941,.274,2.344,'Tread',.121,3,(0,-.432,0))
        screw(b,18.49,3.347,-11.495,.287,s)


def fins(b):
    # Bent stainless wings. The small inboard taper exposes a channel
    # between their roots when looking along the dorsal spine.
    for s in (-1,1):
        def wing(profile,lo,hi,mat,edge):
            xf = Matrix.Identity(4)
            xf[1][0] = .062*s
            xf[1][2] = -.186*s
            b.prism_xz(profile,lo*s,hi*s,mat,edge,2,xf)
        wing([(3.882,3.139),(8.218,4.483),(16.561,4.551),(21.266,2.108),
              (22.786,1.02),(13.582,.879),(8.885,2.225)],2.212,4.347,'Graphite',.183)
        wing([(-2.829,6.536),(1.439,6.432),(6.251,5.907),(10.793,5.14),(14.064,4.023),
              (18.35,2.446),(23.527,1.972),(23.388,1.237),(13.273,1.204),
              (10.024,3.169),(6.844,4.343),(1.342,5.478),(-2.926,6.042)],3.462,5.405,'Silver',.193)
        wing([(4.98,5.141),(11.274,3.678),(14.431,1.771),(22.453,1.674),
              (13.492,1.551),(10.694,3.544)],5.226,5.439,'Graphite',0.)


def hull(b):
    # Rounded cover set above the optical axis so the wrist tucks below
    # the dome. The single amber ring stays visible behind the two fins.
    def dome(sections,mat,edge):
        b.loft_x([(x,[(y*cos(t),z+h*sin(t)) for t in np.linspace(0,tau,44,endpoint=False)])
                  for x,y,h,z in sections],mat,edge,2)
    dome([(-8.117,2.268,2.228,-1.242),(-7.518,3.382,3.165,-1.19),(-5.817,4.628,4.125,-1.081),
          (-2.3,5.13,4.434,-1.126),(3.433,5.194,4.836,-1.132),(6.661,4.883,4.969,-1.01)],'Graphite',0.)
    dome([(-5.54,4.812,4.325,-1.083),(-3.886,5.291,4.75,-1.),(-.107,5.497,5.043,-1.14),
          (2.774,5.381,5.24,-1.252)],'Garnet',.117)
    for x,w,r,h,mat in [(-8.04,.568,2.47,.0,'Rubber'),(-8.295,.351,2.147,.0,'Graphite'),
                         (-8.443,.322,1.86,1.275,'Copper'),(-8.645,.273,1.73,1.392,'Halo'),
                         (-8.609,.317,1.367,.0,'Rubber')]:
        b.cyl(x,0,-1.242,w,r,h,mat,n=40,bevel=.068,segs=2)
    studio.shell(b,[(1.86,3.611,-7.49,1.387,1.005),(5.111,4.737,-7.391,3.647,1.621),
                    (19.261,4.775,-7.411,3.439,1.652),(24.872,4.318,-7.557,2.457,1.888)],'Rubber',.245)
    studio.shell(b,[(2.996,5.152,-4.454,4.116,1.645),(7.802,5.213,-4.697,4.151,1.639),
                    (19.913,5.38,-4.529,3.291,1.402),(24.465,4.511,-5.119,2.726,1.579)],'Merlot',.254)
    for s in (-1,1):
        def panel(points,y0,y1,mat,edge):
            b.prism_xz(points,y0*s,y1*s,mat,edge,2)
        panel([(1.169,-1.63),(1.851,1.14),(4.174,1.729),(14.462,1.502),(23.781,.679),
               (23.877,-4.866),(22.398,-6.017),(11.877,-5.986),(8.468,-2.735),(2.135,-2.735)],
              4.224,5.656,'Garnet',.188)
        panel([(4.363,-.473),(13.753,-.863),(18.13,-4.698),(21.993,-4.756),
               (22.321,-2.463),(17.116,-2.041),(14.539,.132),(4.127,.334)],5.46,5.734,'Merlot',.076)
        panel([(2.226,-3.087),(8.233,-3.08),(10.113,-4.922),(9.812,-5.868),(1.976,-5.712)],
              3.774,5.242,'Graphite',.215)
        b.box(5.837,s*5.238,-4.399,5.853,.48,1.984,'Rubber',.235,3)
        for i in range(5):
            b.box(4.198+i*.827,s*5.51,-4.395,.342,.23,1.109,'Tally',.091,3,(0,-.085,0))
        b.box(19.782,5.753*s,-3.128,4.545,.195,1.318,'Rubber',.09,2)
        b.box(19.81,5.843*s,-3.123,3.421,.104,.412,'Graphite',.032,2)
        for x,y,z,size in [(2.671,5.647,.13,.303),(22.994,5.64,-2.113,.253),
                           (12.937,5.64,-5.286,.243),(-2.338,5.41,-1.72,.279)]:
            screw(b,x,y,z,size,s)


def meshes():
    b,a = forge.GeoBuilder(),forge.GeoBuilder()
    hull(b)
    fins(b)
    pad(b)
    grip(b)
    emitters(b)
    collar(a)
    mats = palette()
    return [g.to_object('SM_'+NAME+s,mats) for g,s in zip((b,a),('','_Action'))]


def spin(deg):
    return Matrix.Translation(PIVOT) @ Matrix.Rotation(radians(deg),4,'X') @ Matrix.Translation(-PIVOT)


def split_banks(body):
    mesh = body.data
    upper = mesh.materials.find('Ion')
    assert upper >= 0
    lower = mesh.materials[upper].copy()
    lower.name = 'IonLower'
    mesh.materials.append(lower)
    for poly in mesh.polygons:
        if poly.material_index==upper and poly.center.z<Z:
            poly.material_index = len(mesh.materials)-1


def banks(body):
    return [next(n for n in body.data.materials[name].node_tree.nodes
                 if n.type=='BSDF_PRINCIPLED').inputs['Emission Strength']
            for name in ('Ion','IonLower')]


# Two primary shots followed by four ticks of the sustained link.
SHOTS = [(4/60.,0),(4/60.+.11,1)]+[(26/60.+.065*i,2) for i in range(4)]


def pose(frame):
    t = frame/60.
    angle = 0.
    strength = [.42,.42]
    for index,(time,bank) in enumerate(SHOTS):
        if t < time:
            break
        age = t-time
        period = .065 if bank==2 else .11
        u = min(1.,age/(.95*period))
        angle = -90.*(index+u*(2.-u))  # UE +X turn, Y reflected for Blender
        remaining,fade = (.16,.05) if bank==2 else (.10,.08)
        power = 2.7*min(1.,max(0.,(remaining-age)/fade))
        strength = [.42+(power if bank in (i,2) else 0.) for i in range(2)]
    return angle,strength


def save_motion(objs,filename):
    """Full-motion study. Sample FMechanism::TurnDegrees and SyncBanks at 60 Hz."""
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end, scene.render.fps = 0, 54, 60
    scene.render.filepath = '//motion/chorus-'
    body,rotor = objs
    lights = banks(body)
    axle = bpy.data.objects.new('Chorus collar axle',None)
    scene.collection.objects.link(axle)
    axle.location = PIVOT
    rotor.parent = axle
    rotor.location = -PIVOT
    rotor.rotation_euler = (0.,0.,0.)
    for event,(time,bank) in enumerate(SHOTS):
        scene.timeline_markers.new(('Upper','Lower','Link')[bank]+' '+str(event+1),frame=round(time*60))
    for frame in range(scene.frame_end+1):
        angle,strength = pose(frame)
        axle.rotation_euler.x = radians(angle)
        axle.keyframe_insert(data_path='rotation_euler',index=0,frame=frame)
        for light,value in zip(lights,strength):
            light.default_value = value
            light.keyframe_insert(data_path='default_value',frame=frame)
    for frame,top,bottom in ((4,True,False),(11,False,True),(26,True,True),(54,False,False),(0,False,False)):
        scene.frame_set(frame)
        assert tuple(light.default_value>2. for light in lights)==(top,bottom)
        assert (rotor.matrix_world @ PIVOT-PIVOT).length < .0001
        if frame in (0,54):
            assert abs(axle.rotation_euler.x-radians(-540. if frame else 0.))<.0001
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/filename),compress=True)


def render(objs, folder):
    scene = bpy.context.scene
    scene.world = bpy.data.worlds.new('Chorus studio')
    scene.world.color = (.041,.052,.078)
    scene.cycles.use_denoising = True
    scene.cycles.samples = 8 if STUDY else 14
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

    body,rotor = objs
    for key,eye,target,lens,scale in [
            ('pickup',(-38,65,19),(17,0,-5.),46,None),
            ('side',(19,130,-5.8),(19,0,-5.8),0,61),
            ('fins',(-7,24,19),(7,0,1.25),45,None),
            ('front',(116,0,-5.8),(0,0,-5.8),0,51),
            ('rear',(-79,0,-5.8),(0,0,-5.8),0,51),
            ('detail',(53,28,8),(35,0,-2.),47,None),
            ('upper',(53,28,8),(35,0,-2.),47,None),
            ('quarter',(53,28,8),(35,0,-2.),47,None),
            ('linked',(53,28,8),(35,0,-2.),47,None),
            ('underside',(34,-69,-38),(19,0,-6),42,None),
            ('play-quarter',None,None,0,None),
            ('play',None,None,0,None)]:
        angle,strength = pose({'upper':5,'quarter':10.6,'play-quarter':10.6,'linked':34}.get(key,0))
        rotor.matrix_world = spin(angle)
        for light,value in zip(banks(body),strength):
            light.default_value = value
        if eye is None:
            pitch,yaw,roll = .2,-20.,-14.
            inverse = (Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @
                       Matrix.Rotation(radians(roll),3,'X')).transposed()
            cam.location = inverse @ Vector((-59.,21.5,12.1))/.96
            fwd = inverse @ Vector((1,0,0))
            up = inverse @ Vector((0,0,1))
            cam.rotation_euler = Matrix((fwd.cross(up),up,-fwd)).transposed().to_euler()
            cam.data.type = 'PERSP'
            cam.data.sensor_fit = 'HORIZONTAL'
            cam.data.sensor_width = 36
            cam.data.lens = 18/tan(radians(37))
        else:
            forge.point_camera(cam,eye,target,lens,scale)
        scene.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
    rotor.matrix_world = spin(0)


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
            assert sorted(mats)==['Chassis_'+NAME]+([] if obj.name.endswith('_Action') else ['Ion','IonLower'])
        report[obj.name] = record
        parts.append((pts,faces))
    body,action = parts
    fixed = BVHTree.FromPolygons(*body,all_triangles=True)

    def radius(p):
        return sqrt(p.y**2+(p.z-Z)**2)
    outer = max(map(radius,action[0]))
    inner = min(map(radius,action[0]))*cos(tau/96)
    lo = min(p.x for p in action[0])
    hi = max(p.x for p in action[0])
    assert abs(max(p.x for p in body[0])-SOCKETS['muzzle'][0])<.001
    # Conservative swept annulus, including the ring chord sagitta.
    def gap(pts):
        return max(lo-max(p.x for p in pts),min(p.x for p in pts)-hi,
                   inner-max(map(radius,pts)),Z-outer-max(p.z for p in pts))
    clearance = min(gap([body[0][j] for j in tri]) for tri in body[1])
    print('Collar clearance',lo,hi,outer,inner,clearance,flush=True)
    assert clearance>.048,clearance
    for deg in range(0,360,5):
        turn = spin(deg)
        moved = BVHTree.FromPolygons([turn @ p for p in action[0]],action[1],all_triangles=True)
        assert not fixed.overlap(moved), ('Collar obstruction',deg)
    contacts = {}
    for key in ('grip_r','grip_l'):
        grip = Vector(SOCKETS[key])
        contacts[key] = []
        for sign in (-1,1):
            ray = Vector((0,sign,0))
            hit = fixed.ray_cast(grip-ray*8,ray,12)[0]
            assert hit and (hit-grip).length<(2.5 if key=='grip_r' else 4.8),hit
            contacts[key].append(list(hit))
    me = objs[0].data
    faces = {}
    if exported:
        for name,sign in [('Ion',1),('IonLower',-1)]:
            verts = [body[0][v] for p in me.polygons if me.materials[p.material_index].name==name for v in p.vertices]
            assert verts and all((v.z-Z)*sign>1.4 for v in verts)
            faces[name] = studio.bounds(verts)
    return dict(meshes=report,contacts=contacts,emitters=faces,pivot=list(PIVOT),radius_cm=outer,
                samples=72,step_degrees=5,clearance_cm=clearance)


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


def main():
    if '--audit' in sys.argv:
        audit()
        return
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'ChorusBaked.blend'))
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
        split_banks(objs[0])
        (ROOT/'study.json').write_text(json.dumps(source,indent=2,allow_nan=False))
        render(objs,folder)
        save_motion(objs,'ChorusStudy.blend')
        return
    forge.unwrap_combined_uv0(objs)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ChorusSource.blend'),compress=True)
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
    split_banks(objs[0])
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ChorusBaked.blend'),compress=True)
    render(objs,folder)
    save_motion(objs,'ChorusMotion.blend')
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
