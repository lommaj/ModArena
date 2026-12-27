"""Translocator r01. In Blender background mode point MA_ATELIER at a private stage.
Use -- --study for source views, -- --audit for a fresh FBX reload, -- --review
for baked views or omit the flag to rebuild. Dimensions in cm, Y reversed in UE.
"""
import json
import os
import sys
from math import cos, radians, sin, sqrt, tan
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
NAME = 'Translocator158'
STUDY = '--study' in sys.argv
PIVOT = Vector((20.,0.,.5))
SOCKETS = dict(grip_r=(0.,0.,-6.5),grip_l=(4.,-1.5,-7.5),muzzle=(26.,0.,.5))
GLOW = 'ff860f'
ION = (1.,.24,.012)
ACTION_ION = (.035,.88,1.)


def instrument_finish(material):
    """Object-space wear in cm. Each mask travels with its own rigid part."""
    tree = material.node_tree
    node, link = tree.nodes.new, tree.links.new
    pos = next(n for n in tree.nodes if n.type=='TEX_COORD').outputs['Object']
    bsdf = next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
    bump = next(n for n in tree.nodes if n.type=='BUMP')
    xyz = node('ShaderNodeSeparateXYZ')
    link(pos,xyz.inputs[0])
    x,y,z = xyz.outputs

    def op(kind,a,b=None):
        n = node('ShaderNodeMath')
        n.operation = kind
        for i,v in enumerate((a,b)):
            if isinstance(v,(float,int)):
                n.inputs[i].default_value = v
            elif v is not None:
                link(v,n.inputs[i])
        return n.outputs[0]

    def ramp(value,start,end,lo=0.,hi=1.):
        n = node('ShaderNodeMapRange')
        link(value,n.inputs[0])
        for socket,v in zip(list(n.inputs)[1:5],(start,end,lo,hi)):
            socket.default_value = v
        return n.outputs['Result']

    def grain(axis):
        scale = node('ShaderNodeVectorMath')
        scale.operation = 'MULTIPLY'
        link(pos,scale.inputs[0])
        scale.inputs[1].default_value = axis
        n = node('ShaderNodeTexNoise')
        link(scale.outputs[0],n.inputs[0])
        n.inputs['Scale'].default_value = 1.
        n.inputs['Detail'].default_value = 2.
        return n.outputs['Fac']

    def layer(key,fac,color,blend='MIX'):
        dest = bsdf.inputs[key]
        original = dest.links[0].from_socket if dest.is_linked else (dest.default_value,)*3
        link(forge.make_mix_rgba(tree.nodes,tree.links,fac,original,color,blend),dest)

    def mul(a,b):
        return op('MULTIPLY',a,b)

    def add(a,b):
        return op('ADD',a,b)

    def band(value,center,width,fade):
        return ramp(op('ABSOLUTE',add(value,-center)),fade,width)

    def radius(a,b):
        return op('SQRT',add(mul(a,a),mul(b,b)))

    name = material.name
    tile = bump.inputs['Height'].links[0].from_socket
    relief = mul(tile,.29)
    strength = .020
    if name in ('Petrol','Marine'):
        # A few salts in the cast alloy, and bare edges along the housing
        # split, assembly screws and forward lip where the disc passes.
        seats = ((-1.188,-2.643),(9.716,-2.662),(23.677,-3.237)) if name=='Petrol' else (
            (1.115,-.01),(1.022,-2.717),(5.272,-.005),(7.4,-2.898))
        wear = 0.
        for u,v in seats:
            dist = radius(add(x,-u),add(z,-v))
            wear = op('MAXIMUM',wear,ramp(dist,.85,.177))
        wear = mul(wear,ramp(op('ABSOLUTE',y),2.95,3.62))
        if name=='Petrol':
            join = band(x,0.,.21,.75)
            nose = mul(ramp(x,23.,25.),ramp(z,-2.65,-1.3))
            heel = mul(ramp(x,-6.8,-8.42),ramp(z,-1.1,.21))
            wear = op('MAXIMUM',wear,op('MAXIMUM',join,add(nose,heel)))
        streak = grain((.46,3.1,4.8))
        fleck = grain((3.3,3.9,3.6))
        cut = add(add(mul(fleck,.74),mul(streak,.26)),mul(wear,.25))
        oxide = ramp(cut,.673,.738)
        exposed = ramp(cut,.745,.82)
        layer('Base Color',1.,ramp(streak,.26,.75,.76,1.27),'MULTIPLY')
        layer('Base Color',oxide,(.148,.098,.058))
        layer('Base Color',exposed,(.426,.405,.348))
        layer('Roughness',oxide,(.503,)*3)
        layer('Roughness',exposed,(.234,)*3)
        layer('Metallic',exposed,(.81,)*3)
        relief = add(relief,add(mul(fleck,.115),mul(oxide,-.71)))
    elif name in ('Silver','Graphite'):
        # Turned stainless skin with horizontal brush, two fine shoulder
        # tracks and occasional transfer in the wake of the latch pads.
        r = radius(add(x,-20.),y)
        disc = mul(ramp(x,13.6,14.),ramp(z,-1.08,-.89))
        rim = mul(disc,ramp(r,5.53,5.90))
        striae = grain((.32,.32,8.7))
        brush = grain((.4,4.1,4.5))
        contact = mul(ramp(x,16.,17.),band(z,-1.1,.073,.23))
        rings = mul(rim,add(band(z,-.046,.018,.063),band(z,.978,.016,.055)))
        layer('Base Color',.68,ramp(brush,.3,.72,.66,1.28),'MULTIPLY')
        layer('Base Color',disc,ramp(striae,.25,.76,.76,1.24),'MULTIPLY')
        layer('Base Color',rings,(.111,.099,.079))
        layer('Roughness',disc,ramp(striae,.29,.71,.151,.32))
        if name=='Silver':
            layer('Base Color',contact,(.511,.361,.193))
            layer('Roughness',contact,(.197,)*3)
        relief = add(mul(tile,.11),add(mul(striae,.13),mul(rings,-.56)))
        strength = .014
    elif name=='Porcelain':
        # Polished ivory center. A narrow witness line where the face and
        # gasket meet. Leave the three survey marks bright and unbroken.
        r = radius(add(x,-20.),y)
        dial = ramp(x,12.,14.)
        edge = mul(dial,ramp(r,4.42,5.02))
        line = mul(dial,band(r,4.713,.019,.066))
        freckle = mul(edge,ramp(grain((3.41,3.15,.4)),.58,.697))
        layer('Base Color',edge,(.451,.368,.272))
        layer('Base Color',line,(.221,.175,.124))
        layer('Base Color',freckle,(.09,.072,.056))
        layer('Roughness',dial,ramp(tile,.24,.8,.36,.216))
        relief = add(mul(tile,.097),add(mul(line,-.75),mul(freckle,-.44)))
        strength = .011
    elif name=='Orange':
        # The thumb polishes the raised ribs. The orange compass inlay
        # shares the lacquer, but has a cleaner, softer specular response.
        switch = ramp(x,10.,6.)
        rib = mul(switch,ramp(grain((1.7,.34,6.)),.45,.73))
        layer('Base Color',rib,(1.,.294,.018))
        layer('Roughness',rib,(.185,)*3)
        relief = mul(tile,.141)
    else:
        # Raised elastomer ribs and the lower contact pad use a finer
        # pressed grain than the hard-anodized body.
        pattern = grain((4.9,5.1,5.4))
        block = ramp(z,-5.,-7.)
        layer('Base Color',block,ramp(pattern,.254,.728,.5,1.86),'MULTIPLY')
        layer('Roughness',block,ramp(pattern,.24,.72,.615,.371))
        relief = add(mul(tile,.44),mul(pattern,.63))
        strength = .029
    link(relief,bump.inputs['Height'])
    bump.inputs['Strength'].default_value = .48
    bump.inputs['Distance'].default_value = strength


def palette():
    forge.MAT_DEFS.update({
        'Petrol': ((.133,.347,.394),.57,.23,.5,(.82,.74,.57),3,(1,7,2),(0,0,0),0,.074,'paint'),
        'Marine': ((.118,.237,.256),.48,.26,.52,(.87,.7,.48),3,(2,5,2),(0,0,0),0,.073,'paint'),
        'Porcelain': ((.972,.924,.813),.18,.28,.43,(.79,.71,.62),2,(1,3,2),(0,0,0),0,.039,'paint'),
        'Graphite': ((.177,.206,.207),.71,.24,.48,(.79,.69,.54),3,(2,6,2),(0,0,0),0,.058,'cast'),
        'Rubber': ((.076,.086,.091),.07,.47,.69,(.27,.25,.22),2,(2,5,2),(0,0,0),0,.095,'knurl'),
        'Tread': ((.151,.156,.156),.12,.41,.59,(.44,.39,.32),2,(3,7,2),(0,0,0),0,.092,'grip'),
        'Silver': ((.612,.599,.563),.84,.18,.44,(.92,.83,.72),2,(2,9,1),(0,0,0),0,.034,'metal'),
        'Orange': ((1.,.358,.021),.16,.22,.41,(1.,.84,.56),2,(2,3,2),(.91,.091,.002),.19,.028,'paint'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    for name,span,amount in [('Petrol',16.,.85),('Marine',13.,.66),('Graphite',10.,.49),
                             ('Silver',12.,.43),('Porcelain',17.,.31),('Orange',12.,.22),
                             ('Rubber',9.,.18),('Tread',9.,.22)]:
        finish(mats[name],span=span,enamel=name in ('Porcelain','Orange'),amount=amount)
        instrument_finish(mats[name])
    return mats


def beacon(a):
    # The transform pivot is the UE profile's Z axle. The lowest contact pad
    # is shared by the stowed and free beacon. Never add a second coin.
    def band(z,h,outer,inner,mat,edge=.042,steps=1,n=72):
        a.cyl(20,0,z,h,outer,inner,mat,n=n,axis='Z',bevel=edge,segs=steps)
    band(.38,1.644,5.915,0,'Graphite',.212,3)
    band(.462,1.482,5.955,5.42,'Silver',.122,2)
    band(-.345,.295,5.51,3.8,'Silver',.063)
    band(-.487,.332,4.721,3.855,'Rubber',.084)
    band(-.603,.382,2.629,0,'Graphite',.156,2)
    band(-.824,.242,2.283,0,'Tread',.081)
    band(-.914,.086,1.519,1.29,'Silver',.024)
    band(1.242,.241,5.546,4.978,'Rubber',.071)
    band(1.302,.201,5.339,5.18,'Silver',.039)
    band(1.301,.298,5.01,0,'Porcelain',.107,2)
    for i in range(4):
        t = 90*i
        for z,h,lo,hi,angle,mat,edge in [
                (.517,.86,5.53,5.978,22.,'Graphite',.084),
                (.517,.518,5.741,6.,18.5,'Ion',.061),
                (1.236,.225,5.552,5.802,17.5,'Ion',.039)]:
            a.arc_band(20,0,z,h,lo,hi,t-angle,t+angle,mat,16,edge,'Z')
        # Radial, recessed black fiducials survive the 90 degree index.
        if i:
            a.box(20+4.11*cos(radians(t)),4.11*sin(radians(t)),1.476,1.27,.18,.117,
                  'Graphite',.025,1,(0,0,radians(t)))
        t = radians(t+45.)
        for r,z,depth,mat,n in [(.212,1.23,.091,'Graphite',16),(.128,1.282,.064,'Silver',12)]:
            a.cyl(20+5.568*cos(t),5.568*sin(t),z,depth,r,mat=mat,n=n,axis='Z',bevel=.021)
    # The forward orange compass needle is a raised inlay on the ivory face.
    for scale,lo,hi,mat in [(1.,1.412,1.525,'Graphite'),(.857,1.485,1.716,'Orange')]:
        shape = [(22.32+x*scale,y*scale) for x,y in
                 [(-2.286,-2.279),(2.08,0.),(-2.286,2.279),(-1.177,0.)]]
        a.prism_xz(shape,lo,hi,mat,.047,2,Matrix.Rotation(radians(90),4,'X'))


def handle(b):
    b.box(0,0,-10.17,4.36,3.59,11.994,'Rubber',1.31,5)
    for i in range(7):
        z = -7.593-i*1.188
        b.box(0,0,z,4.355,3.707,1.031,'Tread',.47,4)
    b.box(0,0,-15.835,4.729,4.01,1.156,'Graphite',.399,3)
    b.box(0,0,-16.088,4.824,4.093,.864,'Silver',.33,3)
    b.box(0,0,-16.47,3.38,2.884,.225,'Rubber',.102,2)
    for s in (-1,1):
        screw(b,.9,2.,-16.04,.238,s)
    b.box(0,0,-5.496,5.169,4.213,1.632,'Graphite',.531,4)
    # Recessed finger switch inside a black surround with horizontal ribs.
    b.prism_xz([(1.,-3.5),(1.919,-6.34),(4.751,-6.343),(6.165,-3.843)],
               -1.928,1.928,'Graphite',.299,3)
    b.box(4.844,0,-5.364,1.21,3.98,1.901,'Rubber',.397,3,(0,.199,0))
    b.box(5.352,0,-5.425,.852,3.742,1.685,'Orange',.31,3,(0,.199,0))
    for i in range(5):
        b.box(5.692+.055*i,0,-5.938+.245*i,.174,2.904,.117,'Orange',.046,2,(0,.199,0))


def shell(b):
    # Two tapered housings divided by a dark weather seal. A single wraparound
    # lamp is legible from the rear and both sides without adding a second gauge.
    studio.shell(b,[(-8.37,1.824,-3.016,.139,.595),(-4.01,3.677,-4.197,1.71,1.204),
                    (.137,3.885,-4.633,2.01,1.32),(5.08,3.628,-4.465,1.836,1.35),
                    (8.787,3.085,-4.1,1.41,.92),(11.,2.986,-3.95,-.76,.787)],'Rubber',.135)
    studio.shell(b,[(-8.43,1.977,-3.285,.445,.552),(-4.03,3.836,-4.524,1.939,1.217),
                    (-.167,4.014,-4.88,2.237,1.396)],'Petrol',.205)
    studio.shell(b,[(.198,4.031,-4.965,2.303,1.382),(4.839,3.965,-4.701,2.213,1.234),
                    (8.955,3.282,-4.093,1.783,.93),(11.868,3.031,-3.909,-1.16,.694)],'Petrol',.188)
    # A low thumb pad wraps the underside of the aft taper.
    b.prism_xz([(-8.352,-4.693),(-6.229,-4.613),(-4.304,-4.812),(-2.329,-5.603),(1.077,-5.659),
                (1.274,-4.022),(-8.352,-2.147)],-1.78,1.78,'Graphite',.236,3)
    b.box(-8.368,0,-1.383,.368,3.682,1.326,'Graphite',.178,3)
    b.box(-8.549,0,-1.382,.148,3.657,.45,'Ion',.065,3)
    for s in (-1,1):
        for y,h,thick,mat in [(2.645,1.171,.354,'Graphite'),(2.766,.451,.181,'Ion')]:
            b.box(-6.539,s*y,-1.383,4.336,thick,h,mat,thick*.42,2,(0,0,s*.401))
        b.box(5.053,s*2.391,-5.157,2.243,2.29,2.414,'Graphite',.41,3,(0,.211,0))
        b.box(5.072,s*3.54,-5.201,1.822,.39,1.916,'Orange',.182,3,(0,.211,0))
        for i in range(5):
            b.box(4.964+.058*i,s*3.744,-5.72+.276*i,1.24,.111,.097,'Orange',.039,2)
        # Survey slashes mounted to the side skins, separate from the release.
        def plate(pts,y1,y2,mat,bevel):
            b.prism_xz(pts,s*y1,s*y2,mat,bevel,2)
        plate([(.228,-3.376),(.457,.651),(5.763,.614),(8.826,-2.819),
               (9.213,-3.446),(4.55,-3.852),(2.631,-4.986),(1.563,-4.804)],
              3.217,4.126,'Silver',.146)
        plate([(.39,-3.228),(.63,.491),(5.616,.454),(8.8,-3.27),
               (4.512,-3.684),(2.612,-4.761),(1.712,-4.591)],
              3.897,4.215,'Marine',.105)
        for i in range(3):
            x = 2.37+i*.874
            plate([(x,-.345),(x+.484,-.345),(x+1.356,-2.01),(x+.872,-2.01)],
                   4.176,4.27,'Porcelain',.029)
        for x,z in [(1.115,-.01),(1.022,-2.717),(5.272,-.005),(7.4,-2.898)]:
            screw(b,x,4.195,z,.212,s)
        screw(b,-1.188,3.955,-2.643,.294,s)
    for x in (-2.,1.434):
        b.box(x,0,2.174 if x>0 else 2.037,.15,3.269,.164,'Graphite',.051,2)


def cradle(b):
    # Split cheeks are entirely below the lower pad. Nothing projects into
    # a straight launch path along +X. A narrow air gap isolates the rotor.
    b.box(15.441,0,-3.339,12.313,4.607,1.125,'Marine',.343,3)
    for s in (-1,1):
        b.prism_xz([(7.32,-4.193),(23.405,-4.193),(25.784,-1.988),(25.405,-1.177),
                    (24.64,-1.177),(23.029,-2.681),(12.385,-2.681),(9.105,.746),(7.432,.624)],
                   2.314*s,3.708*s,'Petrol',.193,3)
        b.prism_xz([(10.206,-3.811),(23.481,-3.811),(25.196,-2.075),
                    (24.869,-1.802),(23.121,-3.2),(10.403,-3.2)],
                   3.561*s,3.812*s,'Graphite',.073,2)
        b.prism_xz([(11.269,-3.688),(22.689,-3.688),(22.689,-3.51),(11.269,-3.51)],
                   3.748*s,3.852*s,'Silver',.032)
        screw(b,9.716,3.678,-2.662,.389,s)
        screw(b,23.677,3.813,-3.237,.203,s)
    for z,r,h,mat in [(-2.693,3.28,1.625,'Graphite'),(-1.881,2.934,.37,'Silver'),
                      (-1.445,2.649,.65,'Rubber'),(-1.524,2.163,.682,'Marine')]:
        b.cyl(20.,0.,z,h,r,mat=mat,n=48,axis='Z',bevel=.127,segs=2)
    for r in (1.111,1.658):
        b.cyl(20.,0.,-1.126,.097,r,r-.179,'Silver',n=44,axis='Z',bevel=.029)


def meshes():
    b,a = forge.GeoBuilder(),forge.GeoBuilder()
    shell(b)
    handle(b)
    cradle(b)
    beacon(a)
    mats = palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def spin(deg):
    return Matrix.Translation(PIVOT) @ Matrix.Rotation(radians(-deg),4,'Z') @ Matrix.Translation(-PIVOT)

def player_pose(cam, legacy=False):
    # 16:9, stable, no bob. FViewMotion + FFraming (Wide=1, Tuck=.46).
    pitch,yaw,roll = (0.,-20.,-20.) if legacy else (2.30,-17.24,-16.78)
    inverse = (Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @
               Matrix.Rotation(radians(roll),3,'X')).transposed()
    mount = (-55.,18.6,11.25) if legacy else (-55.,16.318,12.31)
    cam.location = inverse @ Vector(mount)/.96
    fwd = inverse @ Vector((1,0,0))
    up = inverse @ Vector((0,0,1))
    cam.rotation_euler = Matrix((fwd.cross(up),up,-fwd)).transposed().to_euler()
    cam.data.type = 'PERSP'
    cam.data.sensor_fit = 'HORIZONTAL'
    cam.data.sensor_width = 36
    cam.data.lens = 18/tan(radians(37))


def motion(frame):
    # Local study of one unobstructed horizontal release and successful
    # teleport. Integrate Circuit's semi-implicit 120 Hz steps in closed form.
    # World yaw phase at release chosen as zero. No camera kick or net blend.
    steps = min(80,max(0,frame-12))
    flying = 12<=frame<92
    settled = 92<=frame<156
    away = flying or settled
    travel = Vector((1650.,0.,260.-4.*(steps+1)))*(steps/120.) if away else Vector()
    # The hidden mechanism keeps indexing. On return the visible disc is
    # docked at the first detent and eases into the second over .33 seconds.
    age = max(0.,min(1.,(frame-(156 if frame>=156 else 12))/(.33*120)))
    indexed = (90. if frame>=156 else 0.)+90.*age*(2.-age)
    angle = 540.*steps/120. if away else indexed
    level = 2.6+5.4*(1.-age)**2 if frame>=12 else 2.6
    return travel,angle,indexed,level


def save_motion(objs,filename):
    body,disc = objs
    scene = bpy.context.scene
    scene.frame_start,scene.frame_end = 0,216
    scene.render.fps,scene.render.fps_base = 120,1.
    cam = scene.camera
    cam.name = 'Player 74'
    cam.data.clip_end = 250.  # Exclude the distant landing stand from the player view.
    player_pose(cam)
    settled = motion(92)[0]
    def insert(name):
        c = cam.copy()
        c.data = cam.data.copy()
        scene.collection.objects.link(c)
        c.name = name
        return c
    chase = insert('Flight')
    seat = insert('Landing')
    forge.point_camera(seat,settled+Vector((4,19,11)),settled+Vector((20,0,.25)),52)
    close = insert('Compass')
    forge.point_camera(close,(6,16,26),(20,0,.25),61)
    # A local landing light and floor for the deployed view only. No helper
    # geometry enters the meshes or FBXs. Seat per the +2 cm hit and -.5 cm correction.
    floor = settled.z+PIVOT.z-1.50
    bpy.ops.mesh.primitive_plane_add(size=270,location=(settled.x+20,0,floor))
    deck = bpy.context.object
    deck.name = 'Landing surface (study only)'
    deck.data.materials.append(bpy.data.materials['Deck'])
    for light in [ob for ob in scene.objects if ob.type=='LIGHT' and not ob.hide_render]:
        extra = light.copy()
        scene.collection.objects.link(extra)
        extra.location += settled
    for frame,name,view in ((0,'Ready',cam),(12,'Release',None),(19,'Free disc',chase),
                            (92,'Settled',seat),(121,'Empty cradle',cam),
                            (156,'Teleport and dock',None),(168,'Index',close),(196,'Ready again',cam)):
        marker = scene.timeline_markers.new(name,frame=frame)
        if view:
            marker.camera = view
    for light in scene.objects:
        if light.type=='LIGHT' and light.data.type=='SUN':
            light.hide_render = False
            light.data.energy = .92
    level = next(n for n in body.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED').inputs['Emission Strength']
    rows = []
    for f in range(scene.frame_end+1):
        offset,angle,indexed,level.default_value = motion(f)
        # Pivot at the spindle with local Y mirrored to UE. Do not decompose
        # a wrapped yaw here or the disc reverses at 180 degrees.
        disc.location = spin(angle).translation+offset
        disc.rotation_euler = (0,0,radians(-angle))
        for prop in ('location','rotation_euler'):
            disc.keyframe_insert(data_path=prop,frame=f)
        level.keyframe_insert(data_path='default_value',frame=f)
        if 12<=f<=92:
            forge.point_camera(chase,offset+Vector((8,33,23)),offset+PIVOT,48)
            chase.keyframe_insert(data_path='location',frame=f)
        rows.append(dict(frame=f,hub=list(offset+PIVOT),disc_deg=angle,index_deg=indexed,
                         signal=level.default_value,deployed=12<=f<156))
    # Teleport is instantaneous, including when scrubbing between frames.
    action = disc.animation_data.action
    for layer in action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for curve in bag.fcurves:
                    for key in curve.keyframe_points:
                        key.interpolation = 'CONSTANT' if key.co.x==155 else 'LINEAR'
    for f in range(scene.frame_end+1):
        scene.frame_set(f)
        assert ((disc.matrix_world@PIVOT)-Vector(rows[f]['hub'])).length<.00025
        assert abs(level.default_value-rows[f]['signal'])<.0001
        assert body.matrix_world==Matrix.Identity(4)
    scene.frame_set(0)
    scene.camera = cam
    (ROOT/('study' if STUDY else 'review')/'motion.json').write_text(json.dumps(rows,indent=2))
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/filename),compress=True)


def render(objs, folder):
    scene = bpy.context.scene
    scene.world = bpy.data.worlds.new('Beacon studio')
    scene.world.color = (.041,.052,.078)
    scene.cycles.use_denoising = True
    scene.cycles.samples = 9 if STUDY else 16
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
    body,disc = objs
    # The two exported slots are both called Ion. In UE each mesh binds its
    # own MI. Separate their previews after export to show the distinct tint.
    slot = next(s for s in disc.material_slots if s.name=='Ion')
    slot.material = slot.material.copy()
    for obj,tint in ((body,ION),(disc,ACTION_ION)):
        mat = next(s.material for s in obj.material_slots if s.name.partition('.')[0]=='Ion')
        tree = mat.node_tree
        signal = next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
        for k,value in [('Base Color',(*tint,1.)),('Emission Color',(*tint,1.)),
                        ('Metallic',.65),('Roughness',.25),('Emission Strength',2.6)]:
            for edge in list(signal.inputs[k].links):
                tree.links.remove(edge)
            signal.inputs[k].default_value = value
    for key,eye,target,lens,scale in [
            ('pickup',(-29,54,14),(8,0,-6.6),49,None),
            ('side',(9,130,-7.),(9,0,-7.),0,38),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('housing',(-9,24,12),(1.5,0,-1.5),53,None),
            ('dock',(6,21,12),(17,0,-1.1),56,None),
            ('grip',(4,21,-9),(1,0,-10),48,None),
            ('front',(116,0,-7),(0,0,-7),0,38),
            ('rear',(-79,0,-7),(0,0,-7),0,38),
            ('detail',(6,16,26),(20,0,.25),61,None),
            ('quarter',(6,16,26),(20,0,.25),61,None),
            ('underside',(25,-48,-29),(9,0,-5),42,None),
            ('play-quarter',None,None,0,None),
            ('empty',None,None,0,None),
            ('play-sun',None,None,0,None),('play-shade',None,None,0,None),
            ('beacon',(4,19,11),(20,0,.25),52,None)]:
        if '--glove' in sys.argv and key not in ('side','play','pickup','play-quarter','empty'):
            continue
        active = key in ('quarter','play-quarter','beacon')
        disc.matrix_world = spin(90 if active else 0)
        disc.hide_render = key in ('empty','dock')
        body.hide_render = key=='beacon'
        if key=='beacon':
            bpy.ops.mesh.primitive_plane_add(size=210,location=(20.,0.,PIVOT.z-1.5))
            deck = bpy.context.object
            mat = bpy.data.materials.new('Deck')
            mat.diffuse_color = (.061,.072,.084,1.)
            deck.data.materials.append(mat)
        if eye is None:
            player_pose(cam,key=='legacy')
        else:
            forge.point_camera(cam,eye,target,lens,scale)
        if key=='play-shade':
            for light in scene.objects:
                if light.type=='LIGHT':
                    light.data.energy *= .19
        if key=='play-sun':
            scene.world.color = (.40,.55,.81)
            bpy.ops.object.light_add(type='SUN',rotation=(.48,-.34,.18))
            sun = bpy.context.object
            sun.data.energy = 3.5
            sun.data.color = (1.,.86,.68)
        scene.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
        if key=='play-shade':
            for light in scene.objects:
                if light.type=='LIGHT':
                    light.data.energy /= .19
        if key=='play-sun':
            scene.world.color = (.041,.052,.078)
            sun.hide_render = True
        if key=='beacon':
            bpy.data.objects.remove(deck,do_unlink=True)
    body.hide_render = disc.hide_render = False
    disc.matrix_world = spin(0)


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
            assert sorted(mats)==['Chassis_'+NAME]+['Ion']
        report[obj.name] = record
        parts.append((pts,faces))
    body,action = parts
    fixed = BVHTree.FromPolygons(*body,all_triangles=True)
    outer = max(sqrt((p.x-PIVOT.x)**2+p.y**2) for p in action[0])
    bottom = min(p.z for p in action[0])
    assert abs(outer-6.)<.001
    assert abs(max(p.x for p in action[0])-SOCKETS['muzzle'][0])<.001
    # Each stationary triangle is either aft of the disc's rearmost extent
    # or below its base. This also bounds the entire forward launch path.
    def gap(points):
        return max(PIVOT.x-outer-max(p.x for p in points),bottom-max(p.z for p in points))
    clearance = min(gap([body[0][j] for j in tri]) for tri in body[1])
    print('Disc gap',outer,bottom,clearance,flush=True)
    assert clearance>.07,clearance
    for deg in range(0,360,5):
        turn = spin(deg)
        moved = BVHTree.FromPolygons([turn @ p for p in action[0]],action[1],all_triangles=True)
        assert not fixed.overlap(moved), ('Disc obstruction',deg)
    grip = Vector(SOCKETS['grip_r'])
    fingers = []
    for sign in (-1,1):
        ray = Vector((0,sign,0))
        hit = fixed.ray_cast(grip-ray*8,ray,12)[0]
        assert hit and (hit-grip).length<2.5,hit
        fingers.append(list(hit))
    def signal(index):
        me = objs[index].data
        return [parts[index][0][v] for p in me.polygons
                if me.materials[p.material_index].name.partition('.')[0]=='Ion' for v in p.vertices]
    lamp,rim = signal(0),signal(1)
    assert lamp and max(v.x for v in lamp)<-4.
    assert rim and all(5.48<(v.xy-PIVOT.xy).length<6.001 for v in rim)
    return dict(meshes=report,grip=fingers,ion=studio.bounds(lamp),action_ion=studio.bounds(rim),
                pivot=list(PIVOT),radius_cm=outer,ground_offset_cm=PIVOT.z-bottom,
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'TranslocatorBaked.blend'))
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
        (ROOT/'study.json').write_text(json.dumps(source,indent=2))
        render(objs,folder)
        if '--glove' not in sys.argv:
            save_motion(objs,'TranslocatorStudy.blend')
        return
    bpy.ops.object.select_all(action='SELECT')
    forge.unwrap_combined_uv0(objs)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'TranslocatorSource.blend'),compress=True)
    # Reuse the linear-to-sRGB and atlas protection shared with Pulse.
    previous = studio.NAME
    try:
        studio.NAME = NAME
        # Keep a deployed rotor from inheriting cradle AO (and vice versa).
        objs[1].location.x = 120.
        bpy.context.view_layer.update()
        tex = studio.bake(objs)
    finally:
        objs[1].location.x = 0.
        bpy.context.view_layer.update()
        studio.NAME = previous
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'TranslocatorBaked.blend'),compress=True)
    render(objs,folder)
    save_motion(objs,'TranslocatorMotion.blend')
    result = audit()
    rig = dict(id=NAME,**SOCKETS,ion=ION,action_ion=ACTION_ION)
    for key in ('triangles','bounds'):
        rig[key] = {name:entry[key] for name,entry in result['meshes'].items()}
        for name,value in rig[key].items():
            np.testing.assert_allclose(source['meshes'][name][key],value,rtol=0,atol=.0001)
    for lower,upper in rig['bounds'].values():
        lower[1],upper[1] = -upper[1],-lower[1]
    (ROOT/'rig.json').write_text(json.dumps(rig,indent=2,allow_nan=False))


if __name__=='__main__':
    main()
