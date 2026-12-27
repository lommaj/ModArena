"""Minigun r01. Centimeter authoring in Blender 5.3 with Y reflected in UE.
Set MA_ATELIER to a private stage, then use -- --study for source views,
-- --audit to import both FBX files or -- --review for baked views.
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
from mathutils.geometry import tessellate_polygon
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import HeroWeapons157 as forge
import Glacier158 as studio
from Flux158 import configure
from SurfaceDetail158 import finish

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Minigun158'
STUDY = '--study' in sys.argv
Z = -1.
PIVOT = Vector((0.,0.,Z))
SOCKETS = dict(grip_r=(2.,0.,-9.5),grip_l=(21.,0.,-7.),muzzle=(62.,0.,Z))
GLOW = 'ff9c36'
ION = (1.,.33245,.03689)


def service_marks(material):
    """Local coordinates keep wear registered to the turning steel, in cm."""
    tree = material.node_tree
    node,link = tree.nodes.new,tree.links.new
    pos = next(n for n in tree.nodes if n.type=='TEX_COORD').outputs['Object']
    bsdf = next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
    height = next(n for n in tree.nodes if n.type=='BUMP').inputs['Height']
    xyz = node('ShaderNodeSeparateXYZ')
    link(pos,xyz.inputs[0])
    x,y,z = xyz.outputs

    def op(kind,a,b=None):
        n = node('ShaderNodeMath')
        n.operation = kind
        for i,v in enumerate((a,b)):
            if isinstance(v,float):
                n.inputs[i].default_value = v
            elif v is not None:
                link(v,n.inputs[i])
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

    def band(value,center,start,end):
        return ramp(op('ABSOLUTE',op('SUBTRACT',value,center)),end,start)

    if material.name=='Steel':
        # The six tubes have a bright honed midsection between clamp stations.
        # Heat leaves a narrow straw transition behind the blue oxide, with
        # slight differences around each tube. Leave the stationary screws cool.
        barrel = op('MULTIPLY',ramp(x,34.,35.),ramp(z,-7.,-6.))
        draw = grain((.29,5.2,5.2))
        flow = op('ADD',x,ramp(grain((.54,.51,.51)),.28,.72,-.42,.42))
        straw = op('MAXIMUM',band(flow,50.94,.32,1.48),band(flow,41.55,.12,1.12))
        blue = op('MAXIMUM',band(flow,53.36,1.56,2.54),band(flow,39.6,.78,1.87))
        hot = op('MAXIMUM',blue,ramp(flow,56.7,59.56))
        layer('Base Color',barrel,ramp(draw,.28,.72,.88,1.73),'MULTIPLY')
        layer('Roughness',barrel,ramp(draw,.30,.70,1.19,.84),'MULTIPLY')
        layer('Base Color',op('MULTIPLY',barrel,straw),(1.33,.81,.48),'MULTIPLY')
        oxide = op('MULTIPLY',barrel,hot)
        layer('Base Color',oxide,(.34,.515,.91),'MULTIPLY')
        layer('Roughness',oxide,(.377,)*3)
        relief = op('MULTIPLY',draw,.28)
        height.node.inputs['Distance'].default_value = .026
    elif material.name=='Gold':
        # Local wear at the lower corner and the slanted rims of the three
        # openings. The vent throats retain a darker, less reflective primer.
        slide = op('ADD',x,op('MULTIPLY',z,.683))
        vents = op('MAXIMUM',band(slide,20.68,.31,.72),
                  op('MAXIMUM',band(slide,23.346,.31,.72),band(slide,25.35,.31,.72)))
        edge = op('MAXIMUM',ramp(z,-6.9,-8.45),op('MULTIPLY',vents,ramp(z,-.85,-1.6)))
        mask = op('ADD',grain((1.74,2.81,2.06)),op('MULTIPLY',edge,.114))
        primer,chip = ramp(mask,.641,.698),ramp(mask,.731,.771)
        throat = op('MULTIPLY',ramp(z,.4,-.5),ramp(op('ABSOLUTE',y),7.4,6.61))
        layer('Base Color',primer,(.205,.093,.03))
        layer('Base Color',chip,(.324,.313,.264))
        layer('Metallic',chip,(.87,)*3)
        layer('Roughness',chip,(.259,)*3)
        layer('Base Color',throat,(.21,.15,.116),'MULTIPLY')
        layer('Roughness',throat,(.568,)*3)
        relief = op('MULTIPLY',primer,-.41)
    elif material.name=='Graphite':
        # The exposed outer cheek of the open brace is rubbed along X. The
        # undercarriage uses the same stock, with grit along the lower edge.
        drawn = grain((.29,4.9,5.9))
        brace = op('MAXIMUM',ramp(y,6.73,7.12),ramp(x,9.8,8.5))
        rail = op('MULTIPLY',ramp(z,-6.7,-8.),ramp(x,16.,18.))
        touch = op('MAXIMUM',brace,rail)
        layer('Base Color',touch,ramp(drawn,.27,.73,1.11,3.39),'MULTIPLY')
        layer('Roughness',touch,ramp(drawn,.31,.69,1.24,.73),'MULTIPLY')
        relief = op('MULTIPLY',touch,op('MULTIPLY',drawn,.44))
    elif material.name=='Tread':
        # Molded dots wrap the grip. Fade before the heel, trigger and
        # independent ribbed pads. No fabric or hand geometry is attached.
        center = op('ADD',1.74,op('MULTIPLY',op('ADD',z,11.),.15))
        u = op('ARCTAN2',op('MULTIPLY',y,1.4),op('SUBTRACT',x,center))
        dots = ramp(op('ADD',op('COSINE',op('MULTIPLY',u,32.)),
                       op('COSINE',op('MULTIPLY',z,tau/.447))),.12,1.34)
        grip = op('MULTIPLY',ramp(x,9.,7.),
                  op('MULTIPLY',ramp(z,-8.9,-9.7),ramp(z,-16.06,-15.16)))
        relief = op('MULTIPLY',grip,dots)
        layer('Base Color',relief,(.043,.047,.052))
        layer('Roughness',relief,(.436,)*3)
        height.node.inputs['Strength'].default_value = .35
        height.node.inputs['Distance'].default_value = .032
    else:
        # Black enamel over steel. Scuff the shoulders of the motor and the
        # outside of both black barrel clamps. Keep the middle of each dark.
        shoulder = op('MAXIMUM',band(x,11.98,.36,.98),band(x,22.44,.18,.87))
        ring = op('MINIMUM',op('ABSOLUTE',op('SUBTRACT',x,38.755)),
                            op('ABSOLUTE',op('SUBTRACT',x,53.882)))
        rubbed = op('MAXIMUM',shoulder,band(ring,1.22,.12,.54))
        # Keep the broad black cylindrical enamel from reading as cast rust.
        # Its 48 shallow facets otherwise trigger the generic pointiness mask.
        point = next(n for n in tree.nodes if n.type=='NEW_GEOMETRY').outputs['Pointiness']
        edge = next(l.to_node for l in point.links if l.to_node.type=='MATH')
        edge.inputs[1].default_value = .574
        loss = ramp(op('ADD',grain((2.5,2.2,2.2)),op('MULTIPLY',rubbed,.154)),.742,.799)
        layer('Base Color',loss,(.204,.184,.151))
        layer('Metallic',loss,(.84,)*3)
        layer('Roughness',loss,(.239,)*3)
        relief = op('MULTIPLY',loss,-.37)
    link(op('ADD',height.links[0].from_socket,relief),height)


def palette():
    forge.MAT_DEFS.update({
        'Dark': ((.154,.164,.196),.45,.224,.409,(.558,.538,.512),2,(1,6,1),(0,0,0),0,.051,'paint'),
        'Steel': ((.482,.501,.528),.88,.212,.37,(.88,.86,.793),2,(1,13,3),(0,0,0),0,.056,'metal'),
        'Gold': ((.958,.663,.167),.27,.32,.49,(.981,.836,.563),2,(2,6,2),(0,0,0),0,.069,'paint'),
        'Bronze': ((.638,.357,.089),.64,.341,.41,(.97,.792,.427),3,(2,6,2),(0,0,0),0,.067,'cast'),
        'Enamel': ((.998,.935,.826),.13,.28,.42,(.99,.97,.93),1,(1,1,1),(.98,.682,.382),.21,.019,'paint'),
        'Graphite': ((.271,.279,.301),.74,.235,.445,(.725,.715,.689),2,(1,4,3),(0,0,0),0,.064,'cast'),
        'Rubber': ((.074,.081,.092),.085,.48,.65,(.252,.259,.271),2,(2,5,2),(0,0,0),0,.091,'knurl'),
        'Tread': ((.143,.155,.163),.17,.412,.61,(.39,.42,.428),2,(2,6,3),(0,0,0),0,.085,'grip'),
        'Silver': ((.717,.735,.737),.807,.213,.43,(.96,.89,.735),2,(2,8,1),(0,0,0),0,.034,'metal'),
        'Tally': ((1.,.638,.129),.27,.22,.41,(1.,.84,.57),2,(1,1,1),(1.,.315,.021),1.745,.014,'glass'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    finish(mats['Dark'],span=13.,offset=(.76,.23,.63),amount=.49)
    finish(mats['Gold'],enamel=True,span=15.,offset=(.28,.56,.37),amount=.82)
    finish(mats['Steel'],span=11.,offset=(.57,.26,.32),amount=.36)
    finish(mats['Graphite'],span=15.,offset=(.45,.67,.31),amount=.74)
    finish(mats['Silver'],span=8.,amount=.35)
    finish(mats['Bronze'],span=11.,amount=.57)
    finish(mats['Tread'],span=6.,amount=.126)
    for key in ('Steel','Gold','Graphite','Dark','Tread'):
        service_marks(mats[key])
    return mats


def rotor(a):
    # Every muzzle stays on the original 62 cm tip plane. One asymmetric
    # witness and copper stripes provide a phase reference through the coast.
    for k in range(6):
        t = tau*k/6.+tau/4.
        y,z = 3.587*cos(t),Z+3.587*sin(t)
        a.cyl(48.122,y,z,27.756,1.464,1.015,'Steel',n=20,bevel=.079)
        a.cyl(60.411,y,z,2.426,1.498,1.276,'Dark',n=20,bevel=.079)
        a.cyl(61.628,y,z,.744,1.587,1.092,'Silver',n=20,bevel=.07)
        a.cyl(59.855,y,z,4.12,1.164,.959,'Rubber',n=16,bevel=.059)
        a.cyl(57.964,y,z,.357,1.087,mat='Rubber',n=16,bevel=.058)
    a.cyl(45.266,0,Z,21.796,2.127,mat='Graphite',n=32,bevel=.161,segs=2)
    a.cyl(56.446,0,Z,1.227,1.636,mat='Dark',n=24,bevel=.217,segs=3)
    for x in (38.755,53.882):
        a.cyl(x,0,Z,3.173,5.765,4.981,'Dark',n=40,bevel=.196,segs=2)
        for sign in (-1,1):
            a.cyl(x+1.455*sign,0,Z,.437,5.819,5.212,'Graphite',n=40,bevel=.074)
        for k in range(6):
            t = tau*k/6.
            a.cyl(x,5.723*cos(t),Z+5.723*sin(t),.235,.189,mat='Graphite',axis='Y',
                  n=12,bevel=.039,rot=(t,0,0))
    for x in (53.593,54.225):
        a.arc_band(x,0,Z,.391,5.655,5.813,21.,52.,'Enamel',9,.047)
    a.cyl(35.442,0,Z,2.254,5.413,mat='Graphite',n=48,bevel=.149,segs=2)
    for i in range(20):
        t = 18*i
        a.arc_band(35.33,0,Z,1.278,5.121,5.479,t-5.5,t+5.5,'Tally',4,.044)


def plate(b, loops, y0, y1, material, chamfer):
    # All the perforations are open on both faces, including the rear brace.
    bm = bmesh.new()
    faces = tessellate_polygon([[Vector((x,z,0)) for x,z in loop] for loop in loops])
    layers = []
    for y in (y0,y1):
        verts = [bm.verts.new((x,y,z)) for loop in loops for x,z in loop]
        for tri in faces:
            bm.faces.new([verts[i] for i in tri])
        layers.append(verts)
    base = 0
    for loop in loops:
        for i in range(len(loop)):
            j,k = base+i,base+(i+1)%len(loop)
            bm.faces.new((layers[0][j],layers[0][k],layers[1][k],layers[1][j]))
        base += len(loop)
    b.add_bm(bm,material,chamfer,1)


def screw(b,x,y,z,r,s):
    b.cyl(x,y*s,z,.174,r,mat='Steel',n=12,axis='Y',bevel=.032)
    b.cyl(x,(y+.086)*s,z,.042,r*.536,mat='Rubber',n=6,axis='Y',bevel=0)


def id_plate(b,s):
    # Short stencil inlays, mirrored in location but readable on either side.
    alphabet = dict(S=['111','100','111','001','111'],
                    C=['111','100','100','100','111'],
                    _=['000','000','111','000','000'],
                    two=['111','001','111','100','111'],
                    seven=['111','001','001','010','010'],
                    X=['101','101','010','101','101'])
    b.box(16.94,s*6.546,Z,11.925,.448,3.625,'Dark',.21)
    for i,ch in enumerate(alphabet.values()):
        for j,row in enumerate(ch):
            n = row.find('1')
            if n<0:
                continue
            for center,width in ([(1,3)] if row=='111' else [(i,1) for i,c in enumerate(row) if c=='1']):
                x = 16.994+s*(2.445-.873*i-center*.224-.028*j)
                b.box(x,s*6.772,Z+.361-j*.279,width*.226,.081,.283,'Enamel',0)
    for i in range(3):
        b.box(16.994-s*(3.246+.663*i),s*6.772,Z-.157,.428,.105,1.519,
              'Enamel',.017,1,(0,-.448*s,0))
    # Lift the warning clear of the armoured cheek, above the first letter.
    x = 16.994+s*2.476
    b.prism_xz([(x-.61,-.314),(x+.61,-.314),(x,.724)],6.743*s,6.814*s,'Gold',.015,1)
    b.box(x,6.818*s,.218,.146,.05,.343,'Rubber',0)
    b.box(x,6.818*s,-.112,.146,.05,.136,'Rubber',0)


def motor(b):
    for x,w,r,m,n,edge in [
            (17.12,13.837,6.607,'Dark',48,.576),(23.328,1.402,6.675,'Graphite',48,.184),
            (28.519,10.86,5.231,'Dark',48,.175),(25.322,1.27,5.691,'Bronze',48,.136),
            (29.14,1.633,5.665,'Graphite',48,.172),(31.626,.776,5.953,'Steel',48,.138),
            (33.182,1.902,6.378,'Graphite',48,.241),(32.954,.388,6.398,'Dark',48,.069),
            (10.973,1.572,6.856,'Graphite',48,.257),(9.845,1.556,6.342,'Dark',48,.318),
            (9.322,1.284,4.746,'Rubber',48,.23)]:
        b.cyl(x,0,Z,w,r,mat=m,n=n,bevel=edge,segs=1)
    for i in range(24):
        angle = 360*i/24
        t = radians(angle)
        b.arc_band(9.257,0,Z,.767,4.855,5.944,angle-5.021,angle+5.021,'Bronze',3,.075)
        b.arc_band(9.019,0,Z,.486,4.992,5.826,angle-3.911,angle+3.911,'Ion',3,.062)
        b.box(8.722,2.792*cos(t),Z+2.792*sin(t),.543,3.337,.286,
              'Graphite',.08,1,(t+.21,0,0))
    b.cyl(8.589,0,Z,.564,4.697,4.345,'Steel',n=48,bevel=.098)
    b.cyl(8.276,0,Z,.894,1.431,mat='Dark',n=36,bevel=.235,segs=2)
    b.cyl(7.886,0,Z,.303,.836,mat='Graphite',n=18,bevel=.067)
    b.cyl(7.725,0,Z,.268,.501,mat='Rubber',n=6,bevel=.057)
    b.prism_xz([(11.571,5.297),(13.926,7.218),(28.613,6.683),
                (31.914,5.214),(31.468,3.762),(10.842,3.379)],-2.314,2.314,'Graphite',.308)
    b.prism_xz([(24.794,5.773),(25.724,7.361),(31.021,7.049),
                (31.586,5.218)],-2.759,2.759,'Gold',.188)
    b.prism_xz([(27.682,-9.886),(28.971,-7.204),(44.418,-7.221),
                (47.329,-9.814)],-2.864,2.864,'Graphite',.278)
    b.prism_xz([(31.341,-9.693),(32.276,-7.459),(44.21,-7.468),(46.055,-9.616)],
               -3.103,3.103,'Dark',.183)
    for s in (-1,1):
        screw(b,43.835,3.103,-8.524,.402,s)
        screw(b,33.418,3.103,-8.524,.402,s)
        b.box(38.704,3.091*s,-8.571,7.688,.231,.749,'Graphite',.091)
    b.box(18.453,0,6.878,8.43,3.469,.97,'Rubber',.319)
    for s in (-1,1):
        id_plate(b,s)
        b.cyl(27.049,s*5.242,1.831,4.358,1.285,mat='Steel',n=24,bevel=.164,segs=2)
        for x in (25.42,28.493):
            b.cyl(x,s*5.242,1.831,.721,1.464,mat='Dark',n=24,bevel=.119)
        for x in (26.723,27.364):
            b.cyl(x,s*5.242,1.831,.263,1.376,mat='Bronze',n=24,bevel=.046)
        face = [(18.33,-4.171),(23.036,-8.573),(28.776,-8.573),(31.436,-6.217),
                (33.953,-6.217),(33.953,-4.698),(30.991,-.643),(27.043,-.642),
                (26.322,.223),(21.169,.224)]
        loops = [face]
        for i in range(3):
            x = 21.764+i*2.666
            z = -1.489-(.971 if i==2 else 0)
            loops.append([(x-.32,z-.381),(x+3.119,-7.034 if i<2 else -5.772),
                          (x+3.714,-7.038 if i<2 else -5.787),(x+3.714,-6.38 if i<2 else -5.188),
                          (x+.557,z+.067),(x+.063,z+.063)])
        # The main outline is counterclockwise in XZ, the holes clockwise.
        plate(b,[face]+[list(reversed(l)) for l in loops[1:]],s*5.369,s*7.427,'Gold',.132)
        b.prism_xz(face,4.244*s,5.641*s,'Rubber',.174)
        for x,z in [(19.43,-4.181),(21.687,-.541),(25.719,-.585),
                    (30.663,-1.417),(33.141,-5.329),(26.106,-7.911)]:
            screw(b,x,7.429,z,.329,s)
        b.prism_xz([(10.367,-6.623),(11.417,-4.623),(17.779,-4.619),
                    (23.631,-9.153),(32.301,-9.161),(32.236,-10.746),(22.452,-10.739),
                    (17.41,-6.855)],s*2.274,s*6.461,'Graphite',.247)
        b.box(15.325,6.433*s,-5.681,4.718,.379,1.238,'Steel',.16)
        b.box(13.376,5.147*s,-8.076,5.787,2.303,2.748,'Dark',.465,3)
        b.box(14.21,6.269*s,-8.196,3.211,.487,1.414,'Rubber',.211)
        for i in range(4):
            b.box(13.247+i*.646,6.526*s,-8.19,.417,.216,.653,'Tally',.072)


def brace(b):
    # The open arch sits on the far side of the turbine. A lateral return
    # behind the wrist joins the original lower rail outside the right cuff.
    plate(b,[
        [(-12.369,-14.737),(-10.23,-17.846),(9.568,-17.846),(12.211,-14.21),
         (12.222,-8.168),(10.329,-8.152),(9.378,-14.27),(8.051,-16.076),
         (-9.178,-16.066),(-10.46,-14.304),(-10.801,-8.239),(-12.982,-8.239)]],
        6.991,8.446,'Graphite',.191)
    for x,z in [(-9.712,-16.928),(-11.821,-9.216),(10.382,-14.857)]:
        screw(b,x,8.458,z,.347,1)
    plate(b,[
        [(-13.428,-3.846),(-11.029,-3.846),(-8.721,-2.152),(2.054,-.484),
         (4.987,1.168),(9.117,4.773),(12.537,5.227),(12.548,7.279),
         (10.229,7.283),(-9.043,.512),(-13.428,-3.346)],
        [(3.45,3.593),(7.652,5.037),(3.73,1.636)],
        [(-8.173,-.754),(1.973,.762),(2.863,2.106)]],
        -3.373,-1.918,'Graphite',.164)
    for x,z in [(-11.789,-3.036),(10.123,5.919),(2.687,3.151),(-8.936,-.835)]:
        screw(b,x,-1.906,z,.347,1)
    # A chamfered diagonal in YZ connects the two constant-section rails.
    begin = len(b.v)
    plate(b,[[(-3.337,-3.346),(-1.952,-3.346),(-1.531,-3.915),(7.514,-6.463),
              (8.41,-7.754),(8.41,-8.827),(7.026,-8.827),(6.419,-8.059),
              (-2.642,-5.417),(-3.337,-4.51)]],11.056,13.002,'Graphite',.153)
    for i in range(begin,len(b.v)):
        y,x,z = b.v[i]
        b.v[i] = (-x,y,z)
    b.box(11.962,.191,5.43,2.667,6.266,3.485,'Graphite',.35)
    b.box(11.449,3.668,-9.096,3.431,9.171,3.279,'Graphite',.526)
    b.prism_xz([(-6.898,-4.471),(-6.206,-6.324),(1.455,-5.923),(1.387,-4.947),
                (-5.006,-3.812)],-2.137,3.871,'Dark',.261)
    b.prism_xz([(-6.317,-4.573),(-3.169,-4.856),(-4.319,-.674),(-6.694,-.875)],
               1.593,3.515,'Graphite',.255)
    b.box(-5.521,.216,-.834,2.513,6.17,1.135,'Graphite',.242)
    b.box(.541,3.354,-17.379,4.806,9.386,1.651,'Graphite',.346)
    b.prism_xz([(-1.917,-6.643),(-.593,-7.894),(6.334,-7.878),
                (12.119,-8.844),(13.388,-6.416),(6.492,-5.238),(-1.57,-5.235)],
               -2.497,2.497,'Graphite',.287)
    for s in (-1,1):
        b.box(2.292,s*2.49,-6.414,5.973,.633,1.524,'Dark',.265)
        for i in range(7):
            b.box(.329+i*.642,s*2.787,-6.387,.429,.247,.68,'Tally',.076)


def grip(b):
    offset = len(b.v)
    # Short, palm-filling squeeze handle with a flared heel.
    def band(z, cx, w, h):
        return [(cx+w*cos(tau*i/24), h*sin(tau*i/24), z) for i in range(24)]
    bm = bmesh.new()
    profiles = [(-6.25,-2.34,4.66,2.75),(-7.11,-2.58,4.21,2.39),
                (-7.64,-2.82,3.38,2.09),(-8.46,-3.,2.96,1.91),(-9.35,-3.17,2.72,1.87),
                (-10.62,-3.33,2.53,1.79),(-13.46,-3.82,2.54,1.82),(-15.22,-4.08,2.67,1.92),
                (-15.54,-4.15,2.75,1.97),(-15.98,-4.24,2.61,1.85)]
    rings = [[bm.verts.new(p) for p in band(*spec)] for spec in profiles]
    for i,j in zip(rings,rings[1:]):
        for k in range(len(i)):
            bm.faces.new([i[k-1],i[k],j[k],j[k-1]])
    bm.faces.new(rings[0])
    bm.faces.new(rings[-1])
    b.add_bm(bm,'Tread',.114,2)
    for i in range(4):
        b.box(-1.3-i*.26,0,-9.24-1.44*i,1.16,2.72,1.23,'Rubber',.34,3,(0,.15,0))
    b.box(-4.19,0,-15.92,4.31,3.03,.57,'Graphite',.228,3)
    for i in range(offset,len(b.v)):
        b.v[i] = tuple(Vector(b.v[i])+Vector((5.,0.,-1.)))


def pad(b):
    # Fixed at the world contact and extended back underneath the moving
    # assembly. Every part spanning a collar station stays below its OD.
    b.prism_xz([(15.637,-6.088),(17.053,-10.879),(30.744,-11.042),(30.589,-5.446),
                (28.831,-4.749),(17.41,-4.686)],-3.011,3.011,'Graphite',.402,3)
    b.prism_xz([(16.274,-9.884),(17.014,-13.084),(43.511,-13.082),(47.417,-10.259),
                (47.103,-9.614),(17.418,-9.582)],-3.365,3.365,'Rubber',.244,4)
    b.prism_xz([(16.234,-9.478),(16.949,-10.625),(45.816,-10.694),(47.742,-9.828),
                (47.233,-9.462)],-3.543,3.543,'Graphite',.244,3)
    for s in (-1,1):
        for i in range(13):
            b.box(21.461+1.813*i,s*3.348,-11.773,.941,.274,2.344,'Tread',.121,1,(0,-.432,0))
        screw(b,18.49,3.347,-11.495,.287,s)


def meshes():
    b,a = forge.GeoBuilder(),forge.GeoBuilder()
    motor(b)
    brace(b)
    pad(b)
    grip(b)
    rotor(a)
    mats = palette()
    return [g.to_object('SM_'+NAME+s,mats) for g,s in zip((b,a),('','_Action'))]


def spin(deg):
    return Matrix.Translation(PIVOT) @ Matrix.Rotation(radians(deg),4,'X') @ Matrix.Translation(-PIVOT)


def pose(frame):
    """Two stock full-motion bursts. Integrate FDrum::Step across each ramp."""
    t = frame/60.
    angle = speed = recovery = 0.
    for start,period,count in ((.1,.085,6),(1.1,.055,10)):
        if t < start:
            break
        elapsed = t-start
        goal = min(520.,max(240.,25./period))
        powered = min(elapsed,(count+1)*period+.05)
        up = min(powered,goal/2850.)
        peak = up*2850.
        down = min(elapsed-powered,peak/1600.)
        speed = peak-down*1600.
        angle += peak*(powered-.5*up)+.5*(peak+speed)*down
        last = min(count-1,int(elapsed/period+1.e-8))
        recovery = max(0.,1.-(elapsed-last*period)/period)
    # Signal amplitude on the local view. Reflect the UE +X turn into Blender.
    return -angle,.16+3.4*max(speed/520.,recovery)


def lamp(body):
    shader = next(n for n in body.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    return shader.inputs['Emission Strength']


def save_motion(objs,filename):
    body,rotor = objs
    scene = bpy.context.scene
    scene.frame_start,scene.frame_end,scene.render.fps = 0,132,60
    scene.render.filepath = '//motion/minigun-'
    axle = bpy.data.objects.new('Minigun spindle',None)
    scene.collection.objects.link(axle)
    axle.location = PIVOT
    rotor.parent = axle
    rotor.location = -PIVOT
    rotor.rotation_euler = (0.,0.,0.)
    amber = lamp(body)
    for frame,text in ((6,'Primary'),(45,'Primary coast'),(56,'Stopped'),
                       (66,'Overdrive'),(106,'Overdrive coast'),(123,'Stopped')):
        scene.timeline_markers.new(text,frame=frame)
    for frame in range(scene.frame_end+1):
        deg,value = pose(frame)
        axle.rotation_euler.x = radians(deg)
        axle.keyframe_insert(data_path='rotation_euler',index=0,frame=frame)
        amber.default_value = value
        amber.keyframe_insert(data_path='default_value',frame=frame)
    for frame in (6,26,47,56,66,93,111,132,0):
        scene.frame_set(frame)
        assert (rotor.matrix_world @ PIVOT-PIVOT).length < .0001
        assert abs(amber.default_value-pose(frame)[1]) < .0001
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/filename),compress=True)


def render(objs, folder):
    scene = bpy.context.scene
    scene.world = bpy.data.worlds.new('Minigun studio')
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
            ('pickup',(-52,79,28),(20,0,-4.),41,None),
            ('side',(24,130,-5.8),(24,0,-5.8),0,82),
            ('held',None,None,0,None),
            ('barrels',(73,36,10),(48,0,-1.),44,None),
            ('coast',(73,36,10),(48,0,-1.),44,None),
            ('front',(116,0,-5.8),(0,0,-5.8),0,51),
            ('rear',(-79,0,-5.8),(0,0,-5.8),0,51),
            ('detail',(51,38,9),(26,0,-2.),41,None),
            ('quarter',(51,38,9),(26,0,-2.),41,None),
            ('underside',(51,-79,-38),(23,0,-6),37,None),
            ('play-quarter',None,None,0,None),
            ('play-coast',None,None,0,None),
            ('play',None,None,0,None)]:
        angle,strength = pose({'coast':109,'quarter':24,'play-quarter':93,'play-coast':109}.get(key,0))
        rotor.matrix_world = spin(angle)
        lamp(body).default_value = strength if eye is None else 2.6+5.4*((strength-.16)/3.4)
        if eye is None:
            # Keep the original studio angle for comparison. Use the current
            # stable 16:9 game mount for the three player-scale checks.
            legacy = key=='held'
            pitch,yaw,roll = -5.25,-21.,-14. if legacy else -7.
            inverse = (Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @
                       Matrix.Rotation(radians(roll),3,'X')).transposed()
            cam.location = inverse @ Vector((-56.,23.9,11.6) if legacy else (-56.,21.7,13.25))/.98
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
            assert sorted(mats)==['Chassis_'+NAME]+([] if obj.name.endswith('_Action') else ['Ion'])
        report[obj.name] = record
        parts.append((pts,faces))
    body,action = parts
    fixed = BVHTree.FromPolygons(*body,all_triangles=True)

    def radius(p):
        return sqrt(p.y**2+(p.z-Z)**2)
    outer = max(map(radius,action[0]))

    lo = min(p.x for p in action[0])
    hi = max(p.x for p in action[0])
    assert max(p.x for p in body[0])<hi and abs(hi-SOCKETS['muzzle'][0])<.001
    # Conservative swept cylinder includes all bands and their fasteners.
    def gap(pts):
        return max(lo-max(p.x for p in pts),min(p.x for p in pts)-hi,
                   Z-outer-max(p.z for p in pts))
    clearance = min(gap([body[0][j] for j in tri]) for tri in body[1])
    print('Rotor clearance',lo,hi,outer,clearance,flush=True)
    assert clearance>.048,clearance
    for deg in range(0,360,5):
        turn = spin(deg)
        moved = BVHTree.FromPolygons([turn @ p for p in action[0]],action[1],all_triangles=True)
        assert not fixed.overlap(moved), ('Rotor obstruction',deg)
    contacts = {}
    for key in ('grip_r','grip_l'):
        grip = Vector(SOCKETS[key])
        contacts[key] = []
        for sign in (-1,1):
            ray = Vector((0,sign,0))
            hit = fixed.ray_cast(grip-ray*4.95,ray,12)[0]
            assert hit and (hit-grip).length<(2.5 if key=='grip_r' else 4.8),hit
            contacts[key].append(list(hit))
    me = objs[0].data
    faces = {}
    if exported:
        verts = [body[0][v] for p in me.polygons if me.materials[p.material_index].name=='Ion' for v in p.vertices]
        assert verts and all(v.x<10. and 4.8<radius(v)<6. for v in verts)
        faces['Ion'] = studio.bounds(verts)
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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'MinigunBaked.blend'))
        configure()
        render([bpy.data.objects['SM_'+NAME+s] for s in ('','_Action')],ROOT/'review')
        return
    folder = ROOT/('study' if STUDY else 'review')
    for d in ((folder,) if STUDY else (folder,ROOT/'fbx',ROOT/'textures')):
        d.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    configure()
    objs = meshes()
    source = measure(objs)
    if STUDY:
        (ROOT/'study.json').write_text(json.dumps(source,indent=2,allow_nan=False))
        render(objs,folder)
        save_motion(objs,'MinigunStudy.blend')
        return
    forge.unwrap_combined_uv0(objs)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'MinigunSource.blend'),compress=True)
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
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'MinigunBaked.blend'),compress=True)
    render(objs,folder)
    save_motion(objs,'MinigunMotion.blend')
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
