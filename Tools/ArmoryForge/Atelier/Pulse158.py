"""Pulse C3. Build outside Content with MA_ATELIER set to a private folder.
Use -- --study for the unbaked set, -- --review to render an existing bake,
or -- --audit to check the exported meshes in an empty Blender scene.
"""
import json
import os
from math import cos, radians, sin, tau, tan
from pathlib import Path
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from mathutils.geometry import tessellate_polygon
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import HeroWeapons157 as forge
import Glacier158 as studio
from SurfaceDetail158 import finish

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Pulse158'
STUDY = '--study' in sys.argv
ION = (1.,.27,.035)
GLOW = 'ff8e35'
SOCKETS = dict(grip_r=(4,0,-10.6),grip_l=(23,0,-5),muzzle=(48.81,0,-1.86))
# The FBX conversion reflects Blender Y. Local support Y is -1.8 in UE.
SUPPORT = (26,1.8,-3.4)
STROKE = 2.2
HEIGHTS = (1,2,3,5,7,4,3,2,1)


def bands(material):
    # Project both paint stripes continuously around the rounded rear arch.
    # Adjust their sweep over the shoulders while retaining the enamel wear.
    nt = material.node_tree
    def node(kind, x, y):
        n = nt.nodes.new('ShaderNode'+kind)
        n.location = (x,y)
        return n
    pos = next(n for n in nt.nodes if n.type=='TEX_COORD').outputs['Object']
    shader = next(n for n in nt.nodes if n.type=='BSDF_PRINCIPLED')
    coord = node('VectorMath',-1410,-900)
    coord.operation = 'ABSOLUTE'
    nt.links.new(pos,coord.inputs[0])
    sweep = node('VectorMath',-1170,-900)
    sweep.operation = 'DOT_PRODUCT'
    sweep.inputs[1].default_value = (1.,-.24,.61)
    nt.links.new(coord.outputs['Vector'],sweep.inputs[0])
    split = node('SeparateXYZ',-1170,-1140)
    nt.links.new(pos,split.inputs[0])
    lower = node('Math',-970,-1140)
    lower.operation = 'MINIMUM'
    nt.links.new(split.outputs['Z'],lower.inputs[0])
    lower.inputs[1].default_value = 0
    d = node('Math',-745,-1100)
    d.operation = 'MULTIPLY_ADD'
    nt.links.new(lower.outputs[0],d.inputs[0])
    d.inputs[1].default_value = .92
    nt.links.new(sweep.outputs['Value'],d.inputs[2])
    mask = node('Math',-320,-1100)
    mask.operation = 'MAXIMUM'
    for i,x in enumerate((11.36,13.28)):
        band = node('Math',-535,-1050-i*185)
        band.operation = 'COMPARE'
        nt.links.new(d.outputs[0],band.inputs[0])
        band.inputs[1].default_value = x
        band.inputs[2].default_value = .765
        nt.links.new(band.outputs[0],mask.inputs[i])
    above = node('Math',-520,-1450)
    above.operation = 'GREATER_THAN'
    nt.links.new(split.outputs['Z'],above.inputs[0])
    above.inputs[1].default_value = -.15
    trim = node('Math',-110,-1130)
    trim.operation = 'MULTIPLY'
    nt.links.new(above.outputs[0],trim.inputs[0])
    nt.links.new(mask.outputs[0],trim.inputs[1])
    base = shader.inputs['Base Color']
    striped = forge.make_mix_rgba(nt.nodes,nt.links,trim.outputs[0],
                                   base.links[0].from_socket,(.82,.63,.396),loc=(110,-1160))
    nt.links.new(striped,base)
    return d.outputs[0], trim.outputs[0]


def surface(mat, stripes=None):
    """Pulse-specific wear in local centimetres. No screen-space masks."""
    tree = mat.node_tree
    link = tree.links.new
    bsdf = next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
    pos = next(n for n in tree.nodes if n.type=='TEX_COORD').outputs['Object']
    normal = next(n for n in tree.nodes if n.type=='NEW_GEOMETRY').outputs['Normal']
    def node(kind):
        n = tree.nodes.new('ShaderNode'+kind)
        n.location = (-1650+215*(len(tree.nodes)%10),-2000-285*(len(tree.nodes)//10))
        return n
    def put(x,dest):
        if isinstance(x,(float,int,tuple)):
            dest.default_value = x
        else:
            link(x,dest)
    def math(op,a,b=0.):
        n = node('Math')
        n.operation = op
        put(a,n.inputs[0])
        put(b,n.inputs[1])
        return n.outputs[0]
    def ramp(x,a,b,lo=0.,hi=1.):
        n = node('MapRange')
        link(x,n.inputs[0])
        for i,val in enumerate((a,b,lo,hi),1):
            n.inputs[i].default_value = val
        return n.outputs[0]
    def noise(scale):
        n = node('TexNoise')
        link(pos,n.inputs['Vector'])
        n.inputs['Scale'].default_value = scale
        n.inputs['Detail'].default_value = 4.
        return n.outputs['Fac']
    def tint(key,factor,value,op='MIX'):
        socket = bsdf.inputs[key]
        base = socket.links[0].from_socket if socket.is_linked else (socket.default_value,)*3
        out = forge.make_mix_rgba(tree.nodes,tree.links,factor,base,value,op,
                                  loc=(900,-2000-210*(len(tree.nodes)%10)))
        link(out,socket)
    def mul(a,b):
        return math('MULTIPLY',a,b)
    def offset(x,mid):
        return math('ABSOLUTE',math('SUBTRACT',x,mid))
    def side(vector):
        n = node('SeparateXYZ')
        link(vector,n.inputs[0])
        return math('ABSOLUTE',n.outputs[1])

    grain = noise(5.5 if mat.name=='BlackRubber' else 3.1)
    if mat.name=='BlackRubber':
        # Pebbled non-reflective pads, smoother at the high points.
        tint('Base Color',1.,ramp(grain,.32,.7,.68,1.38),'MULTIPLY')
        tint('Roughness',.52,ramp(grain,.3,.7,.78,.52))
        bump = next(n for n in tree.nodes if n.type=='BUMP')
        link(grain,bump.inputs['Height'])
        bump.inputs['Strength'].default_value = .21
        return

    # Vary the grain at two scales, so the worn line breaks up without
    # tracing the silhouette as a continuous light stripe.
    patina = noise(.91)
    wear = math('ADD',mul(grain,.57),mul(patina,.43))
    if mat.name=='ReturnSteel':
        # Burnish only the two rolled shoulders, leaving the broad flat
        # powder-coated. The original return is 1.82 cm either side of Y=0.
        edge = ramp(offset(side(pos),1.664),.032,.145,1.,0.)
        chip = mul(edge,ramp(wear,.42,.59))
        tint('Base Color',1.,(.52,.59,.7),'MULTIPLY')
        tint('Base Color',chip,(.455,.349,.255))
        tint('Roughness',chip,(.245,)*3)
        tint('Metallic',chip,(.84,)*3)
        return

    # The rolled shoulders of the enamel shell transition from a side
    # normal to a vertical one. Only those shoulders and the exposed
    # paint lips receive broad rub, not the flat area between them.
    edge = ramp(offset(side(normal),.74),.025,.257,1.,0.)
    if stripes:
        sweep,inside = stripes
        # A little red lacquer shows through the cream where its thinner
        # edges have flaked. Keep both stripe centres and widths unchanged.
        d = math('MINIMUM',offset(sweep,11.36),offset(sweep,13.28))
        lip = mul(inside,ramp(d,.52,.765))
        broken = mul(lip,ramp(wear,.502,.605))
        tint('Base Color',broken,(.334,.033,.014))
        edge = math('MAXIMUM',edge,mul(lip,.76))
        # Dust collects around the three exposed fastener recesses.
        split = node('SeparateXYZ')
        link(pos,split.inputs[0])
        center = node('CombineXYZ')
        link(split.outputs[0],center.inputs[0])
        link(math('ABSOLUTE',split.outputs[1]),center.inputs[1])
        link(split.outputs[2],center.inputs[2])
        for x,z,r in FASTENERS:
            dist = node('VectorMath')
            dist.operation = 'DISTANCE'
            link(center.outputs[0],dist.inputs[0])
            dist.inputs[1].default_value = (x,4.39,z)
            shadow = ramp(dist.outputs['Value'],r,r+.44,.72,0.)
            tint('Base Color',shadow,(.12,.075,.042),'MULTIPLY')
    tint('Base Color',1.,ramp(patina,.32,.67,.59,1.14),'MULTIPLY')
    threshold = math('ADD',wear,mul(edge,.138))
    primer = ramp(threshold,.616,.69)
    bare = ramp(threshold,.68,.731)
    tint('Base Color',primer,(.134,.07,.04))
    tint('Base Color',bare,(.62,.51,.34))
    tint('Metallic',bare,(.84,)*3)
    tint('Roughness',primer,(.53,)*3)
    tint('Roughness',bare,(.24,)*3)


def palette():
    forge.MAT_DEFS.update({
        'Vermilion': ((.755,.145,.098),.14,.25,.42,(.68,.61,.5),2.6,(1,4,3),(0,0,0),0,.075,'paint'),
        'Race': ((.705,.155,.095),.18,.24,.41,(.66,.61,.58),2.8,(1,4,3),(0,0,0),0,.068,'paint'),
        'Char': ((.272,.262,.267),.55,.32,.49,(.76,.69,.62),2.9,(1,5,3),(0,0,0),0,.088,'cast'),
        'ReturnSteel': ((.285,.276,.274),.63,.29,.45,(.76,.69,.62),2.9,(1,5,3),(0,0,0),0,.088,'cast'),
        'Grille': ((.175,.167,.17),.44,.51,.62,(.24,.22,.20),3.1,(1,2,2),(0,0,0),0,.078,'metal'),
        'Flint': ((.29,.295,.32),.73,.21,.41,(.57,.55,.51),2,(1,9,2),(0,0,0),0,.062,'metal'),
        'Black': ((.058,.05,.049),.12,.41,.52,(.11,.105,.1),4,(1,3,2),(0,0,0),0,.04,'grip'),
        'Smoke': ((.19,.103,.059),.47,.12,.23,(.44,.26,.16),1,(1,1,1),(0,0,0),0,.005,'glass'),
        'Tape': ((.58,.338,.152),.62,.22,.39,(.68,.55,.37),2,(1,3,1),(0,0,0),0,.055,'metal'),
        'Lens': ((.99,.55,.034),.46,.15,.23,(1,.83,.33),2,(1,1,1),(1,.216,.006),1.65,.012,'glass'),
        'Sun': ((1,.78,.1),.11,.09,.15,(1,.93,.29),1,(1,1,1),(1,.43,.028),2.55,.01,'glass'),
    })
    materials = forge.build_procedural_materials(GLOW,3)
    stripes = bands(materials['Vermilion'])
    for m in ('Vermilion','Race'):
        finish(materials[m],enamel=True,span=16.,amount=.97)
        surface(materials[m],stripes if m=='Vermilion' else None)
    for m in ('Flint','Char','Gunmetal'):
        finish(materials[m],span=18.,amount=.93)
    finish(materials['ReturnSteel'],span=14.,amount=.68)
    surface(materials['ReturnSteel'])
    surface(materials['BlackRubber'])
    return materials


def round_rect(width, low, high, radius, count=5):
    pts = []
    for i,(y,z) in enumerate(((width-radius,high-radius),(-width+radius,high-radius),
                              (-width+radius,low+radius),(width-radius,low+radius))):
        for j in range(count+1):
            a = (i+j/count)*tau/4
            pts.append((y+radius*cos(a),z+radius*sin(a)))
    return pts


def bezel(b,x0,x1,width,height,z,wall,radius,mat,edge):
    # Rounded square tube with a genuine aperture through both faces.
    outer = round_rect(width,z-height,z+height,radius)
    inner = round_rect(width-wall,z-height+wall,z+height-wall,max(.16,radius-wall))
    bm = bmesh.new()
    rings = [[bm.verts.new((x,y,h)) for y,h in pts]
             for x,pts in ((x0,outer),(x1,outer),(x1,inner),(x0,inner))]
    for i,ring in enumerate(rings):
        nxt = rings[(i+1)%4]
        for j in range(len(ring)):
            bm.faces.new((ring[j-1],ring[j],nxt[j],nxt[j-1]))
    b.add_bm(bm,mat,edge,2)


def fastener(b,x,y,z,size):
    s = 1 if y>0 else -1
    b.cyl(x,y,z,.17,size,0,'Black',n=16,axis='Y',bevel=.055)
    b.cyl(x,y+.096*s,z,.14,size*.79,0,'Gunmetal',n=16,axis='Y',bevel=.052)
    # Preserve usable screw-slot faces on the small cassette fasteners.
    # An earlier bevel left a sliver too thin for Unreal's safe normals.
    b.box(x,y+.17*s,z,max(.066,.14*size),.061,1.06*size,'Char',.016,1,(0,.59,0))


FASTENERS = [(16.83,3.42,.58),(15.1,-3.45,.62),(40.82,-2.6,.62)]


def arch(b):
    # +X forward. A continuous rising roof meets the loop at the back.
    rings = [
        (7.7,2.83,-1.56,2.14,1.34),(8.46,3.63,-1.99,3.51,1.72),
        (9.72,4.05,-3.21,4.46,1.75),(11.2,4.31,-4.7,5.05,1.61),
        (13.07,4.39,-5.38,5.35,1.56),(14.95,4.39,-5.37,5.17,1.52),
        (16.95,4.39,-4.68,4.85,1.36),(18.8,4.39,-3.54,4.42,1.21),
        (20.3,4.39,-2.85,4.21,1.11),(22,4.39,-2.78,4.04,1.05),
        (25.7,4.39,-1.55,4.04,.86),(32.52,4.39,-1.55,4.04,.86),
        (36.2,4.39,-2.48,4.04,1.05),(39.08,4.37,-3.22,3.7,1.24),
        (41.07,4.28,-5.42,2.85,1.46),(42.38,4.15,-5.38,1.44,1.36),
        (43.76,3.62,-4.57,.01,1.21)]
    b.loft_x([(x,round_rect(w,lo,hi,r)) for x,w,lo,hi,r in rings],'Vermilion',.11,2)
    for s in (-1,1):
        for (x,z,r),y in zip(FASTENERS,(4.39,4.31,4.3)):
            fastener(b,x,s*y,z,r)
    # Soft shadow beneath the enamel flare. Keep the nose cap separate.
    b.prism_xz([(7.6,-.75),(10.1,-.88),(14.72,-4.02),(18.65,-2.95),
                (21.03,-2.7),(21.14,-4.47),(17.6,-6.2),(12.78,-6.6),(9.44,-4.48)],
               -3.09,3.09,'Char',.37,3)


def loop(b):
    # Swept D-return surrounds an open finger space. Only the rear post
    # reaches the right palm, well below the crest drawn in the C3 sheet.
    pts = [(10.08,1.29),(5.63,1.43),(3.8,1.2),(2.66,.54),(1.82,-.89),
           (1.52,-2.46),(1.63,-11.96),(2.07,-13.41),(2.93,-14.69),
           (4.32,-15.43),(6.53,-15.83),(9.1,-15.52),(11.03,-14.76),
           (12.36,-13.34),(13.5,-11.05),(14.91,-5.24),
           (11.67,-4.25),(10.49,-9.96),(9.92,-11.28),(9.2,-12.04),
           (8.38,-12.42),(7.4,-12.45),(6.59,-12.15),(5.96,-11.07),
           (5.75,-9.82),(5.56,-4.77),(5.77,-3.49),(6.21,-2.84),
           (7.46,-2.41),(9.83,-2.34)]
    b.prism_xz(pts,-1.82,1.82,'ReturnSteel',.43,3)
    # Rolled side pads and butt joint leave the negative space open.
    for s in (-1,1):
        b.prism_xz([(1.7,-3.51),(1.86,-11.38),(2.42,-12.73),(3.94,-12.97),
                    (5.49,-11.43),(5.36,-4.04),(4.88,-3.35)],
                   s*1.61,s*2.06,'BlackRubber',.19,3)
        fastener(b,12.03,3.13*s,-5.51,.47)
    b.box(8.06,0,-.29,1.65,5.12,4.34,'Flint',.58,3)
    b.box(7.24,0,1.68,.73,3.54,1.06,'Char',.29,3)
    for y in (-1.14,1.14):
        b.cyl(6.83,y,1.73,.17,.221,0,'Gunmetal',n=12,bevel=.045)


def cradle(b):
    # Deepest under X=23, sloping gently up to meet the offset local glove.
    b.prism_xz([(18.5,-2.02),(40.76,-2.02),(40.76,-4.8),(38.37,-5.08),
                (36.44,-5.25),(32,-4.08),(26,-3.87),(23,-5.13),(20.2,-4.44)],
               -1.91,1.91,'Char',.28,3)
    for i in range(9):
        x = 21.17+1.93*i
        z = -3.7 if i<2 else -3.12
        h = 3.57 if i<2 else 2.53
        b.box(x,0,z,1.89,4.74,h,'BlackRubber',.72,4,(0,.21,0))
        if i:
            b.box(x-.965,0,z+.04,.15,4.36,h-.37,'Tape',.063,2,(0,.21,0))
    for s in (-1,1):
        b.prism_xz([(36.88,-2.2),(41.04,-2.3),(40.78,-4.99),(38.81,-5.39),(37.71,-4.82)],
                   1.72*s,2.68*s,'Flint',.25,3)
        fastener(b,39.18,s*2.67,-3.64,.53)


def grille(b,s):
    # Dark inset grille with actual perforations over a recessed black bed.
    shape = [(11.88,.15),(12.3,-.98),(13.54,-1.79),(15.46,-2.07),(20.05,-2.07),
             (20.05,2.65),(14.52,2.65),(13.06,2.33),(12.2,1.48)]
    b.prism_xz(shape,4.13*s,4.49*s,'Black',.11)
    loops = [shape]
    for row in range(6):
        for col in range(10):
            x = 12.78+col*.68+(row%2)*.33
            z = -1.47+row*.69
            if (row==0 and x<14.5) or (row in (1,5) and x<13.46):
                continue
            loops.append([(x+.241*cos(-j*tau/9),z+.241*sin(-j*tau/9)) for j in range(9)])
    bm = bmesh.new()
    faces = tessellate_polygon([[Vector((x,z,0)) for x,z in p] for p in loops])
    layers = []
    for depth in (4.45,4.624):
        layer = [bm.verts.new((x,s*depth,z)) for p in loops for x,z in p]
        for tri in faces:
            bm.faces.new([layer[j] for j in tri])
        layers.append(layer)
    offset = 0
    for p in loops:
        for i in range(len(p)):
            j,k = offset+i,offset+(i+1)%len(p)
            bm.faces.new((layers[0][j],layers[1][j],layers[1][k],layers[0][k]))
        offset += len(p)
    b.add_bm(bm,'Grille',0)


def cassette(b):
    # Player-facing left cassette. Tip the window toward the eye, carrying
    # the two reels, latches and the whole equalizer on the same surface.
    deck = forge.GeoBuilder()
    deck.box(27.99,3.38,.22,16.29,3.15,4.98,'Char',.47,3)
    deck.box(27.99,4.93,.22,15.61,.31,4.5,'Tape',.15,3)
    deck.box(27.99,5.06,.22,15.24,.24,4.17,'Smoke',.11,2)
    for x in (22.83,33.15):
        deck.cyl(x,5.21,.59,.12,1.22,.8,'Tape',n=24,axis='Y',bevel=.044)
        deck.cyl(x,5.22,.59,.12,.77,0,'Black',n=20,axis='Y',bevel=.04)
        for j in range(5):
            angle = tau*j/5
            deck.box(x+.65*cos(angle),5.29,.59+.65*sin(angle),.22,.08,.29,
                     'Tape',.024,1,(0,-angle,0))
    for x in (20.94,35.04):
        for z in (-1.39,1.83):
            fastener(deck,x,5.19,z,.19)
    for col,height in enumerate(HEIGHTS):
        x = 27.99 + (col-4)*1.32
        for row in range(height):
            deck.box(x,5.208,-1.08+row*.435,.81,.074,.32,'Ion',.026,1)
    start = len(b.v)
    b.v.extend((x,y+(x-20)*.107,z+.78) for x,y,z in deck.v)
    b.f.extend(tuple(start+i for i in f) for f in deck.f)
    b.m.extend(deck.m)
    # World-facing side has a dark service door, no duplicate display.
    b.box(27.99,-4.44,.25,16.28,.48,4.99,'Char',.231,3)
    b.box(27.99,-4.68,.25,15.52,.22,4.24,'Flint',.101)
    for x in (21.15,34.83):
        for z in (-1.34,1.88):
            fastener(b,x,-4.8,z,.24)
    for i in range(7):
        b.box(24.73+i*1.1,-4.79,.25,.45,.11,2.63,'Char',.049,2,(0,.23,0))

def finder(b,a):
    # The C3 camera sees the moving bed behind the fixed open finder.
    b.box(26.4,0,4.33,21.12,4.81,1.28,'Char',.22,3)
    b.prism_xz([(26.71,4.57),(27.38,5.62),(33.29,5.62),(33.81,4.57)],
               -2.82,2.82,'Flint',.14,2)
    for s in (-1,1):
        for x in (27.88,32.73):
            fastener(b,x,s*2.83,5.18,.32)
    bezel(b,28.46,32.13,2.36,1.85,7.36,.525,.65,'Race',.093)
    bezel(b,28.35,32.24,1.95,1.45,7.36,.231,.34,'Char',.063)
    bezel(b,28.42,32.17,1.726,1.23,7.36,.089,.226,'Tape',.028)
    for s in (-1,1):
        b.box(21.48,s*2.02,4.98,10.27,.42,.57,'Flint',.136,2)
    studio.shell(a,[(19.42,1.59,5.09,5.89,.214),(25.72,1.59,5.09,5.89,.214),
                    (26.31,1.48,5.09,5.62,.146)],'Char',.07)
    for i in range(3):
        a.box(19.86+i*.59,0,5.875,.31,2.57,.11,'Flint',.044)
    a.box(23.38,0,5.87,4.11,2.43,.16,'Flint',.07,2)


def nose(b):
    # The front face alone carries orange glass. The flat lip defines X.
    z = SOCKETS['muzzle'][2]
    studio.shell(b,[(39.67,3.1,-4.65,.48,.58),(42.2,3.52,-5.21,1.51,.93),
                    (46.56,3.48,-5.17,1.49,.89)],'Char',.16)
    bezel(b,46.3,48.81,3.46,3.33,z,.53,.89,'Flint',.14)
    bezel(b,46.29,48.67,2.99,2.92,z,.44,.65,'Char',.12)
    b.cyl(46.99,0,z,1.06,2.58,1.96,'Black',n=32,bevel=.111)
    b.cyl(47.55,0,z,.46,2.16,1.81,'Gunmetal',n=32,bevel=.083)
    b.cyl(47.47,0,z,.64,1.83,0,'Lens',n=32,bevel=.23,segs=3)
    b.cyl(47.83,0,z,.26,1.24,0,'Sun',n=32,bevel=.117,segs=3)
    for r in (.87,1.54):
        b.cyl(47.91 if r<1 else 47.78,0,z,.12,r,r-.093,'Lens',n=28,bevel=.033)
    b.box(44.51,0,1.49,3.87,3.95,.31,'Flint',.14,3)
    b.cyl(45.1,0,1.72,.18,.53,.29,'Char',n=12,axis='Z',bevel=.056)


def make_meshes():
    b,a = forge.GeoBuilder(),forge.GeoBuilder()
    arch(b)
    loop(b)
    cradle(b)
    for s in (-1,1):
        grille(b,s)
    cassette(b)
    finder(b,a)
    nose(b)
    mats = palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def pose_camera(camera,legacy):
    # Invert the stable Arena carbine pose into Blender's right-handed space.
    pitch,yaw,roll = (-4.5,-4,-11) if legacy else (0,-15,-6)
    turn = Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    inverse = turn.transposed()
    eye = inverse @ Vector((-56.75,14.4,13) if legacy else (-56.75,23.5,15.45))/.98
    forward = inverse @ Vector((1,0,0))
    up = inverse @ Vector((0,0,1))
    camera.location = eye
    camera.rotation_euler = Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    camera.data.type = 'PERSP'
    camera.data.sensor_fit = 'HORIZONTAL'
    camera.data.sensor_width = 36
    camera.data.lens = 18/tan(radians(38))


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Pulse studio')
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
            ('side',(25,124,-3),(25,0,-3),0,56),
            ('pickup',(75,62,13),(26,0,-2),46,None),
            ('play',None,None,0,None),
            ('previous-frame',None,None,0,None),
            ('front',(128,0,-3),(0,0,-3),0,51),
            ('rear',(-79,0,-3),(0,0,-3),0,51),
            ('hold',(-23,68,21),(23,0,-2),49,None),
            ('detail',(19,55,28),(25,0,1),62,None),
            ('pulse',(19,55,28),(25,0,1),62,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('previous-frame','play-pulse'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].location.x = -STROKE if active else 0
        level.default_value = 6.2 if active else 1.48
        if eye is None:
            pose_camera(cam,key=='previous-frame')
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
    objs[1].location.x = 0
    level.default_value = 3


def meter_uv(body,write=False):
    # UV0 remains the baked atlas. Every triangle of each bar cell carries a
    # single UV1 tag, so the shader never interpolates into the next row.
    mesh = body.data
    atlas = mesh.uv_layers[0]
    if write:
        assert len(mesh.uv_layers)==1
        mesh.uv_layers.new(name='MeterRows',do_init=False)
        mesh.uv_layers.active = atlas
        atlas.active_render = True
    assert len(mesh.uv_layers)==2
    cells = set()
    tags = mesh.uv_layers[1].data
    for p in mesh.polygons:
        target = (0.,0.)
        if mesh.materials[p.material_index].name=='Ion':
            x,y,z = body.matrix_world @ p.center
            col = round((x-27.99)/1.32)+4
            row = round((z+.3)/.435)
            assert 0<=col<len(HEIGHTS) and 0<=row<HEIGHTS[col] and y>5
            cells.add((col,row))
            target = ((row+.5)/7,.5)
        for idx in p.loop_indices:
            if write:
                tags[idx].uv = target
            assert all(abs(a-b)<1e-5 for a,b in zip(tags[idx].uv,target)), p.index
    assert len(cells)==sum(HEIGHTS),cells
    return dict(columns=HEIGHTS,cells=len(cells),channel=1)


def save_studio(objs):
    """Portable baked study, isolated from FBX and runtime UV1 animation."""
    sc = bpy.context.scene
    sc.world.color = (.044,.068,.115)
    for item in sc.objects:
        if item.type=='LIGHT' and item.data.type=='SUN':
            item.hide_render = True
            item.hide_viewport = True
    pose_camera(sc.camera,False)
    close = sc.camera.copy()
    close.data = sc.camera.data.copy()
    close.name = 'Cassette and slide'
    sc.collection.objects.link(close)
    forge.point_camera(close,(19,55,28),(25,0,1),62,None)
    sc.render.filepath = '//review/'
    # FMechanism stock primary. 60 Hz sampled at the nominal 100 ms
    # interval. The Unreal-only stepped meter stays at its preview level.
    sc.render.fps = 60
    sc.frame_start, sc.frame_end = 1, 24
    def smooth(a,b,t):
        x = min(1.,max(0.,(t-a)/(b-a)))
        return x*x*(3.-2.*x)
    for frame in range(1,25):
        age = min(1.,max(0.,(frame-8)/(.095*60)))
        objs[1].location.x = -STROKE*(smooth(0.,.27,age)-smooth(.34,1.,age))
        objs[1].keyframe_insert(data_path='location',index=0,frame=frame)
    sc.frame_set(1)
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Pulse.blend'),compress=True)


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
    # Prove the whole swept box is empty, then sample the exact surface.
    lo,hi = studio.bounds(action[0])
    lo[0] -= STROKE
    clearance = min(max(max(min(body[0][j][i] for j in tri)-hi[i],
                            lo[i]-max(body[0][j][i] for j in tri)) for i in range(3))
                    for tri in body[1])
    assert clearance>.02, ('Slide obstruction', clearance)
    for i in range(45):
        pts = [v-Vector((i*.05,0,0)) for v in action[0]]
        moving = BVHTree.FromPolygons(pts,action[1],all_triangles=True)
        assert not fixed.overlap(moving), ('Slide collision',i)
    front = max(v.x for v in body[0])
    lip = [v for v in body[0] if v.x>=front-.01]
    low,high = studio.bounds(lip)
    assert all(abs((low[i]+high[i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    grips = {}
    for key, point in [('rear',SOCKETS['grip_r']), ('world',SOCKETS['grip_l']), ('local',SUPPORT)]:
        hits = []
        for axis in ((0,1,0),(0,-1,0)) if key=='rear' else ((0,0,1),):
            direction = Vector(axis)
            hit = fixed.ray_cast(Vector(point)-direction*7,direction,10)[0]
            assert hit is not None, key
            hits.append(list(hit))
            print(key,hit,flush=True)
            assert (hit-Vector(point)).length<(2.5 if key=='rear' else 1), (key,hit)
        grips[key] = hits
    # Finger opening and viewfinder must remain open in both directions.
    assert not fixed.ray_cast(Vector((8,10,-8)),Vector((0,-1,0)),20)[0]
    for y in (-1,0,1):
        for z in (6.93,7.16,7.94):
            assert not fixed.ray_cast(Vector((-10,y,z)),Vector((1,0,0)),72)[0], (y,z)
    mesh = objs[0].data
    ion = [body[0][v] for p in mesh.polygons if mesh.materials[p.material_index].name=='Ion'
           for v in p.vertices]
    low_ion,high_ion = studio.bounds(ion)
    assert 21<low_ion[0]<23 and 33<high_ion[0]<35 and low_ion[1]>5
    return dict(meshes=report,shift_cm=[-STROKE,0],samples=45,swept_box=[lo,hi],
                clearance_cm=clearance,contacts=grips,ion=[low_ion,high_ion],lip=[low,high])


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
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'PulseBaked.blend'))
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
        render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'PulseSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    meter_uv(objs[0],write=True)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'PulseBaked.blend'),compress=True)
    render(objs,folder)
    save_studio(objs)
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
    # This body is asymmetric. Unreal reflects Y on import. Mirror the
    # Blender-space Y bounds and exchange the lower and upper endpoints.
    for lower,upper in rig['bounds'].values():
        lower[1],upper[1] = -upper[1],-lower[1]
    (ROOT/'rig.json').write_text(json.dumps(rig,indent=2,allow_nan=False))
    print('Pulse complete',flush=True)


if __name__=='__main__':
    main()
