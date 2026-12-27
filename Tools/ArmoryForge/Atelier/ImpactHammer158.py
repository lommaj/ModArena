"""Build ImpactHammer r01 in background Blender with MA_ATELIER set outside Content.
Options --study (fit/lighting), --review (existing bake), --audit (existing FBX).
"""
import json
import os
from math import radians, tan, sin, cos, tau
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
from Flux158 import configure
from SurfaceDetail158 import finish
from Pulse158 import fastener
from Vortex158 import connected

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'ImpactHammer158'
STUDY = '--study' in sys.argv
ION = (1., .28315, .0185)
GLOW = 'ff9125'
SOCKETS = dict(grip_r=(2,0,-9),grip_l=(18,0,-6.5),muzzle=(42,0,0))
SUPPORT = (19.6,.77,-10.15)  # Blender Y is opposite Unreal Y.
STROKE = 7.8


def worked_surface(material):
    """Relief, finish and abrasion in local cm. Keep marks locked to their part."""
    tree = material.node_tree
    node,link = tree.nodes.new,tree.links.new
    pos = next(n for n in tree.nodes if n.type=='TEX_COORD').outputs['Object']
    bsdf = next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
    bump = next(n for n in tree.nodes if n.type=='BUMP')
    height = bump.inputs['Height']
    grain_height = height.links[0].from_socket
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

    def texture(axis,pits=False):
        scale = node('ShaderNodeVectorMath')
        scale.operation = 'MULTIPLY'
        link(pos,scale.inputs[0])
        scale.inputs[1].default_value = axis
        n = node('ShaderNodeTexVoronoi' if pits else 'ShaderNodeTexNoise')
        link(scale.outputs[0],n.inputs[0])
        n.inputs['Scale'].default_value = 1.
        if not pits:
            n.inputs['Detail'].default_value = 2.
        return n.outputs['Distance' if pits else 'Fac']

    def layer(key,fac,color,blend='MIX'):
        dest = bsdf.inputs[key]
        original = dest.links[0].from_socket if dest.is_linked else (dest.default_value,)*3
        link(forge.make_mix_rgba(tree.nodes,tree.links,fac,original,color,blend),dest)

    def stripe(value,center,width,fade):
        return ramp(op('ABSOLUTE',op('SUBTRACT',value,center)),fade,width)

    def mul(a,b):
        return op('MULTIPLY',a,b)

    def add(a,b):
        return op('ADD',a,b)

    def radius(a,b):
        return op('SQRT',add(mul(a,a),mul(b,b)))

    def strike_marks():
        # Pressed pockets appear in occasional clusters rather than regular rows.
        rough = texture((1.13,1.31,1.62))
        dents = ramp(texture((1.12,1.04,1.06),True),.17,.055)
        return mul(dents,ramp(rough,.46,.61))

    if material.name=='Chrome':
        # Long axial scoring and a narrow oil witness beyond the wiper.
        # Keep the reflective band between the ferrule and the face bright.
        draw = texture((.087,7.4,7.4))
        rotary = texture((9.4,.22,.22))
        polish = stripe(x,31.1,3.8,5.6)
        score = mul(polish,ramp(draw,.641,.72))
        oil = stripe(add(x,mul(draw,.23)),26.61,.052,.46)
        layer('Base Color',polish,ramp(draw,.30,.69,1.13,1.56),'MULTIPLY')
        layer('Base Color',oil,(.205,.121,.072))
        layer('Metallic',polish,(.723,)*3)
        layer('Base Color',score,(.117,.111,.098))
        layer('Roughness',1.,ramp(draw,.268,.74,.123,.258))
        layer('Roughness',score,(.35,)*3)
        layer('Roughness',oil,(.172,)*3)
        relief = add(mul(draw,.136),add(mul(rotary,.033),mul(score,-.53)))
        bump.inputs['Strength'].default_value = .42
        bump.inputs['Distance'].default_value = .023
    elif material.name=='Steel':
        # The striking rim is peened. Its side catches transferred oxide while
        # contact at the lip strips the finish and burnishes exposed edges.
        rim = ramp(x,37.,38.)
        lip = ramp(x,40.85,41.39)
        grain = texture((6.7,.33,.33))
        pits = mul(rim,strike_marks())
        oxide = mul(rim,ramp(texture((1.5,1.8,1.8)),.536,.73))
        layer('Base Color',rim,ramp(grain,.29,.71,.51,1.09),'MULTIPLY')
        layer('Base Color',oxide,(.176,.092,.047))
        layer('Roughness',oxide,(.452,)*3)
        layer('Base Color',lip,(.58,.527,.445))
        layer('Roughness',lip,(.227,)*3)
        layer('Base Color',pits,(.056,.029,.015))
        layer('Roughness',pits,(.64,)*3)
        relief = add(mul(grain,.17),mul(pits,-1.42))
    elif material.name=='Taxi':
        # Paint chips fan out from the screw shoulders and taper off beyond
        # the washer seats. Renewed primer shows under the exposed yellow.
        halo = 0.
        for cx,cz in ((3.44,4.),(19.41,4.),(18.201,.483)):
            dist = radius(op('SUBTRACT',x,cx),op('SUBTRACT',z,cz))
            halo = op('MAXIMUM',halo,ramp(dist,.996,.248))
        halo = mul(halo,ramp(op('ABSOLUTE',y),3.,4.54))
        fleck = texture((2.83,2.4,3.24))
        wear = add(fleck,mul(halo,.33))
        primer = ramp(wear,.716,.789)
        exposed = ramp(wear,.803,.876)
        layer('Base Color',primer,(.131,.071,.044))
        layer('Roughness',primer,(.521,)*3)
        layer('Base Color',exposed,(.532,.435,.294))
        layer('Metallic',exposed,(.86,)*3)
        layer('Roughness',exposed,(.252,)*3)
        relief = mul(primer,-.65)
    elif material.name in ('Bronze','Burnt'):
        # Warmer rubbed ridges on the casting contrast with the recessed web.
        skin = texture((1.64,2.9,6.15))
        outer = ramp(op('ABSOLUTE',y),3.83,4.34)
        ledge = mul(outer,ramp(z,-.76,-1.28))
        rubbed = mul(ledge,ramp(skin,.62,.76))
        dots = mul(ramp(texture((2.6,2.6,2.6),True),.215,.055),ramp(skin,.43,.63))
        layer('Base Color',rubbed,(.235,.113,.073))
        layer('Roughness',rubbed,(.246,)*3)
        layer('Base Color',dots,(.024,.013,.009))
        layer('Roughness',dots,(.626,)*3)
        relief = add(mul(skin,.13),mul(dots,-.79))
        bump.inputs['Distance'].default_value = .024
    elif material.name=='Char':
        # Satin turning on the end bell and backing plate. Leave the black
        # shoulder around the amber eye clean, with a narrow rubbed lip.
        bell = ramp(x,2.,-.5)
        rear = ramp(x,36.,37.)
        track = texture((6.8,.36,.36))
        rubbed = mul(stripe(x,-4.79,.135,.44),ramp(track,.33,.61))
        grain = add(bell,rear)
        layer('Base Color',grain,ramp(track,.29,.74,.82,1.59),'MULTIPLY')
        layer('Roughness',grain,ramp(track,.23,.74,1.24,.69),'MULTIPLY')
        layer('Base Color',rubbed,(.142,.129,.111))
        relief = mul(grain,mul(track,.23))
    elif material.name=='Gold':
        # Heat-darkened copper at the shoulder of the diamond. Leave the
        # high center of the stamped gold edge bright and worn by impact.
        face = ramp(x,41.,41.7)
        island = texture((1.67,1.13,1.17))
        temper = mul(face,ramp(add(x,mul(island,.19)),42.165,41.995))
        dirt = mul(face,ramp(island,.632,.768))
        layer('Base Color',temper,(.57,.194,.037))
        layer('Base Color',dirt,(.195,.085,.033))
        layer('Roughness',dirt,(.466,)*3)
        grain_height = mul(grain_height,.49)
        relief = mul(dirt,-.427)
    elif material.name=='Black':
        # Dark stamping face, shallow impact scars and a compressed outer band.
        # The lightning badge on the body shares this slot and stays clean.
        face = ramp(x,41.,41.7)
        outer = mul(face,ramp(radius(y,z),4.2,6.95))
        pits = mul(face,strike_marks())
        scratches = mul(face,ramp(texture((1.,1.4,9.43)),.674,.75))
        layer('Base Color',face,(.024,.023,.023))
        layer('Metallic',face,(.39,)*3)
        layer('Base Color',outer,(.063,.049,.044))
        layer('Roughness',outer,(.321,)*3)
        layer('Base Color',pits,(.206,.136,.08))
        layer('Base Color',scratches,(.112,.103,.095))
        # At 2K, the generic micrograin aliases into bright flecks on the
        # impact plate. Keep stamp scars and rib edges on a separate scale.
        grain_height = mul(grain_height,.13)
        relief = mul(add(pits,mul(scratches,.44)),-.46)
        bump.inputs['Strength'].default_value = .53
        # Raised grip cheek, the only low flat patch on either side. Create
        # a narrow moulded border with a repeated cut texture within it.
        across = op('SUBTRACT',x,mul(z,.266))
        panel = mul(ramp(z,-4.99,-5.18),ramp(x,6.,4.))
        center = mul(stripe(across,3.32,.832,.91),stripe(z,-8.49,2.92,3.03))
        ribs = op('COSINE',mul(add(z,mul(across,.71)),tau/.414))
        tread = mul(center,ramp(ribs,-.73,.21))
        layer('Base Color',panel,(.024,.027,.033))
        layer('Base Color',mul(panel,tread),(.057,.061,.066))
        layer('Roughness',panel,ramp(tread,.06,.96,.706,.395))
        relief = add(relief,mul(panel,add(mul(center,-.27),mul(tread,.75))))
    else:
        # Fine stipple on the exposed grip ribs. Avoid a wet sheen on rubber.
        grip = mul(ramp(z,-5.,-6.),ramp(x,27.,22.))
        dots = texture((3.64,3.64,3.64),True)
        relief = mul(grip,ramp(dots,.398,.155))
        layer('Base Color',relief,(.042,.046,.051))
        layer('Roughness',relief,(.49,)*3)
        bump.inputs['Distance'].default_value = .041
        bump.inputs['Strength'].default_value = .41
    link(add(grain_height,relief),height)


def palette():
    forge.MAT_DEFS.update({
        'Bronze': ((.473,.288,.192),.69,.21,.37,(.68,.49,.34),2.6,(2,4,2),(0,0,0),0,.055,'metal'),
        'Burnt': ((.307,.18,.146),.66,.19,.42,(.65,.44,.31),2.52,(1,3,2),(0,0,0),0,.051,'cast'),
        'Taxi': ((1.,.726,.079),.24,.19,.38,(.71,.57,.46),2.27,(1,3,2),(0,0,0),0,.042,'paint'),
        'Gold': ((1.,.78,.195),.62,.17,.34,(.77,.62,.49),2.4,(1,3,2),(0,0,0),0,.047,'metal'),
        'Steel': ((.65,.652,.653),.88,.15,.32,(.72,.73,.765),1.5,(1,11,4),(0,0,0),0,.038,'metal'),
        'Chrome': ((.774,.79,.837),.86,.12,.235,(.812,.836,.86),1.32,(1,14,4),(0,0,0),0,.02,'metal'),
        'Char': ((.211,.218,.245),.66,.26,.43,(.48,.45,.46),2.9,(1,7,3),(0,0,0),0,.071,'cast'),
        'Black': ((.077,.071,.087),.14,.46,.58,(.136,.134,.125),5,(1,2,4),(0,0,0),0,.058,'grip'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    finish(mats['Taxi'],enamel=True,span=17.,offset=(.17,.14,.33),amount=.64)
    finish(mats['Bronze'],span=14.,offset=(.71,.23,.44),amount=.54)
    finish(mats['Burnt'],span=19.,offset=(.28,.19,.65),amount=.41)
    finish(mats['Steel'],span=13.,offset=(.22,.74,.56),amount=.46)
    finish(mats['Char'],span=17.,offset=(.19,.27,.34),amount=.36)
    finish(mats['Gold'],span=16.,offset=(.32,.73,.21),amount=.34)
    for name in ('Chrome','Steel','Taxi','Bronze','Burnt','Black','Char','Gold','BlackRubber'):
        worked_surface(mats[name])
    return mats


def striker(a):
    # The impact plate, stamped diamond and rod move as one solid object.
    a.cyl(28.29,0,0,17.98,2.34,0,'Chrome',n=48,bevel=.154,segs=2)
    for x in (27.64,28.12):
        a.cyl(x,0,0,.17,2.365,2.21,'Burnt',n=48,bevel=.037)
    a.cyl(36.58,0,0,1.37,2.73,0,'Char',n=48,bevel=.131,segs=2,r_outer2=3.45)
    a.cyl(36.54,0,0,.416,3.17,2.48,'Steel',n=48,bevel=.076)
    a.cyl(37.31,0,0,1.175,3.42,0,'Burnt',n=48,bevel=.137,segs=2,r_outer2=5.63)
    a.cyl(38.34,0,0,1.77,7.94,0,'Char',n=56,bevel=.39,segs=3,r_outer2=8.55)
    a.cyl(37.69,0,0,.593,6.9,5.93,'Black',n=56,bevel=.12,segs=2)
    # Worn bright rim enclosing a recess, with no through bore.
    a.cyl(39.88,0,0,3.17,8.61,7.47,'Steel',n=56,bevel=.25,segs=3,r_outer2=8.36)
    a.cyl(40.27,0,0,3.02,7.715,0,'BlackRubber',n=56,bevel=.33,segs=3)
    a.cyl(41.732,0,0,.332,7.03,0,'Black',n=56,bevel=.096,segs=2)
    a.cyl(41.861,0,0,.278,3.05,2.033,'Gold',n=4,bevel=.064)
    a.cyl(38.62,0,0,.38,8.64,8.29,'Burnt',n=56,bevel=.066)


def casting(b):
    # Project the front pad's rod back into a genuine open slideway.
    # All interlocking housing walls lie outside the moving envelope.
    b.cyl(16.87,0,0,16.64,3.796,2.55,'Burnt',n=48,bevel=.192,segs=2)
    b.cyl(23.84,0,0,1.86,4.19,3.46,'Bronze',n=48,bevel=.21,segs=3)
    b.cyl(25.046,0,0,.865,3.755,2.51,'Steel',n=48,bevel=.127,segs=2)
    b.cyl(25.69,0,0,.68,3.49,2.54,'Black',n=48,bevel=.12,segs=2)
    b.cyl(25.39,0,0,.265,3.809,3.49,'Gold',n=48,bevel=.06)
    b.box(11.72,0,-3.63,21.985,7.28,1.755,'Burnt',.41,3)
    b.prism_xz([(-2.,2.82),(1.,5.39),(20.77,5.39),(23.35,3.56),
                (22.8,2.78)],-3.35,3.35,'Bronze',.34,3)
    b.box(11.17,0,5.35,17.235,5.996,.65,'Taxi',.27,3)
    b.box(11.17,0,5.645,12.64,2.17,.314,'Char',.135,2)
    for j in range(5):
        b.box(9.05+j*1.086,0,5.818,.497,1.782,.119,'BlackRubber',.052,2)
    # Tapered rear casting and a recessed amber annulus.
    b.cyl(3.83,0,0,9.98,4.56,0,'Char',n=32,bevel=.5,segs=3)
    b.cyl(-2.2,0,0,5.95,2.845,0,'Char',n=32,bevel=.28,segs=3,r_outer2=4.877)
    b.cyl(-4.64,0,0,1.715,2.767,0,'Burnt',n=36,bevel=.26,segs=3)
    b.cyl(-5.51,0,0,.633,2.25,0,'Black',n=40,bevel=.165,segs=2)
    b.cyl(-5.79,0,0,.27,1.687,1.218,'Ion',n=40,bevel=.066,segs=2)
    b.cyl(-5.698,0,0,.336,.983,0,'Char',n=32,bevel=.13,segs=2)
    # A single raised black lightning mark on each broad enamel panel.
    for s in (-1,1):
        b.prism_xz([(-.97,2.45),(1.82,4.94),(21.33,4.94),(23.347,2.44),
                    (23.347,-3.1),(20.156,-4.79),(15.3,-4.79),(13.74,-3.87),
                    (2.9,-3.87),(-.28,-2.88)],2.85*s,4.166*s,'Bronze',.39,3)
        b.prism_xz([(.075,2.15),(2.01,4.995),(20.351,4.995),(22.72,3.65),
                    (19.18,-.585),(14.36,-.585),(12.94,.518),(2.63,.518)],
                   3.67*s,4.537*s,'Char',.26,3)
        b.prism_xz([(.502,2.2),(2.273,4.79),(20.23,4.79),(22.31,3.52),
                    (19.04,-.317),(14.44,-.317),(12.98,.754),(2.74,.754)],
                   4.214*s,4.775*s,'Taxi',.183,3)
        b.prism_xz([(2.34,3.14),(10.75,1.823),(9.73,4.195),(18.87,1.19),
                    (11.99,2.298),(12.96,.821)],4.668*s,4.831*s,'Black',0,1)
        b.prism_xz([(1.547,-2.338),(3.57,-.325),(12.33,-.325),
                    (14.6,-2.2),(21.1,-2.2),(19.32,-3.783),(15.97,-3.783),
                    (13.34,-2.848),(2.189,-2.848)],3.86*s,4.427*s,'Burnt',.193,3)
        for x,z in [(3.31,-1.929),(18.33,-2.91)]:
            fastener(b,x,4.424*s,z,.418)
        for x,z in [(3.44,4.),(19.41,4.),(18.201,.483)]:
            fastener(b,x,4.738*s,z,.275)


def handles(b):
    # Separate fixed grips. The short front post seats the raised support
    # palm. The raked rubber rear grip keeps the full thumb ledge.
    b.cyl(18.,0,-4.877,1.467,3.059,0,'Bronze',n=24,axis='Z',bevel=.24,segs=3,r_outer2=3.465)
    b.cyl(18.,0,-9.559,8.711,1.943,0,'Char',n=20,axis='Z',bevel=.194,segs=2)
    for i in range(5):
        b.cyl(18.,0,-6.167-i*1.51,1.47,2.17,0,'BlackRubber',n=20,axis='Z',bevel=.146,segs=2)
    b.cyl(18.,0,-13.72,.78,2.23,0,'Bronze',n=20,axis='Z',bevel=.183,segs=2)
    b.cyl(18.,0,-14.07,.144,1.58,1.32,'Steel',n=20,axis='Z',bevel=.046)
    b.prism_xz([(-5.08,-2.134),(4.44,-3.132),(6.31,-4.654),(4.812,-5.12),
                (-3.62,-5.12),(-5.08,-3.05)],-3.037,3.037,'Burnt',.321,3)
    b.box(-2.154,0,-5.024,4.518,8.889,.869,'BlackRubber',.245,3)
    b.prism_xz([(1.61,-3.77),(5.94,-3.77),(4.18,-9.66),(2.99,-14.66),
                (-1.25,-14.66),(-.21,-9.)],-1.78,1.78,'Char',.42,3)
    for i in range(5):
        h=-5.87-1.745*i
        b.box(2+(h+9.)*.265,0,h,4.55,4.01,1.86,'BlackRubber',.32,3,(0,.261,0))
    b.box(.63,0,-14.6,4.77,4.12,.9,'Bronze',.213,3,(0,.113,0))
    for s in (-1,1):
        b.prism_xz([(.745,-5.148),(3.37,-5.148),(1.69,-11.86),(-.66,-11.86)],
                   1.533*s,2.024*s,'Black',.187,2)
        b.prism_xz([(.017,-3.389),(6.679,-3.389),(5.261,-5.401),(.018,-5.401)],
                   1.68*s,2.39*s,'Bronze',.243,3)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    casting(b)
    handles(b)
    striker(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def camera_basis(alternate=True):
    # Stable Circuit framing compared to the PT24 position.
    pitch,yaw,roll = (-1.4,-18.,-2.) if alternate else (.2,2.5,-11.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((58.8,-24.4,-13.6)) if alternate else Vector((56.5,-21.2,-11.5))
    inverse=turn.transposed()
    return inverse@(-mount)/.96,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


def pose_camera(camera,alternate=False):
    eye,forward,up=camera_basis(alternate)
    camera.location=eye
    camera.rotation_euler=Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    camera.data.type='PERSP'
    camera.data.sensor_fit='HORIZONTAL'
    camera.data.sensor_width=36
    camera.data.lens=18/tan(radians(37))


def cycle(time):
    """Full-speed mechanism and nominal world LED waveform from FMechanism."""
    age = min(1.,max(0.,time/.36))
    def ease(t):
        u = min(1.,max(0.,t))
        return u*u*(3.-2.*u)
    travel = STROKE*(ease(age/.27)-ease((age-.34)/.66))
    return travel,2.6+5.4*(1.-age)**2 if time>=0. else 2.6


def lamp(body):
    mat = body.data.materials['Ion']
    shader = next(n for n in mat.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    return shader.inputs['Emission Strength']


def save_motion(objs,filename):
    # Preserve neutral unparented FBXs. Only the portable study carries keys.
    # Model the lunge through relative camera travel so the fixed grips stay
    # in collector space. Omit movement bob and any contact FX.
    body,pad = objs
    scene = bpy.context.scene
    scene.frame_start,scene.frame_end = 0,72
    scene.render.fps,scene.render.fps_base = 60,1.
    cam = scene.camera
    pose_camera(cam,True)
    eye,forward,up = camera_basis()
    signal = lamp(body)
    for f,label in ((0,'Ready'),(6,'Primary'),(12,'Compressed'),(28,'Extended'),
                    (35,'Alternate'),(41,'Compressed'),(57,'Extended'),(58,'Ready')):
        scene.timeline_markers.new(label,frame=f)
    data = []
    for f in range(scene.frame_end+1):
        t = (f-(6 if f<35 else 35))/60.
        travel,value = cycle(t)
        lunge = sin(t*tau/.17) if 0.<=t<=.085 else 0.
        cam.location = eye-(forward*5.5+up*.6)*lunge/.96
        cam.keyframe_insert(data_path='location',frame=f)
        pad.location = (-travel,0,0)
        pad.keyframe_insert(data_path='location',frame=f,index=0)
        signal.default_value = value
        signal.keyframe_insert(data_path='default_value',frame=f)
        data.append(dict(frame=f,travel_cm=travel,front_cm=42.-travel,signal=value,lunge_cm=lunge*5.5))
    for f in (0,6,9,12,13,21,28,35,41,42,57,72,0):
        scene.frame_set(f)
        front = pad.matrix_world @ Vector(SOCKETS['muzzle'])
        assert abs(front.x-data[f]['front_cm'])<.0001
        assert abs(signal.default_value-data[f]['signal'])<.0001
        assert body.matrix_world==Matrix.Identity(4)
    assert abs(data[12]['front_cm']-34.2)<.0001 and data[57]['front_cm']==42.
    (ROOT/('study' if STUDY else 'review')/'motion.json').write_text(json.dumps(data,indent=2))
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/filename),compress=True)


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('ImpactHammer studio')
    sc.world.color = (.044,.068,.115)
    sc.cycles.use_denoising = True
    sc.cycles.samples = 9 if STUDY else 16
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
    level = lamp(objs[0])
    for key,eye,target,lens,scale in [
            ('contact',(78,29,12),(35,0,-.5),51,None),
            ('casting',(-5,38,9),(10.4,0,.7),56,None),
            ('rod',(26,30,8),(30,0,.2),53,None),
            ('side',(18,145,-5),(18,0,-5),0,58),
            ('pickup',(-29,69,21),(16,0,-5.8),42,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,49),
            ('rear',(-79,0,-6),(0,0,-3.3),0,49),
            ('opposite',(18,-140,-5),(18,0,-5),0,58),
            ('glance',(-54,29,13),(9,0,-1),40,None),
            ('detail',(3,49,21),(24,0,-1),50,None),
            ('pulse',(3,49,21),(24,0,-1),50,None),
            ('under',(5,46,-42),(14,0,-5.),41,None),
            ('play-pulse',None,None,0,None),('play-return',None,None,0,None),
            ('play-shade',None,None,0,None),('play-sun',None,None,0,None)]:
        time = {'pulse':.1,'play-pulse':.1,'play-return':.25}.get(key,-1.)
        travel,level.default_value = cycle(time)
        objs[1].matrix_world = Matrix.Translation((-travel,0,0))
        if eye is None:
            pose_camera(cam,key!='legacy')
        else:
            forge.point_camera(cam,eye,target,lens,scale)
        if key=='play-shade':
            for lamp_obj in sc.objects:
                if lamp_obj.type=='LIGHT':
                    lamp_obj.data.energy *= .23
        if key=='play-sun':
            for lamp_obj in sc.objects:
                if lamp_obj.type=='LIGHT':
                    lamp_obj.data.energy /= .23
            sc.world.color = (.47,.61,.83)
            bpy.ops.object.light_add(type='SUN')
            sun = bpy.context.object
            sun.rotation_euler = (.46,-.36,.18)
            sun.data.energy = 3.4
            sun.data.color = (1.,.86,.68)
        sc.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
    objs[1].matrix_world = Matrix.Identity(4)
    level.default_value = 2.6
    sc.world.color = (.044,.068,.115)
    sun.hide_render = True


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
    for i in range(157):
        pts=[p-Vector((i*STROKE/156,0,0)) for p in action[0]]
        moving=BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        hits=fixed.overlap(moving)
        if hits:
            bf,af=hits[0]
            raise AssertionError(('Piston collision',i,body[0][body[1][bf][0]],pts[action[1][af][0]]))
        if i%4==0:
            gap=min(gap,min(fixed.find_nearest(v)[-1] for v in pts))
    assert gap>.065, ('piston spacing',gap)
    front = max(v.x for v in action[0])
    lip = [v for v in action[0] if v.x>=front-.01]
    low,high = studio.bounds(lip)
    assert all(abs((low[i]+high[i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    assert max(v.x for v in body[0]) < front-STROKE
    for i in range(32):
        axis = Vector((44,2.39*cos(i*tau/32),2.39*sin(i*tau/32)))
        stop=fixed.ray_cast(axis,Vector((-1,0,0)))[0]
        assert stop and stop.x<11., ('blocked rod recess',stop)
    grips = {}
    for key, point in [('rear',SOCKETS['grip_r']), ('world',SOCKETS['grip_l']), ('local',SUPPORT)]:
        hits = []
        for ray_axis in ((0,1,0),(0,-1,0)):
            direction = Vector(ray_axis)
            hit = fixed.ray_cast(Vector(point)-direction*7,direction,10)[0]
            assert hit is not None, key
            hits.append(list(hit))
            print(key,hit,flush=True)
            seat_x = SOCKETS['grip_r' if key=='rear' else 'grip_l'][0]
            assert 1.90 < Vector((hit.x-seat_x,hit.y)).length < 2.49, (key,hit)
        grips[key] = hits
    eye,forward,up=camera_basis()
    side=forward.cross(up)
    def project(p):
        ray=p-eye
        f=640/tan(radians(37))/ray.dot(forward)
        return [640+ray.dot(side)*f,360-ray.dot(up)*f]
    mesh=objs[0].data
    panes=[body[0][i] for p in mesh.polygons if mesh.materials[p.material_index].name=='Ion'
           for i in p.vertices]
    assert len(panes)>0
    uv=np.asarray([project(p) for p in panes])
    assert uv.max(axis=0)[1]<624, uv.max(axis=0)
    muzzle=project(Vector(SOCKETS['muzzle']))
    print('play',muzzle,'ring',uv.min(axis=0),uv.max(axis=0),'gap',gap,flush=True)
    return dict(meshes=report,stroke_cm=STROKE,samples=157,
                min_sampled_gap_cm=gap,contacts=grips,lip=[low,high],tip720=muzzle,
                ring720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'ImpactHammerBaked.blend'))
        configure()
        render([bpy.data.objects['SM_'+NAME+suffix] for suffix in ('','_Action')],ROOT/'review')
        return
    folder = ROOT/('study' if STUDY else 'review')
    for d in ((folder,) if STUDY else (folder,ROOT/'fbx',ROOT/'textures')):
        d.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    configure()
    objs = make_meshes()
    source = measure(objs)
    if STUDY:
        (ROOT/'study.json').write_text(json.dumps(source,indent=2,allow_nan=False))
        if '--fit' in sys.argv:
            bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ImpactHammerStudy.blend'),compress=True)
        else:
            render(objs,folder)
            save_motion(objs,'ImpactHammerStudy.blend')
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ImpactHammerSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ImpactHammerBaked.blend'),compress=True)
    render(objs,folder)
    save_motion(objs,'ImpactHammerMotion.blend')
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
    print('ImpactHammer complete',flush=True)


if __name__=='__main__':
    main()
