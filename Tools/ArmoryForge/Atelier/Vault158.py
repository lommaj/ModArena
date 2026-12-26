"""Build Vault r01 in background Blender with MA_ATELIER set outside Content.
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
from Pulse158 import fastener
from SurfaceDetail158 import finish
from Vortex158 import connected

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Vault158'
STUDY = '--study' in sys.argv
ION = (.46208,.98225,.06301)
GLOW = 'b5fd47'
SOCKETS = dict(grip_r=(2,0,-9),grip_l=(17,0,-7),muzzle=(40.5,0,-1.62))
SUPPORT = (17.8418,1.5634,-10.65)  # +36 degrees around the post, reflected in UE.
AXIS = -1.62
TAIL = .55
CHEEK = [(2.82,-.94),(4.28,-.74),(7.55,-.7),(9.16,.12),(12.44,1.96),
         (18.59,2.31),(19.74,2.1),(20.33,1.53),(20.61,.04),(21.24,-.63),
         (21.43,-2.36),(20.82,-2.88),(15.72,-2.81),(13.2,-2.25),
         (4.39,-2.13),(3.,-1.73)]


def gel_layers():
    """Wrap a liquid-depth study around the pod, with the join underneath."""
    rng = np.random.default_rng(1583)
    size = 1024
    uv = (np.arange(size)+.5)/size
    x = uv*36.-4.
    arc = (uv[:,None]-.5)*tau*5.35
    # The lit pool follows the sloping rubber sill. Break up the light near
    # the bottom, leaving a darker core for the floating inclusions.
    swirl = np.sin(x*2.3+arc*1.7)+.6*np.sin(4.3*x-arc*3.5)+.2*np.sin(13*x+7*arc)
    depth = 9.18-.035*x-np.abs(arc)+.12*swirl
    pool = np.exp(-np.maximum(depth,0.)*.99)
    cloud = .53+.18*np.sin(x*.8+arc*.47)+.11*swirl+.1*rng.normal(size=pool.shape)
    seal = np.clip((np.abs(x-12.3)-6.2)*.38,0.,1.)
    body = (.026+.076*cloud+.62*pool)*(1.-.47*seal)
    light = (.018+.034*cloud+.78*pool)*(1.-.64*seal)
    color = np.stack((body*(.36+.52*pool),body,.002+.01*body),axis=-1)
    glow = np.stack((light*(.38+.5*pool),light,.003*light),axis=-1)

    def bubble(cx,cy,r,weight):
        # A dark refracted centre, lower caustic and a small upper pin of
        # light. Keep the glass normal continuous above the suspended gel.
        u = (x-cx)/r
        v = (np.abs(arc)-cy)/r
        ix = np.ix_(np.abs(v[:,0])<1.2, np.abs(u)<1.2)
        u,v = u[ix[1]],v[ix[0],0]
        d = np.hypot(u,v)
        core = np.clip((1.-d)*7.,0.,1.)
        rim = np.exp(-((d-.86)/.13)**2)
        glint = np.exp(-((u-.29)**2+(v+.49)**2)/.034)
        lens = .42*core*np.clip(.32+v,0.,1.)
        shine = weight*(lens+rim*(.42+.58*v*v+.21*v)+glint*1.2)
        for layer in (color,glow):
            layer[ix] *= (1.-.9*weight*core)[...,None]
            layer[ix] += shine[...,None]*(.82,1.,.026)+weight*glint[...,None]*(.23,.18,.65)

    # Vary the apparent distance of the pinpricks. Place the large beads
    # separately to keep them clear of the two saddles in the held view.
    for _ in range(390):
        bubble(rng.uniform(-2,27),rng.uniform(0,9.4),rng.uniform(.045,.149),rng.uniform(.18,.72))
    for bead in [(1.,4.,.36),(4.88,3.24,.33),(5.9,6.23,.69),(7.6,1.46,.49),
                 (8.28,4.15,.33),(9.3,7.45,.34),(10.82,5.85,.97),(12.55,2.24,.48),
                 (13.87,6.81,.47),(15.4,4.67,.66),(16.67,1.61,.32),(17.7,7.32,.64),
                 (18.62,3.58,.37),(19.78,5.64,.48),(24.87,6.45,.42)]:
        bubble(*bead,1.)
    for name,layer in [('Gel depth',color),('Gel light',glow)]:
        image = bpy.data.images.new(name,width=size,height=size,alpha=False,float_buffer=True)
        image.colorspace_settings.name = 'Non-Color'
        rgba = np.ones((size,size,4),dtype=np.float32)
        rgba[:,:,:3] = np.clip(layer,0.,1.)
        image.pixels.foreach_set(rgba.ravel())
        image.pack()
        yield image


def gel_material(mat):
    nt = mat.node_tree
    nt.nodes.clear()
    link = nt.links.new
    def node(kind,x,y):
        n = nt.nodes.new('ShaderNode'+kind)
        n.location = (x,y)
        return n
    def math(op,a,b,x,y):
        n = node('Math',x,y)
        n.operation = op
        link(a,n.inputs[0])
        if isinstance(b,float):
            n.inputs[1].default_value = b
        elif b is not None:
            link(b,n.inputs[1])
        return n.outputs[0]

    glass = node('BsdfPrincipled',180,230)
    glass.inputs['Metallic'].default_value = .025
    glass.inputs['Emission Strength'].default_value = .62
    link(glass.outputs[0],node('OutputMaterial',510,230).inputs[0])
    pos = node('TexCoord',-1650,210).outputs['Object']
    xyz = node('SeparateXYZ',-1440,210)
    link(pos,xyz.inputs[0])
    x,y,z = xyz.outputs
    u = math('ADD',math('DIVIDE',x,36.,-1040,385),4./36.,-840,385)
    theta = math('ARCTAN2',y,math('SUBTRACT',z,3.84,-1240,20),-1040,20)
    v = math('ADD',math('DIVIDE',theta,tau,-840,20),.5,-640,20)
    wrap = node('CombineXYZ',-445,230)
    link(u,wrap.inputs[0])
    link(v,wrap.inputs[1])
    for i,(image,key) in enumerate(zip(gel_layers(),('Base Color','Emission Color'))):
        tex = node('TexImage',-215,310-i*350)
        tex.image = image
        link(wrap.outputs[0],tex.inputs['Vector'])
        link(tex.outputs[0],glass.inputs[key])

    # A polished dielectric with gentle waviness, independent of the liquid.
    noise = node('TexNoise',-1160,-300)
    noise.inputs['Scale'].default_value = .48
    noise.inputs['Detail'].default_value = 2.3
    link(pos,noise.inputs['Vector'])
    # A satin band across the convex shoulder softens the direct sun streak
    # over the beads. Leave the crown polished for a glancing highlight.
    shoulder = node('MapRange',-830,-630)
    shoulder.inputs['From Min'].default_value = 0.
    shoulder.inputs['From Max'].default_value = 3.2
    shoulder.inputs['To Min'].default_value = .2
    shoulder.inputs['To Max'].default_value = .085
    band = math('ABSOLUTE',math('SUBTRACT',z,7.,-1230,-690),None,-1030,-690)
    link(band,shoulder.inputs['Value'])
    rough = math('MULTIPLY',noise.outputs['Fac'],.19,-815,-335)
    link(math('ADD',rough,shoulder.outputs[0],-640,-345),glass.inputs['Roughness'])
    bump = node('Bump',-450,-515)
    bump.inputs['Distance'].default_value = .017
    bump.inputs['Strength'].default_value = .65
    link(noise.outputs['Fac'],bump.inputs['Height'])
    link(bump.outputs[0],glass.inputs['Normal'])


def saddle_finish(mat):
    """Brush along the band and bake wear around each clamp and its shoe."""
    finish(mat,span=15.5,amount=.56,offset=(.29,.33,.49))
    nt = mat.node_tree
    link = nt.links.new
    shader = next(n for n in nt.nodes if n.type=='BSDF_PRINCIPLED')
    pos = next(n for n in nt.nodes if n.type=='TEX_COORD').outputs['Object']

    def node(kind,x,y):
        n = nt.nodes.new('ShaderNode'+kind)
        n.location = (x,y)
        return n

    def op(kind,a,b,x,y):
        n = node('Math',x,y)
        n.operation = kind
        for i,arg in enumerate((a,b)):
            if isinstance(arg,float):
                n.inputs[i].default_value = arg
            elif arg is not None:
                link(arg,n.inputs[i])
        return n.outputs[0]

    def remap(source,a,b,low,high,x,y):
        n = node('MapRange',x,y)
        for socket,value in zip(n.inputs, (source,a,b,low,high)):
            if isinstance(value,float):
                socket.default_value = value
            else:
                link(value,socket)
        return n.outputs[0]

    def mix(key,factor,tone,x,y,blend='MIX'):
        socket = shader.inputs[key]
        base = socket.links[0].from_socket if socket.is_linked else (socket.default_value,)*3
        link(forge.make_mix_rgba(nt.nodes,nt.links,factor,base,tone,blend,loc=(x,y)),socket)

    # Distances in centimetres to the two rolled edges and the recessed
    # fasteners. The rotor and handle fittings have no strap edge marks.
    xyz = node('SeparateXYZ',-2550,-1240)
    link(pos,xyz.inputs[0])
    x,_,z = xyz.outputs
    distances = []
    edges = []
    for index,(center,half) in enumerate(((2.13,1.64),(22.427,1.505))):
        y = -1080-index*235
        d = op('ABSOLUTE',op('SUBTRACT',x,center,-2340,y),None,-2140,y)
        distances.append(d)
        edges.append(op('ABSOLUTE',op('SUBTRACT',d,half,-1940,y),None,-1740,y))
    edge = op('MINIMUM',*edges,-1520,-1100)
    seat = op('MINIMUM',*distances,-1920,-1580)
    dz = op('SUBTRACT',z,.814,-1930,-1810)
    screw2 = op('ADD',op('MULTIPLY',seat,seat,-1710,-1580),op('MULTIPLY',dz,dz,-1710,-1810),-1500,-1580)
    recess = remap(screw2,.14,1.46,.95,0.,-1270,-1600)
    lip = remap(edge,.04,.245,.91,0.,-1280,-1040)
    rim = remap(edge,.14,.76,.16,0.,-1280,-1320)

    # Patchy brown oxides accumulate behind the burnished edge. Fine
    # circumferential tool marks remain visible in the polished stretches.
    streak = node('VectorMath',-2100,-2180)
    streak.operation = 'MULTIPLY'
    streak.inputs[1].default_value = (12.,.82,.82)
    link(pos,streak.inputs[0])
    def noise(coords,scale,detail,x,y):
        n = node('TexNoise',x,y)
        n.inputs['Scale'].default_value = scale
        n.inputs['Detail'].default_value = detail
        link(coords,n.inputs['Vector'])
        return n.outputs['Fac']
    brush = noise(streak.outputs[0],1.,2.1,-1850,-2100)
    bloom = noise(pos,.65,4.5,-1620,-2130)
    pits = noise(pos,2.6,2.7,-1390,-2170)
    mottling = op('ADD',bloom,op('MULTIPLY',pits,.46,-1160,-2020),-940,-1850)
    band = op('ADD',mottling,rim,-725,-1600)
    oxide = remap(band,.775,.91,0.,.93,-512,-1470)
    stain = op('MAXIMUM',oxide,recess,-302,-1370)
    mix('Base Color',1.,remap(brush,.33,.67,.77,1.19,-690,-2000),-95,-1220,'MULTIPLY')
    mix('Base Color',stain,(.061,.043,.026),141,-1210)
    mix('Base Color',lip,(.69,.505,.234),365,-1110)
    mix('Roughness',stain,(.585,)*3,-60,-1640)
    mix('Roughness',lip,(.235,)*3,185,-1640)
    mix('Metallic',stain,(.32,)*3,185,-2020)
    bump = next(n for n in nt.nodes if n.type=='BUMP')
    grain = bump.inputs['Height'].links[0].from_socket
    dent = op('MULTIPLY',oxide,.35,-230,-2190)
    link(op('SUBTRACT',grain,dent,0,-2180),bump.inputs['Height'])


def cheek_finish(mat):
    # Expose the warm alloy only where the panel lip has been rubbed.
    # Measure in the same X,Z space as the machined outline on either side.
    finish(mat,span=13.6,amount=.81,offset=(.58,.36,.47))
    width,height = 1024,384
    x = 1.+22.*(np.arange(width)+.5)/width
    z = -4.+8.*(np.arange(height)[:,None]+.5)/height
    distance = np.full((height,width),np.inf)
    for (a,b),(c,d) in zip(CHEEK,CHEEK[1:]+CHEEK[:1]):
        u,v = c-a,d-b
        t = np.clip(((x-a)*u+(z-b)*v)/(u*u+v*v),0.,1.)
        distance = np.minimum(distance,np.hypot(x-a-u*t,z-b-v*t))
    rng = np.random.default_rng(90158)
    grain = .028*rng.standard_normal(distance.shape)
    rub = .054*np.sin(3.9*x+5.4*z)+.048*np.sin(6.7*x-7.1*z)+.025*np.sin(24.*x+16.*z)
    worn = np.clip(12.*(.128+grain+rub-distance),0.,1.)
    rgba = np.ones((height,width,4),dtype=np.float32)
    rgba[:,:,:3] = worn[:,:,None]
    mask = bpy.data.images.new('Vault worn lip',width=width,height=height,alpha=False,float_buffer=True)
    mask.colorspace_settings.name = 'Non-Color'
    mask.pixels.foreach_set(rgba.ravel())
    mask.pack()
    nt = mat.node_tree
    link = nt.links.new
    shader = next(n for n in nt.nodes if n.type=='BSDF_PRINCIPLED')
    pos = next(n for n in nt.nodes if n.type=='TEX_COORD').outputs['Object']
    split = nt.nodes.new('ShaderNodeSeparateXYZ')
    split.location = (-1300,-1500)
    link(pos,split.inputs[0])
    uv = nt.nodes.new('ShaderNodeCombineXYZ')
    uv.location = (-830,-1470)
    for k,(axis,lo,hi) in enumerate([('X',1.,23.),('Z',-4.,4.)]):
        m = nt.nodes.new('ShaderNodeMapRange')
        m.location = (-1080,-1250-k*330)
        m.inputs['From Min'].default_value = lo
        m.inputs['From Max'].default_value = hi
        link(split.outputs[axis],m.inputs['Value'])
        link(m.outputs['Result'],uv.inputs[k])
    tex = nt.nodes.new('ShaderNodeTexImage')
    tex.location = (-620,-1430)
    tex.image = mask
    link(uv.outputs[0],tex.inputs['Vector'])
    for i,(key,value) in enumerate([('Base Color',(.32,.211,.098)),('Metallic',(.77,)*3),('Roughness',(.29,)*3)]):
        inp = shader.inputs[key]
        mixed = forge.make_mix_rgba(nt.nodes,nt.links,tex.outputs[0],inp.links[0].from_socket,value,loc=(-270+i*215,-1280))
        link(mixed,inp)


def palette():
    forge.MAT_DEFS.update({
        'Brass': ((.681,.565,.346),.78,.211,.376,(.86,.729,.52),2.7,(2,4,2),(0,0,0),0,.049,'metal'),
        'Burnt': ((.327,.235,.146),.66,.213,.44,(.77,.61,.37),2.52,(1,3,2),(0,0,0),0,.051,'cast'),
        'Ivory': ((1.,.882,.638),.14,.232,.38,(.78,.72,.58),2.27,(1,3,2),(0,0,0),0,.042,'paint'),
        'Green': ((.756,.949,.12),.19,.19,.34,(.77,.88,.49),2.4,(1,3,2),(.49,.91,.025),.96,.02,'paint'),
        'Gel': ((.723,.874,.131),.14,.15,.32,(.78,.83,.46),1.5,(1,11,4),(0,0,0),0,.02,'paint'),
        'Char': ((.211,.213,.223),.62,.26,.43,(.48,.45,.46),2.9,(1,7,3),(0,0,0),0,.071,'cast'),
        'Cheek': ((.269,.263,.25),.47,.32,.51,(.59,.491,.324),2.3,(2,3,1),(0,0,0),0,.05,'cast'),
        'Black': ((.077,.071,.087),.14,.46,.58,(.136,.134,.125),5,(1,2,4),(0,0,0),0,.058,'grip'),
    })
    mats = forge.build_procedural_materials(GLOW,3)
    for name in ('Ivory','Brass','Burnt'):
        studio.scuff(mats[name],(.59,.53,.48))
    studio.scuff(mats['Char'],(.24,.17,.096))
    finish(mats['Char'],span=17.,amount=.81,offset=(.4,.57,.27))
    cheek_finish(mats['Cheek'])
    saddle_finish(mats['Brass'])
    gel_material(mats['Gel'])
    return mats


def spin(angle):
    return (Matrix.Translation((0,0,AXIS)) @ Matrix.Rotation(radians(angle),4,'X')
            @ Matrix.Translation((0,0,-AXIS)))


def rotor(b):
    b.cyl(34.92,0,AXIS,4.68,3.58,2.207,'Burnt',n=48,bevel=.224,segs=3)
    b.cyl(37.13,0,AXIS,.61,3.411,2.273,'Char',n=48,bevel=.154,segs=2)
    b.cyl(37.38,0,AXIS,.235,3.103,2.918,'Brass',n=48,bevel=.069)
    for i in range(6):
        t = 90+i*60
        b.arc_band(35.12,0,AXIS,4.95,3.04,6.189,t-25,t+25,'Black',n=10,bevel=.168)
        b.arc_band(35.397,0,AXIS,4.82,3.479,6.393,t-23,t+23,
                   'Ivory' if i==0 else 'Brass',n=10,bevel=.212)


def casting(b):
    # Arched, rounded pod behind a slim central tip.
    def profile(x,y,top,bottom):
        return x, [(y*cos(a),(top+bottom)*.5+(top-bottom)*.5*sin(a))
                   for a in (tau*i/48 for i in range(48))]
    b.loft_x([profile(*row) for row in [
        (-6.36,3.39,3.94,-2.84),(-5.68,4.12,4.75,-3.34),(-4.37,4.924,5.77,-3.8),
        (-2.01,5.46,6.41,-4.295),(2.398,5.52,6.961,-4.367),(2.954,5.441,6.74,-4.386)]],
        'Char',.084,2)
    # Low cheek remains underneath the window, behind both straps.
    studio.shell(b,[(-3.31,4.21,-3.37,2.437,1.362),(.74,5.483,-4.35,2.874,1.43),
                    (9.3,5.562,-4.305,2.988,1.34),(21.3,5.576,-4.305,3.533,1.462),
                    (25.7,5.326,-4.51,3.238,1.436),(30.33,4.65,-5.022,1.931,1.533)],'Char',.206)
    for sign in (-1,1):
        b.prism_xz([(2.14,3.16),(22.42,3.824),(22.42,1.655),(2.14,1.239)],
                   4.096*sign,5.492*sign,'Black',.14,2)
    b.loft_x([profile(*row) for row in [
        (-2.368,4.88,5.73,-1.86),(-1.0,5.096,7,-1.06),(1.7,5.27,8.701,-1.09),
        (4.,5.345,9.313,-1.1),(6.954,5.428,9.58,-1.313),(10.614,5.434,9.442,-1.292),
        (14.941,5.302,8.87,-1.15),(19.02,5.198,7.794,-1.055),(23.04,4.942,6.212,-1.582),
        (26.415,4.534,4.928,-1.528),(29.21,4.085,3.581,-1.578),(30.296,3.57,2.354,-1.767)]],
        'Gel',0)
    for x,w,top,slope in [(2.13,3.28,8.956,.416),(22.427,3.01,6.466,-.38)]:
        for width,h,mat in [(w+.39,.15,'Black'),(w,.416,'Brass')]:
            b.loft_x([profile(x+d,5.798+h,top+h+d*slope,-2.724)
                      for d in (-width*.5,width*.5)],mat,.126,2)
    for s in (-1,1):
        for x in (2.13,22.427):
            b.box(x,s*5.74,1.585,2.89,1.146,3.984,'Brass',.45,3)
            fastener(b,x,s*6.312,.814,.444)
        # The stamped cheek sits on a dark gasket below the two saddles.
        gasket = [(12.+(x-12.)*1.033,1.115*z) for x,z in CHEEK]
        b.prism_xz(gasket,4.48*s,5.688*s,'BlackRubber',.07,1)
        b.prism_xz(CHEEK,5.423*s,5.875*s,'Cheek',.122,2)
        b.prism_xz([(16.85,1.851),(17.911,.135),(17.989,-.476),(17.78,-.964),
                    (17.361,-1.258),(16.85,-1.369),(16.339,-1.258),(15.92,-.964),
                    (15.71,-.476),(15.788,.135)],5.71*s,6.026*s,'Ivory',.073,2)
    # Spend the fixed mesh budget on the visible side panels. Keep the
    # moving collar intact and simplify the spindle and its recessed rings.
    for x,w,r,mat,edge,n in [(29.217,3.128,5.016,'Char',.342,48),(30.502,1.96,5.393,'Black',.238,36),
                             (31.172,1.356,5.584,'Char',.198,48),(31.917,.539,5.089,'Burnt',.115,40),
                             (35.105,6.812,1.954,'Black',.152,24),(38.57,1.775,1.864,'Char',.244,32),
                             (39.809,1.228,1.562,'Black',.114,32)]:
        b.cyl(x,0,AXIS,w,r,0,mat,n=n,bevel=edge,segs=2)
    b.cyl(40.422,0,AXIS,.156,1.251,.889,'Green',n=48,bevel=.023)
    b.cyl(-6.279,0,TAIL,1.068,3.71,0,'Black',n=48,bevel=.263,segs=3)
    b.cyl(-6.613,0,TAIL,.458,3.512,3.189,'Burnt',n=48,bevel=.083)
    for i in range(5):
        t = 90+72*i
        b.arc_band(-6.796,0,TAIL,.341,1.541,2.792,t-25,t+25,'Ion',n=10,bevel=.129)


def handles(b):
    # Separate fixed grips. The short front post seats the raised support
    # palm. A flared rubber saddle supports the thumb under the round tail.
    b.cyl(17.,0,-5.115,2.019,3.059,0,'Brass',n=24,axis='Z',bevel=.24,segs=3,r_outer2=3.465)
    b.cyl(17.,0,-10.059,8.711,1.943,0,'Char',n=20,axis='Z',bevel=.194,segs=2)
    for i in range(5):
        b.cyl(17.,0,-6.667-i*1.51,1.47,2.17,0,'BlackRubber',n=20,axis='Z',bevel=.146,segs=2)
    b.cyl(17.,0,-14.22,.78,2.23,0,'Brass',n=20,axis='Z',bevel=.183,segs=2)
    b.cyl(17.,0,-14.57,.144,1.58,1.32,'Gunmetal',n=20,axis='Z',bevel=.046)
    b.prism_xz([(-5.08,-2.134),(4.44,-3.132),(6.31,-4.654),(4.812,-5.12),
                (-3.62,-5.12),(-5.08,-3.05)],-3.037,3.037,'Burnt',.321,3)
    def saddle(x,reach,base):
        return x,[(-1.95,-2.13),(-2.14,-3.38),(-1.93,base+.97),(-1.26,base+.61),
                  (reach-.72,base+.18),(reach-.31,base),(reach-.1,base+.062),
                  (reach,base+.31),(reach-.09,base+.68),(reach-.51,base+1.14),
                  (3.07,-2.28),(2.48,-1.42)]
    b.loft_x([saddle(*row) for row in [
        (-5.46,3.33,-4.3),(-5.12,4.022,-5.07),(-4.49,4.52,-5.667),
        (-4.1,4.55,-5.667),(-3.46,4.41,-5.411),(-2.07,3.82,-5.241),
        (-.56,3.23,-5.129),(.73,2.96,-5.015)]],'BlackRubber',0)
    b.prism_xz([(1.61,-3.77),(5.94,-3.77),(4.18,-9.66),(2.99,-14.66),
                (-1.25,-14.66),(-.21,-9.)],-1.78,1.78,'Char',.42,3)
    for i in range(5):
        h=-5.87-1.745*i
        b.box(2+(h+9.)*.265,0,h,4.55,4.01,1.86,'BlackRubber',.32,3,(0,.261,0))
    b.box(.63,0,-14.6,4.77,4.12,.9,'Brass',.213,3,(0,.113,0))
    for s in (-1,1):
        b.prism_xz([(.745,-5.148),(3.37,-5.148),(1.69,-11.86),(-.66,-11.86)],
                   1.533*s,2.024*s,'Black',.187,2)
        b.prism_xz([(.017,-3.389),(6.679,-3.389),(5.261,-5.401),(.018,-5.401)],
                   1.68*s,2.39*s,'Brass',.243,3)


def make_meshes():
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    casting(b)
    handles(b)
    rotor(a)
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def camera_basis(alternate=True):
    # Stable Circuit framing compared to the PT25 position.
    pitch,yaw,roll = (-1.4,-16.4,-2.) if alternate else (.2,2.5,-11.)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((58.8,-23.25,-11.42)) if alternate else Vector((56.5,-21.2,-11.5))
    inverse=turn.transposed()
    return inverse@(-mount),inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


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
    sc.world = bpy.data.worlds.new('Vault studio')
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
    for key,eye,target,lens,scale in [
            ('side',(18,145,-5),(18,0,-5),0,58),
            ('pickup',(-29,69,21),(16,0,-5.8),42,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,49),
            ('rear',(-79,0,-1),(0,0,-1),0,49),
            ('opposite',(18,-140,-5),(18,0,-5),0,58),
            ('glance',(-54,29,13),(9,0,-1),40,None),
            ('detail',(47,34,22),(31,0,-1),64,None),
            ('pulse',(47,34,22),(31,0,-1),64,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = spin(60 if active else 0.)
        level.default_value = 5.1 if active else 2.6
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
    for i in range(360):
        turn = spin(i)
        pts=[turn @ p for p in action[0]]
        moving=BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        hits=fixed.overlap(moving)
        if hits:
            bf,af=hits[0]
            raise AssertionError(('Collar collision',i,body[0][body[1][bf][0]],pts[action[1][af][0]]))
        if i%6==0:
            gap=min(gap,min(fixed.find_nearest(v)[-1] for v in pts))
    assert gap>.065, ('collar spacing',gap)
    front = max(v.x for v in body[0])
    lip = [v for v in body[0] if v.x>=front-.01]
    low,high = studio.bounds(lip)
    assert all(abs((low[i]+high[i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    assert max(v.x for v in action[0]) < front
    assert min(Vector((p.y,p.z-AXIS)).length for p in action[0]) > 2.17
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
    return dict(meshes=report,step_degrees=60,samples=360,
                min_sampled_gap_cm=gap,contacts=grips,lip=[low,high],tip720=muzzle,
                ring720=[uv.min(axis=0).tolist(),uv.max(axis=0).tolist()])


def meter_uv(body,write=False):
    # Clockwise from 12 o'clock viewed from behind in Blender. +Y is screen left.
    # Keep each sector constant in UV1 and leave the atlas in UV0 unchanged.
    mesh = body.data
    atlas = mesh.uv_layers[0]
    if write:
        assert len(mesh.uv_layers)==1
        mesh.uv_layers.new(name='MeterRows',do_init=False)
        mesh.uv_layers.active = atlas
        atlas.active_render = True
    assert len(mesh.uv_layers)==2
    cells = [0]*5
    tags = mesh.uv_layers[1].data
    for p in mesh.polygons:
        target = (0.,0.)
        if mesh.materials[p.material_index].name=='Ion':
            x,y,z = body.matrix_world @ p.center
            pos = atan2(-y,z-TAIL)*5/tau
            row = round(pos)%5
            assert abs(pos-round(pos))<.37 and x<-6.6
            cells[row]+=1
            target = ((row+.5)/5,.5)
        for idx in p.loop_indices:
            if write:
                tags[idx].uv = target
            assert all(abs(a-b)<1e-5 for a,b in zip(tags[idx].uv,target)), p.index
    assert min(cells)>0 and len(set(cells))==1,cells
    return dict(sectors=5,triangles=cells,channel=1)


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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'VaultBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VaultStudy.blend'),compress=True)
        if '--fit' not in sys.argv:
            render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VaultSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    meter_uv(objs[0],write=True)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VaultBaked.blend'),compress=True)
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
    print('Vault complete',flush=True)


if __name__=='__main__':
    main()
