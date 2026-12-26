"""Vortex r02. Run headless Blender with MA_ATELIER set to an isolated staging folder.
--study makes an unbaked fit study, --review renders the baked assembly,
--audit checks both exported FBXs. The default performs the full pipeline.
"""
import json
import os
import sys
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
NAME = 'Vortex158'
SUFFIXES = ('', '_Action')
STUDY = '--study' in sys.argv
ION = (1., .1912, .01764)
GLOW = 'ff8325'
Z = -.81
SOCKETS = dict(grip_r=(6,0,-9.5), grip_l=(21,0,-9.5), muzzle=(41.76,0,Z))
TRAVEL = 3.7
TILT, OFFSET = (-3.4,-12.5,13.), (6.8,8.2,-1.35)


def upholstery(material):
    # Project across the three rolled cushions as a single hide. Raise the
    # contact peaks and polish them slightly, leaving the creases matte.
    tree = material.node_tree
    nodes, links = tree.nodes, tree.links
    coord = next(n for n in nodes if n.type=='TEX_COORD').outputs['Object']
    shader = next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
    mapping = nodes.new('ShaderNodeMapping')
    mapping.inputs['Scale'].default_value = (1/15.,)*3
    mapping.inputs['Location'].default_value = (.57,.48,.54)
    links.new(coord,mapping.inputs['Vector'])
    hide = nodes.new('ShaderNodeTexImage')
    path = Path(__file__).parent/'Surfaces'/'Leather.png'
    hide.image = bpy.data.images.load(str(path),check_existing=True)
    if not hide.image.packed_file:
        hide.image.pack()
    hide.projection = 'BOX'
    hide.projection_blend = .22
    links.new(mapping.outputs['Vector'],hide.inputs['Vector'])
    gray = nodes.new('ShaderNodeRGBToBW')
    links.new(hide.outputs['Color'],gray.inputs[0])
    # The 5th and 95th percentile luminances of Leather.png in scene linear.
    def response(low,high):
        node = nodes.new('ShaderNodeMapRange')
        for key,value in zip(('From Min','From Max','To Min','To Max'),(.027,.125,low,high)):
            node.inputs[key].default_value = value
        links.new(gray.outputs[0],node.inputs['Value'])
        return node.outputs[0]
    base = shader.inputs['Base Color']
    tint = forge.make_mix_rgba(nodes,links,1.,base.links[0].from_socket,response(.54,1.23),'MULTIPLY')
    links.new(tint,base)
    links.new(response(.72,.49),shader.inputs['Roughness'])
    bump = next(n for n in nodes if n.type=='BUMP')
    bump.inputs['Strength'].default_value = .32
    bump.inputs['Distance'].default_value = .032
    links.new(response(0.,1.),bump.inputs['Height'])


def palette():
    forge.MAT_DEFS.update({
        'Saffron': ((.845,.339,.154),.46,.25,.415,(.83,.52,.34),2.1,(1,4,3),(0,0,0),0,.052,'paint'),
        'Tangerine': ((.756,.274,.115),.46,.255,.42,(.75,.49,.28),2.1,(2,5,3),(0,0,0),0,.064,'paint'),
        'Ivory': ((.995,.915,.763),.17,.21,.32,(.74,.52,.37),1.5,(1,4,3),(0,0,0),0,.021,'paint'),
        'Blueing': ((.209,.257,.339),.78,.22,.39,(.664,.411,.25),2.1,(1,5,3),(0,0,0),0,.072,'cast'),
        'Socket': ((.203,.199,.192),.72,.252,.42,(.63,.515,.38),2.7,(1,6,2),(0,0,0),0,.048,'cast'),
        'Titanium': ((.644,.628,.603),.91,.17,.247,(.78,.75,.66),1.8,(1,8,3),(0,0,0),0,.028,'metal'),
        'Gold': ((.854,.637,.385),.88,.164,.274,(.81,.704,.525),2.2,(1,6,6),(0,0,0),0,.029,'metal'),
        'Ink': ((.065,.053,.05),.02,.52,.64,(.16,.13,.09),2,(1,1,2),(0,0,0),0,.008,'grip'),
        'Pad': ((.206,.188,.178),.02,.52,.73,(.27,.23,.195),3.2,(4,2,3),(0,0,0),0,.045,'grip'),
    })
    mats = forge.build_procedural_materials(GLOW,.48)
    finish(mats['Saffron'],enamel=True,span=24.,offset=(.195,.43,.57),amount=.95)
    finish(mats['Tangerine'],enamel=True,span=18.,offset=(.67,.47,.56),amount=.85)
    finish(mats['Ivory'],enamel=True,span=15.,offset=(.27,.48,.3),amount=.64)
    finish(mats['Blueing'],span=16.,amount=.96)
    finish(mats['Socket'],span=22.,offset=(.67,.29,.31),amount=.78)
    finish(mats['Gold'],span=14.,amount=.64)
    # Lengthen the brushing along the stroke. The flutes and vent lips
    # keep their own burnished bevels under the directional steel texture.
    finish(mats['Titanium'],span=26.,amount=.52)
    tile = next(n for n in mats['Titanium'].node_tree.nodes if n.type=='TEX_IMAGE')
    mapping = tile.inputs['Vector'].links[0].from_node
    mapping.inputs['Scale'].default_value = (1/26.,1/9.,1/9.)
    upholstery(mats['Pad'])
    for key,color in [('Saffron',(.57,.33,.16)),('Tangerine',(.53,.24,.09)),
                      ('Blueing',(.59,.328,.132)),('Socket',(.36,.29,.22))]:
        studio.scuff(mats[key],color)
    return mats


def section(width, height, center=Z, power=.605, count=40):
    def signed(v):
        return (-1 if v < 0 else 1)*abs(v)**power
    return [(width*signed(cos(tau*i/count)), center+height*signed(sin(tau*i/count))) for i in range(count)]


def hollow(g, rings, mat, bevel=.058, segments=2):
    # A through bore with explicitly shaped inner, outer and end walls.
    bm = bmesh.new()
    loops = [[bm.verts.new((x,y,z)) for y,z in ring] for x,ring in rings]
    for i,new in enumerate(loops):
        prev = loops[i-1]
        for j in range(len(new)):
            bm.faces.new((prev[j-1],prev[j],new[j],new[j-1]))
    g.add_bm(bm,mat,bevel,segments)


def fastener(g, x, y, z, side, size=.36):
    g.cyl(x,y,z,.192,size,0,'Socket',axis='Y',n=12,bevel=.043,segs=1)
    g.cyl(x,y+side*.092,z,.106,.69*size,0,'Titanium',axis='Y',n=12,bevel=.037,segs=1)
    g.cyl(x,y+side*.147,z,.036,.382*size,0,'Ink',axis='Y',n=6,bevel=.012,segs=1)


def nose(b):
    # Chamfered octagonal opening with heat-blued cheeks, counterbored
    # screws and an actual dark tube deep enough for a grazing view.
    def octagon(w):
        pts = [(w*y,w*z) for y,z in [(1,0),(1,.601),(.601,1),(0,1),(-.601,1),(-1,.601),
                                    (-1,0),(-1,-.601),(-.601,-1),(0,-1),(.601,-1),(1,-.601)]]
        return [(y+(yn-y)*i/4,Z+z+(zn-z)*i/4)
                for (y,z),(yn,zn) in zip(pts,pts[1:]+pts[:1]) for i in range(4)]
    def round_bore(r):
        return section(r,r,power=1.,count=48)
    hollow(b,[(37.33,octagon(5.81)),(37.64,octagon(6.14)),(40.89,octagon(6.14)),
              (41.51,octagon(5.61)),(41.51,round_bore(4.58)),(41.154,round_bore(4.37)),
              (37.33,round_bore(4.37))],'Blueing',.112)
    b.cyl(41.1,0,Z,1.32,4.391,4.08,'Titanium',n=48,bevel=.08,segs=2)
    b.cyl(34.81,0,Z,13.37,4.26,3.84,'Ink',n=48,bevel=.09,segs=2)
    b.cyl(28.04,0,Z,.37,4.22,0,'Ink',n=32,bevel=.064)
    for s in (-1,1):
        for t in (-1,1):
            b.cyl(41.581,s*3.73,Z+t*3.73,.251,.465,0,'Socket',n=12,bevel=.065)
            b.cyl(41.706,s*3.73,Z+t*3.73,.089,.283,0,'Ink',n=6,bevel=.028)
        fastener(b,38.43,s*6.122,Z,s,.41)
    b.cyl(36.89,0,Z,1.74,5.721,4.23,'Socket',n=36,bevel=.132,segs=2)
    b.cyl(32.47,0,Z,9.12,5.03,4.16,'Socket',n=36,bevel=.08)
    # Copper upper cowl, with the two ivory stripes rolled over both shoulders.
    def arch(r):
        return [(r*cos(i*tau/64),Z+r*sin(i*tau/64)) for i in range(33)]
    def wrap(r):
        return arch(r)+list(reversed(arch(4.894)))
    b.loft_x([(27.98,wrap(6.12)),(28.48,wrap(6.168)),(35.54,wrap(6.168)),
              (36.37,wrap(5.718))],'Saffron',.145,3)
    for x in (30.14,32.41):
        ring = arch(6.199)+list(reversed(arch(6.127)))
        b.loft_x([(x,ring),(x+1.397,ring)],'Ivory',.019,1)
    for s in (-1,1):
        lower = [(28.05,-1.38),(34.93,-1.6),(35.69,-2.09),(35.59,-5.84),
                 (34.39,-5.12),(32.82,-4.85),(28.21,-4.76)]
        b.prism_xz(lower,s*4.24,s*5.37,'Tangerine',.205,3)
        fastener(b,33.99,s*5.368,-2.58,s,.328)
        for x in (28.69,35.49):
            fastener(b,x,s*6.128,.014,s,.284)
    b.box(32.29,0,-6.05,8.75,6.53,1.6,'Socket',.237,3)
    b.box(38.19,0,5.077,3.95,3.33,.79,'Socket',.18)
    b.box(37.457,0,5.362,2.159,1.32,.364,'Gold',.082)


def barrel(b,a):
    # All moving surfaces live in a closed annulus around the fixed piston.
    # The gold ring disappears into the collar at maximum compression.
    b.cyl(22.977,0,Z,10.46,3.925,0,'Socket',n=36,bevel=.09)
    b.cyl(19.97,0,Z,1.849,4.225,3.832,'Gold',n=40,bevel=.137,segs=2)
    for x in (18.62,21.19,22.57,23.69,24.86,26.05,27.24):
        b.cyl(x,0,Z,.39,4.191,3.87,'Titanium' if x>21 else 'Blueing',n=28,bevel=.077,segs=1)
    a.cyl(24.865,0,Z,5.43,4.944,4.389,'Socket',n=40,bevel=.082,segs=1)
    for x in (22.395,27.335):
        a.cyl(x,0,Z,.555,5.417,4.91,'Titanium',n=40,bevel=.099,segs=2)
    for i in range(28):
        angle = i*tau/28
        a.box(24.865,5.073*cos(angle),Z+5.073*sin(angle),4.31,.589,.913,
              'Titanium',.124,2,(angle,0,0))


def chassis(b):
    # Main pressure case, tapered between the shoulder plate and the annular seal.
    core = [(-4.09,4.61,4.48,-.56),(2.8,4.84,4.75,-.28),
            (11.48,4.91,5.06,-.33),(16.81,4.82,5.127,-.46),(18.04,4.491,4.69,-.72)]
    b.loft_x([(x,section(w,h,c)) for x,w,h,c in core],'Socket',.164,2)
    b.cyl(17.92,0,Z,.47,4.494,3.734,'Blueing',n=40,bevel=.112)
    b.prism_xz([(5.,-3.86),(17.6,-4.25),(18.4,-5.9),(17.7,-6.52),(12.84,-6.52),
                (11.44,-5.37),(4.91,-4.94)],-3.29,3.29,'Socket',.212)
    # Two swept ceramic cheeks and four inset louvers per side.
    top = [(-2.88,.46),(-2.55,1.88),(3.25,3.47),(9.35,4.51),(16.19,5.05),
           (17.13,3.97),(16.85,3.62),(14.58,3.47),(14.24,3.06),(17.81,.44),
           (17.79,-.93),(15.66,-1.87),(14.96,-1.67),(12.31,.737),(8.23,1.69),(.91,.724)]
    lower = [(2.76,.39),(5.47,-3.81),(12.39,-4.25),(13.96,-5.75),
             (17.82,-5.75),(17.96,-5.36),(14.24,-2.93),(6.65,-2.72),(4.24,.388)]
    bed = [(1.26,.48),(7.48,1.32),(14.28,.65),(16.62,-1.54),(17.43,-5.14),
           (13.91,-5.36),(11.91,-4.06),(5.63,-3.85)]
    for s in (-1,1):
        b.prism_xz(bed,s*2.47,s*5.05,'Blueing',.16)
        start = len(b.v)
        b.prism_xz(top,s*2.421,s*5.427,'Saffron',.213,3)
        for i in range(start,len(b.v)):
            x,y,z = b.v[i]
            b.v[i] = (x,y-s*.39*max(0,z-2.29),z)
        start = len(b.v)
        b.prism_xz(lower,s*2.61,s*5.319,'Tangerine',.158,3)
        for i in range(start,len(b.v)):
            x,y,z = b.v[i]
            b.v[i] = (x,y-s*.078*max(0,-z-3.38),z)
        for i in range(4):
            x = 4.57+i*2.121
            vent = [(x,.04),(x+1.356,.04),(x+3.49,-2.525),(x+2.12,-2.525)]
            b.prism_xz(vent,s*4.92,s*5.168,'Titanium',.071,2)
            inner = [(x+.185,-.084),(x+1.306,-.084),(x+3.265,-2.412),(x+2.161,-2.412)]
            b.prism_xz(inner,s*5.124,s*5.217,'Ink',.036,1)
        fastener(b,16.31,s*5.425,-.255,s,.475)
        fastener(b,-1.39,s*5.401,1.372,s,.397)
        fastener(b,15.321,s*5.221,-4.763,s,.387)
        b.prism_xz([(-3.19,-.087),(.943,-.024),(1.71,-.82),(.113,-2.848),(-3.11,-2.856)],
                   s*3.18,s*4.943,'Socket',.136)
        b.cyl(3.66,s*3.92,3.377,2.21,.668,0,'Socket',n=16,bevel=.107)
    # Compound roof joins the sloping panels. One real gap under the bridge.
    b.loft_x([(x,section(w,h,c,power=.74,count=32)) for x,w,h,c in
              ((-2.43,4.13,.72,1.47),(3.51,4.31,1.25,2.43),
               (9.22,4.53,1.56,3.116),(15.86,4.84,1.65,3.412),
               (16.81,4.11,1.032,3.359))],'Saffron',.124,2)
    bridge = [(-3.67,1.727),(3.925,6.09),(4.94,6.31),(19.49,6.31),(22.52,4.813),
              (27.887,4.813),(28.36,5.72),(23.21,5.79),(20.,7.61),(4.37,7.61),
              (3.41,7.43),(-3.94,3.23)]
    b.prism_xz(bridge,-1.617,1.617,'Socket',.243,3)
    b.box(12.28,0,7.555,13.89,2.382,.258,'Blueing',.099,2)
    b.box(8.72,0,6.996,2.01,3.768,1.681,'Socket',.2,3)
    for s in (-1,1):
        fastener(b,8.623,s*1.863,7.017,s,.45)
        fastener(b,19.568,s*1.593,6.873,s,.36)


def butt(b):
    # Upholstered back with three separate, softly rolled pressure zones.
    plates = [(-7.37,4.47,5.42),(-6.98,4.93,5.94),
              (-5.82,5.29,6.17),(-3.14,5.29,6.17),(-2.33,4.79,5.68)]
    b.loft_x([(x,section(w,h,-.616,.69)) for x,w,h in plates],'Pad',.221,3)
    for x in (-5.916,-3.88):
        outer = section(5.321,6.205,-.616,.69)
        inner = section(5.09,5.98,-.616,.69)
        hollow(b,[(x-.081,outer),(x+.081,outer),(x+.081,inner),(x-.081,inner)],'Ink',.043,1)
    b.loft_x([(x,section(w,h,-.538,.616)) for x,w,h in
              ((-7.778,4.116,5.036),(-7.322,4.526,5.493),(-6.863,4.67,5.625))],'Socket',.143)
    for i in range(3):
        z = -4.546+i*2.417
        w = (3.418,3.976,3.853)[i]
        b.loft_x([(x,section(w*width,height,z,.625,32)) for x,width,height in
                  ((-8.887,.874,.766),(-8.664,.978,1.024),(-8.265,1.,1.208),(-7.416,1.,1.208))],
                 'Pad',.132,2)
    b.box(-7.811,0,2.934,.551,6.165,2.357,'Ink',.214,3)
    b.box(-8.093,0,2.934,.226,5.847,2.073,'Socket',.111,2)
    for i in (-1,0,1):
        # One status glyph, formed by three amber ceramic slashes.
        b.box(-8.226,i*1.382,2.93,.156,.553,1.764,'Ink',.066,2,(.658,0,0))
        b.box(-8.326,i*1.382,2.93,.142,.357,1.492,'Ion',.065,3,(.658,0,0))


def handles(b):
    # The bridge is fixed below the collar, independently of recoil.
    b.prism_xz([(14.67,-5.54),(17.63,-5.699),(18.49,-6.589),(28.44,-6.589),
                (29.66,-5.552),(33.08,-5.486),(32.47,-7.299),
                (18.02,-7.606),(15.4,-6.61)],-2.31,2.31,'Socket',.199,3)
    b.cyl(21.,0,-11.559,8.711,1.943,0,'Socket',n=20,axis='Z',bevel=.194,segs=2)
    for i in range(5):
        b.cyl(21.,0,-8.167-i*1.51,1.47,2.17,0,'BlackRubber',n=20,axis='Z',bevel=.146,segs=2)
    b.cyl(21.,0,-15.72,.78,2.23,0,'Socket',n=20,axis='Z',bevel=.183,segs=2)
    b.cyl(21.,0,-16.07,.144,1.58,1.32,'Titanium',n=20,axis='Z',bevel=.046)
    # Rubber thumb ledge under the shoulder pad, supported by the lower cheek.
    b.prism_xz([(-3.257,-3.559),(4.237,-3.644),(4.61,-4.552),(3.487,-5.746),
                (-2.574,-5.746),(-3.411,-5.082)],-4.272,4.272,'Socket',.33,3)
    b.box(.324,0,-5.743,5.86,8.889,.54,'Pad',.164,2)
    # The raked rear post follows the heavy-launcher wrist.
    b.prism_xz([(5.61,-4.27),(9.94,-4.27),(8.18,-10.16),(6.99,-15.16),
                (2.75,-15.16),(3.79,-9.5)],-1.78,1.78,'Socket',.42,3)
    b.prism_xz([(10.94,-4.84),(11.56,-4.84),(11.18,-6.51),(11.82,-7.36),
                (11.31,-7.35),(10.59,-6.67)],-.53,.53,'Titanium',.104,2)
    for i in range(5):
        h = -6.37-1.745*i
        b.box(6+(h+9.5)*.265,0,h,4.55,4.01,1.86,'BlackRubber',.32,3,(0,.261,0))
    b.box(4.63,0,-15.1,4.77,4.12,.9,'Socket',.213,3,(0,.113,0))


def make_meshes():
    b,a = forge.GeoBuilder(),forge.GeoBuilder()
    nose(b)
    barrel(b,a)
    chassis(b)
    butt(b)
    handles(b)
    mats = palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),SUFFIXES)]


def camera(cam,legacy=False):
    # Invert the Arena stable framing into Blender's right-handed space.
    pitch,yaw,roll = (-4.5,-4,-11) if legacy else (2+TILT[0],-5.5+TILT[1],-15+TILT[2])
    offset = (5.55,-1.8,-1.35) if legacy else OFFSET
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
    sc.world = bpy.data.worlds.new('Vortex studio')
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
        light.rotation_euler = (Vector((17,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam = sc.camera = bpy.context.object
    cam.data.clip_start = .1
    sc.render.resolution_percentage = 100
    sc.render.resolution_x,sc.render.resolution_y = 1280,720
    emission = next(n for n in bpy.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    level = emission.inputs['Emission Strength']
    for key,eye,target,lens,scale in [
            ('play',None,None,0,None), ('side',(17,124,-4),(17,0,-4),0,57),
            ('pickup',(-38,67,26),(15,0,-3),48,None), ('play-load',None,None,0,None),
            ('rear',(-79,0,-4),(0,0,-4),0,47), ('front',(128,0,-4),(0,0,-4),0,47),
            ('legacy',None,None,0,None), ('load',(17,124,-4),(17,0,-4),0,57),
            ('detail',(-31,19,8),(0,0,0),46,None),
            ('hold',(71,69,13),(20,0,-4),47,None), ('play-sun',None,None,0,None)]:
        if STUDY and key not in ('side','pickup','play','load','front','rear'):
            continue
        active = key.endswith('load')
        objs[1].location.x = -TRAVEL if active else 0.
        level.default_value = 1.36 if active else .72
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
    objs[1].location.x = 0.


def connected(faces,pts,tree):
    # Each beveled casting must be free of self-intersections. Intended
    # mechanical joints between separate castings must leave no floating pieces.
    roots = list(range(len(pts)))

    def find(i):
        while roots[i]!=i:
            roots[i] = roots[roots[i]]
            i = roots[i]
        return i

    for i,j,k in faces:
        roots[find(i)] = find(j)
        roots[find(i)] = find(k)
    joints = tree.overlap(tree)
    for i,j in joints:
        if i<j and find(faces[i][0])==find(faces[j][0]):
            assert not set(faces[i]).isdisjoint(faces[j]),('self-crossing',i,j)
    for i,j in joints:
        roots[find(faces[i][0])] = find(faces[j][0])
    assert len({find(i) for i in range(len(pts))})==1, 'Detached part'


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
            assert len(faces)==len(mesh.polygons) and len(mesh.uv_layers)==1
            assert all(-.001<=u<=1.001 for l in mesh.uv_layers.active.data for u in l.uv)
            assert mats==['Chassis_'+NAME]+(['Ion'] if obj==objs[0] else []),mats
        pieces.append((pts,faces))
    body,collar = pieces
    fixed = BVHTree.FromPolygons(*body,all_triangles=True)
    connected(body[1],body[0],fixed)
    connected(collar[1],collar[0],BVHTree.FromPolygons(*collar,all_triangles=True))
    grips = {}
    for key in ('grip_r','grip_l'):
        p = Vector(SOCKETS[key])
        grips[key] = []
        for side in (-1,1):
            direction = Vector((0,side,0))
            hit = fixed.ray_cast(p-direction*7,direction,10)[0]
            assert hit is not None and 1.62<(hit-p).length<2.5,(key,hit)
            grips[key].append(list(hit))
    lip = [v for v in body[0] if v.x>41.759]
    tip = Vector(SOCKETS['muzzle'])
    assert lip and max(v.x for v in body[0])<41.761
    assert ((sum(lip,Vector())/len(lip))-tip).length < .01
    for i in range(64):
        a = tau*i/64
        for radius in (0.,2.65,3.74):
            ray = tip+Vector((.25,radius*cos(a),radius*sin(a)))
            end = fixed.ray_cast(ray,Vector((-1,0,0)),16)[0]
            assert end and end.x<28.3,end
    ion = [body[0][j] for p in objs[0].data.polygons
           if objs[0].data.materials[p.material_index].name=='Ion' for j in p.vertices]
    assert ion and all(-8.41<p.x<-8.21 for p in ion)
    assert all(any(abs(v.y-i*1.382)<.45 for v in ion) for i in (-1,0,1))
    # The swept annulus is also clear between sampled axial positions.
    radial = [Vector((p.y,p.z-Z)).length for p in collar[0]]
    assert min(radial)>4.37 and max(radial)<5.45
    samples = 121 if not STUDY else 11
    for i in range(samples):
        shift = Vector((-TRAVEL*i/(samples-1),0,0))
        mobile = [v+shift for v in collar[0]]
        moving = BVHTree.FromPolygons(mobile,collar[1],all_triangles=True)
        hits = fixed.overlap(moving)
        if hits:
            a,c = hits[0]
            raise AssertionError(('body contact',i,len(hits),body[0][body[1][a][0]],mobile[collar[1][c][0]]))
    return dict(meshes=report,contacts=grips,ion=studio.bounds(ion),samples=samples,
                radial_cm=[min(radial),max(radial)],travel_cm=TRAVEL,lip=studio.bounds(lip))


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
    report['atlas_gaps_px'] = studio.atlas_gap(objs)
    (ROOT/'roundtrip.json').write_text(json.dumps(report,indent=2))
    return report


def main():
    folder = ROOT/('study' if STUDY else 'review')
    if '--audit' in sys.argv:
        audit()
        return
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'VortexBaked.blend'))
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
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VortexStudy.blend'),compress=True)
        render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    print('Pairwise spacing',studio.atlas_gap(objs),flush=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VortexSource.blend'),compress=True)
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
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VortexBaked.blend'),compress=True)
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
    print('Vortex complete',flush=True)


if __name__=='__main__':
    main()
