"""Build Chime r01 in background Blender with MA_ATELIER set outside Content.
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
from Vortex158 import connected

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Chime158'
STUDY = '--study' in sys.argv
ION=(.1,1.,.62)
GLOW='59ffce'
SOCKETS=dict(grip_r=(1,0,-8),grip_l=(19,0,-4.5),muzzle=(40,.24,1.63))
HINGE=Vector((12.8,-1.94,4.47))
TILE=Vector((-8.31,2.26,2.37))
TILT=radians(24.)
SIDE=2.83
SUFFIXES=('_Open','_Action','_Mag')


def palette():
    forge.MAT_DEFS.update({
        'Ash': ((.827,.801,.747),.18,.246,.429,(.93,.91,.89),4.3,(2,1,2),(0,0,0),0,.053,'paint'),
        'Orange': ((.951,.453,.119),.17,.254,.392,(.98,.6,.2),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Ash','Orange','Char','Coal','Satin'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=.76
    return mats


def hinge(weight):
    # Blender +Y is Unreal -Y. Open towards the far edge.
    return Matrix.Translation(HINGE)@Matrix.Rotation(radians(37.*weight),4,'X')@Matrix.Translation(-HINGE)


def lid(a):
    a.cyl(12.8,-1.94,4.47,8.76,.322,mat='Satin',n=24,bevel=.067,segs=2)
    a.box(12.8,-.036,4.48,8.496,3.818,.543,'Coal',.173,3)
    a.box(12.8,.296,4.721,7.927,2.716,.274,'Char',.13,2)
    a.box(12.624,.208,4.845,4.876,1.063,.163,'Black',.074,2)
    a.box(12.624,.208,4.918,4.38,.74,.097,'Gunmetal',.042,2)
    for x in (9.27,16.33):
        a.cyl(x,.18,4.86,.12,.276,mat='DarkSteel',axis='Z',n=16,bevel=.042)
        a.bolt(x,.18,4.916,.137,.113,'Z','Black')
    for i in range(16):
        a.box(9.91+.387*i,1.691,4.746,.177,.524,.314,'DarkSteel',.074,2)


def powertrain(b):
    b.prism_xz([(-4.23,-1.93),(19.45,-1.93),(20.72,1.78),(19.36,3.141),(-5.82,3.141)],
               -2.086,2.086,'Char',.257,3)
    b.box(12.8,0,3.064,9.71,4.108,.588,'Black',.141,2)
    b.cyl(12.8,-.48,3.238,9.32,.748,mat='Gunmetal',n=24,bevel=.111)
    b.cyl(12.8,.78,3.32,9.28,.419,mat='Satin',n=20,bevel=.075)
    for x in (8.045,17.555):
        b.box(x,0,3.581,.549,4.186,1.681,'Coal',.119,2)
        b.cyl(x,-1.94,4.47,.552,.468,.182,mat='Gunmetal',n=24,bevel=.075)
    for y in (-1.838,1.838):
        b.box(12.8,y,3.29,9.61,.63,1.347,'Coal',.117)
    b.prism_xz([(-7.748,-.721),(7.831,-.721),(8.168,2.031),(8.168,4.124),
                (7.59,4.446),(-8.425,4.446)],-2.167,2.167,'Coal',.291,3)
    # Continuous upper rail and a single unobstructed rear aperture.
    b.box(3.39,0,4.424,8.43,2.513,.524,'Gunmetal',.131,2)
    for j in range(14):
        b.box(-.446+.588*j,0,4.738,.366,2.584,.482,'Char',.091,1)
    b.box(3.616,0,5.069,5.682,3.629,.814,'DarkSteel',.22,3)
    b.box(3.616,0,5.498,4.971,3.472,.686,'Coal',.196,3)
    for s in (-1,1):
        b.box(3.615,1.78*s,5.156,5.354,.581,.727,'Char',.155)
        for x in (1.88,5.354):
            fastener(b,x,2.079*s,5.158,.275)
    b.cyl(3.642,0,7.622,1.748,2.268,1.902,'DarkSteel',n=48,bevel=.08,segs=2)
    for x in (2.836,4.446):
        b.cyl(x,0,7.622,.314,2.319,1.95,'Char',n=48,bevel=.064)
    b.box(3.43,0,5.968,.462,.146,.813,'Black',.061)
    b.box(3.425,0,6.338,.478,.152,.154,'Orange',.052)
    for s in (-1,1):
        b.prism_xz([(-5.797,-.879),(15.532,-.879),(17.71,1.118),(16.868,1.579),
                    (-5.592,1.579)],2.057*s,2.328*s,'Char',.095,2)
        b.box(1.139,2.175*s,1.92,13.556,.319,.801,'Black',.105)
        for x,w in [(-3.479,1.104),(-1.771,1.51),(2.294,5.791)]:
            b.prism_xz([(x-.476*w-.232,1.67),(x+.476*w-.232,1.67),
                        (x+.476*w+.232,2.227),(x-.476*w+.232,2.227)],
                       2.252*s,2.406*s,'Orange',.049,2)
        b.box(4.176,2.297*s,-.289,2.535,.393,.684,'Coal',.143,2,(0,-.32,0))
        b.cyl(5.13,2.478*s,.014,.417,.451,mat='DarkSteel',axis='Y',n=24,bevel=.086)
        for x in (1.067,7.368,15.41):
            fastener(b,x,s*2.325,.199,.301)


def furniture(b):
    # Sloping cheek over a negative-space stock, with a ribbed heel.
    b.prism_xz([(-12.453,-.494),(-1.754,-1.35),(.58,2.658),(-4.13,4.279),
                (-6.69,4.815),(-10.776,4.815),(-12.476,3.382)],-2.252,2.252,'Char',.346,3)
    b.prism_xz([(-12.587,3.591),(-10.38,2.965),(-7.513,-.24),(-9.316,-.771),(-10.166,-5.188),
                (-12.53,-5.664)],-2.083,2.083,'Coal',.257,3)
    b.prism_xz([(-13.315,2.71),(-12.298,3.916),(-11.943,-5.37),(-12.877,-5.889),(-13.316,-5.66)],
               -2.232,2.232,'BlackRubber',.191,3)
    for j in range(12):
        b.box(-13.287,0,2.297-j*.639,.265,3.578,.394,'Black',.101,2,(.143,0,0))
    b.box(-8.064,0,4.719,4.944,3.639,.488,'Coal',.183,2)
    b.box(-7.519,0,4.95,3.752,2.844,.183,'Black',.083,2)
    b.box(-8.179,-2.255,2.308,4.713,.28,3.641,'Coal',.139)
    for i in range(7):
        b.box(-9.613+i*.464,-2.41,2.166,.289,.177,2.112,'Black',.078,2,(0,.21,0))
    # A recessed status tile facing the player. UV1 is reserved for the two glyphs.
    R=Matrix.Rotation(TILT,3,'Z')
    for y,w,d,mat,edge in [(-.238,4.294,1.89,'Coal',.321),(.679,3.798,.416,'Satin',.137),
                           (.829,3.578,.377,'Black',.152),(.994,SIDE,.205,'Ion',0.)]:
        b.box(*(TILE+R@Vector((0,y,0))),w,d,w,mat,edge,3,(0,0,TILT))
    for s in (-1,1):
        fastener(b,-11.71,2.098*s,-3.848,.296)


def handle(b):
    b.prism_xz([(-.696,-.92),(5.003,-1.205),(3.04,-6.004),(1.226,-12.21),(-3.308,-12.21),
                (-.683,-4.295)],-1.67,1.67,'Coal',.304,3)
    b.prism_xz([(-.795,-4.292),(3.586,-4.292),(1.177,-12.89),(-3.483,-12.89)],
               -1.824,1.824,'BlackRubber',.355,3)
    for s in (-1,1):
        b.prism_xz([(-.676,-5.01),(3.108,-5.01),(1.063,-12.091),(-2.633,-12.091)],
                   1.761*s,1.938*s,'Char',.07,2)
        for j in range(16):
            b.box(1.063-.116*j,1.954*s,-5.614-.392*j,2.766,.147,.271,'Coal',.057,1,(0,.166,0))
    b.box(-1.026,0,-12.565,5.181,4.134,.983,'Coal',.246,3,(0,.064,0))
    for i in range(12):
        b.box(3.444-.147*i,0,-4.744-.531*i,.439,3.27,.32,'Coal',.116,2)
    b.prism_xz([(2.866,-5.231),(7.037,-5.231),(8.132,-4.12),(8.132,-1.471),
                (7.421,-1.471),(7.421,-3.827),(6.735,-4.586),(2.937,-4.586)],-.872,.872,'Coal',.129,2)
    b.prism_xz([(4.779,-1.322),(5.941,-1.229),(5.926,-2.132),(5.491,-3.318),(4.578,-3.796),
                (5.035,-2.626)],-.398,.398,'Gunmetal',.107,2)

def feed(b,m):
    # Straight extraction for the first 6 cm. Only the exterior floorplate has rake.
    for x in (8.098,14.702):
        b.box(x,0,-2.675,.886,4.783,2.582,'Coal',.167,2)
    for s in (-1,1):
        b.box(11.4,2.064*s,-2.676,7.274,.627,2.491,'Char',.162,2)
        b.box(11.4,2.364*s,-3.683,6.69,.225,.322,'Coal',.083)
        b.box(11.4,2.382*s,-2.448,4.213,.228,.591,'DarkSteel',.095)
        for j in range(6):
            b.box(10.315+.427*j,2.501*s,-2.441,.251,.113,.383,'Char',.046,1)
    m.box(11.4,0,-7.57,5.388,3.151,10.896,'Coal',.269,3)
    for s in (-1,1):
        m.box(11.4,1.562*s,-8.371,4.775,.277,8.383,'Char',.127,2)
        for x in (10.445,12.355):
            m.box(x,1.712*s,-8.173,.704,.195,7.268,'Coal',.091,2)
            m.box(x,1.825*s,-8.146,.432,.085,6.911,'Black',.033,1)
        for j in range(4):
            m.box(9.117,1.682*s,-10.401+.619*j,.516,.123,.252,'DarkSteel',.051)
        fastener(m,13.173,1.736*s,-11.871,.206)
    m.box(11.397,0,-12.962,5.759,3.755,.943,'DarkSteel',.22,3,(0,-.085,0))
    m.box(11.419,0,-13.386,5.374,3.456,.369,'BlackRubber',.134,2,(0,-.085,0))


def fore(b):
    b.prism_xz([(14.901,-1.851),(16.994,-3.376),(31.835,-3.376),(34.883,-.828),
                (34.883,2.699),(33.61,3.571),(18.177,3.571),(15.343,2.283)],
               -1.984,1.984,'Coal',.295,3)
    b.prism_xz([(15.422,-2.353),(17.349,-4.744),(29.901,-4.744),(32.541,-2.406)],
               -2.149,2.149,'BlackRubber',.322,3)
    for s in (-1,1):
        b.prism_xz([(14.786,-2.577),(17.146,-3.731),(24.706,-3.731),(25.845,1.007),
                    (16.197,1.007),(14.786,-.547)],1.842*s,2.488*s,'Char',.196,3)
        b.prism_xz([(15.42,-2.121),(17.193,-3.161),(23.968,-3.161),(25.092,.517),
                    (16.426,.517),(15.42,-.604)],2.341*s,2.697*s,'Coal',.151,2)
        for i in range(10):
            b.box(17.226+.679*i,2.702*s,-1.321,.324,.178,2.813,'Char',.078,2,(0,.269,0))
        for x in (27.936,31.929):
            for z in (.967,-.984):
                b.box(x,2.011*s,z,3.596,.347,1.218,'Char',.152)
                b.box(x,2.193*s,z,3.169,.187,.897,'Black',.075)
                b.box(x,2.278*s,z+.284,2.613,.087,.142,'Gunmetal',.036,1)
        b.box(24.34,2.073*s,2.591,18.283,.246,.446,'DarkSteel',.092)
        fastener(b,33.718,1.967*s,1.927,.28)
    for i in range(14):
        b.box(18.216+i*.826,0,-4.648,.472,3.825,.331,'Coal',.136,2)
    # Thin ash alloy bridge with two trusses and a real daylight opening.
    b.prism_xz([(13.67,2.832),(18.018,2.832),(21.167,4.888),(31.605,4.888),
                (33.199,3.166),(34.375,3.166),(32.018,5.772),(20.923,5.772),
                (17.819,3.639),(14.36,3.639)],-2.266,2.266,'Ash',.104,2)
    for x in (21.626,29.388):
        b.prism_xz([(x,3.281),(x+.826,3.281),(x+2.113,5.119),(x+1.315,5.119)],
                   -1.952,1.952,'Ash',.098)
    for x in (21.813,31.775):
        for s in (-1,1):
            fastener(b,x,2.262*s,5.328,.241)
    b.box(26.343,0,5.732,11.456,2.456,.301,'DarkSteel',.117)
    for i in range(14):
        b.box(21.581+i*.73,0,5.936,.426,2.457,.257,'Char',.097)
    b.prism_xz([(30.573,5.767),(30.945,6.516),(32.127,6.516),(32.295,5.297)],
               -.693,.693,'Coal',.13)
    b.box(31.575,0,6.643,.422,.19,.613,'Char',.078)
    b.cyl(34.797,-.24,1.63,2.004,1.845,.891,'Gunmetal',n=36,bevel=.133,segs=2)
    b.cyl(36.729,-.24,1.63,4.14,1.17,.766,'Coal',n=36,bevel=.088,segs=2)
    b.cyl(38.337,-.24,1.63,3.326,1.36,.838,'DarkSteel',n=36,bevel=.107,segs=2)
    for i in range(8):
        b.arc_band(38.329,-.24,1.63,2.592,1.31,1.465,45*i-12,45*i+12,'Black',n=5,bevel=.058)


def make_meshes():
    receiver,cover,mag=[forge.GeoBuilder() for _ in SUFFIXES]
    powertrain(receiver)
    furniture(receiver)
    handle(receiver)
    fore(receiver)
    feed(receiver,mag)
    lid(cover)
    mats=palette()
    objs=[g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((receiver,cover,mag),SUFFIXES)]
    me=objs[0].data
    for p in me.polygons:
        if me.materials[p.material_index].name=='Ion' and p.normal.y<.89:
            p.material_index=me.materials.find('Coal')
    return objs


def camera_basis(alternate=True):
    pitch,yaw,roll=(-3.15,-15.,-10.) if alternate else (2.15,-4.,-7.)
    turn=Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @ Matrix.Rotation(radians(roll),3,'X')
    mount=Vector((56.,-19.35,-11.65)) if alternate else Vector((56.,-22.75,-11.65))
    inverse=turn.transposed()
    return inverse@(-mount)/.95,inverse@Vector((1,0,0)),inverse@Vector((0,0,1))


def pose_camera(camera,alternate=False):
    eye,forward,up=camera_basis(alternate)
    camera.location=eye
    camera.rotation_euler=Matrix((forward.cross(up),up,-forward)).transposed().to_euler()
    camera.data.type='PERSP'
    camera.data.sensor_fit='HORIZONTAL'
    camera.data.sensor_width=36
    camera.data.lens=18/tan(radians(36.5))


def tile_preview():
    mat=bpy.data.materials['Ion']
    nt=mat.node_tree
    uv=nt.nodes.new('ShaderNodeUVMap')
    uv.uv_map='MedicTile'
    xy=nt.nodes.new('ShaderNodeSeparateXYZ')
    nt.links.new(uv.outputs[0],xy.inputs[0])
    def math(op,*args):
        n=nt.nodes.new('ShaderNodeMath')
        n.operation=op
        for i,arg in enumerate(args):
            if isinstance(arg,float):n.inputs[i].default_value=arg
            else:nt.links.new(arg,n.inputs[i])
        return n.outputs[0]
    def color(a,b,f):
        n=nt.nodes.new('ShaderNodeMixRGB')
        nt.links.new(f,n.inputs[0])
        for i,v in enumerate((a,b)):
            if isinstance(v,tuple):n.inputs[i+1].default_value=(*v,1)
            else:nt.links.new(v,n.inputs[i+1])
        return n.outputs[0]
    x,y=[math('ABSOLUTE',math('SUBTRACT',xy.outputs[i],.5)) for i in (0,1)]
    arm=math('LESS_THAN',math('MINIMUM',x,y),.093)
    extent=math('MAXIMUM',x,y)
    cross=math('MULTIPLY',arm,math('LESS_THAN',extent,.335))
    line=math('ABSOLUTE',math('SUBTRACT',math('ADD',xy.outputs[0],xy.outputs[1]),1.))
    slash=math('MULTIPLY',math('LESS_THAN',line,.081),math('LESS_THAN',extent,.372))
    back=(.004,.019,.021)
    light=color(back,ION,cross)
    spent=color(back,(.955,.209,.038),slash)
    state=nt.nodes.new('ShaderNodeValue')
    state.name='UtilitySpent'
    tint=color(light,spent,state.outputs[0])
    shader=next(n for n in nt.nodes if n.type=='BSDF_PRINCIPLED')
    for label in ('Emission Color','Base Color'):
        nt.links.new(tint,shader.inputs[label])
    return state.outputs[0]


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Chime studio')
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
    if not objs[0].data.uv_layers:
        objs[0].data.uv_layers.new(name='Study')
        display(objs[0],True)
    spent=tile_preview()
    for key,eye,target,lens,scale in [
            ('side',(13.28,145,-2),(13.28,0,-2),0,59),
            ('pickup',(-31,63,19),(9,0,-3.7),42,None),
            ('play',None,None,0,None),('legacy',None,None,0,None),
            ('front',(128,0,-6),(0,0,-3.3),0,47),
            ('rear',(-79,0,-1),(0,0,-1),0,47),
            ('opposite',(13.28,-140,-2),(13.28,0,-2),0,59),
            ('glance',(-54,29,13),(9,0,-1),40,None),
            ('detail',(-6,22,22),(12,0,4),51,None),
            ('reload',(-12,42,10),(12,0,-6),43,None),
            ('pulse',(-6,22,22),(12,0,4),51,None),
            ('play-pulse',None,None,0,None),('play-sun',None,None,0,None)]:
        if STUDY and key in ('glance','opposite','play-pulse','play-sun'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = hinge(1. if active else 0.)
        if len(objs)>2:objs[2].matrix_world=mag_pose(.262,True) if key=='reload' else Matrix.Identity(4)
        spent.default_value=float(key in ('glance','play-pulse'))
        level.default_value = 1.6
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


def display(body,write=False):
    me=body.data
    if write:
        layer=me.uv_layers.new(name='MedicTile',do_init=False)
        me.uv_layers.active=me.uv_layers[0]
        me.uv_layers[0].active_render=True
    assert len(me.uv_layers)==2
    tile=me.uv_layers[1]
    corners=set()
    for p in me.polygons:
        lit=me.materials[p.material_index].name.partition('.')[0]=='Ion'
        for i in p.loop_indices:
            coord=(0.,0.)
            if lit:
                q=Matrix.Rotation(-TILT,3,'Z')@(body.matrix_world@me.vertices[me.loops[i].vertex_index].co-TILE)
                coord=(round(.5-q.x/SIDE),round(.5-q.z/SIDE))
                assert abs(abs(q.x)-SIDE/2)<.001 and abs(abs(q.z)-SIDE/2)<.001
                corners.add(coord)
            if write:tile.data[i].uv=coord
            else:assert (tile.data[i].uv-Vector(coord)).length<.001
    assert corners=={(0,0),(1,0),(0,1),(1,1)}


def assembly(objs):
    # Join copies so the seated model and split versions share every UV,
    # exact transform, weighting and triangle. Nothing is baked twice.
    bpy.ops.object.select_all(action='DESELECT')
    for i in (2,0):
        copy=objs[i].copy()
        copy.data=objs[i].data.copy()
        bpy.context.collection.objects.link(copy)
        copy.select_set(True)
    bpy.context.view_layer.objects.active=copy
    bpy.ops.object.join()
    copy.name=copy.data.name='SM_'+NAME
    copy.hide_render=True
    copy.hide_set(True)
    return copy


def mag_pose(t,held):
    # Reproduce the split seating and transport paths in ArenaReloadMotion.
    def ramp(a,b):
        v=min(1.,max(0.,(t-a)/(b-a)))
        return v*v*(3.-2.*v)
    def turn(p,y,r):
        return Matrix.Rotation(radians(-y),4,'Z')@Matrix.Rotation(radians(-p),4,'Y')@Matrix.Rotation(radians(r),4,'X')
    grip=Vector((11.4,1,-9.3))
    slide=ramp(.16,.255)-ramp(.535,.64)
    away=ramp(.255,.345)-ramp(.38,.535)
    rest=Vector((2,17,-27)) if held else turn(9,-27+4*(ramp(.17,.27)-ramp(.27,.47)),48).inverted()@Vector((0,17,-43))
    at=(grip+Vector((0,0,-6*slide))).lerp(rest,away)
    return Matrix.Translation(at)@turn(-12*away,8*away,15*away)@Matrix.Translation(-grip)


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
            assert all(abs((mesh.uv_layers[0].data[t.loops[1]].uv-mesh.uv_layers[0].data[t.loops[0]].uv).cross(
                mesh.uv_layers[0].data[t.loops[2]].uv-mesh.uv_layers[0].data[t.loops[0]].uv))>1e-12
                       for t in mesh.loop_triangles)
            assert all(-.001<=u<=1.001 for l in mesh.uv_layers.active.data for u in l.uv)
            expected = ['Chassis_'+NAME]+(['Ion'] if obj in (objs[0],objs[-1]) else [])
            assert sorted(mats)==expected, mats
        report[obj.name] = dict(triangles=len(faces),bounds=studio.bounds(pts),slots=mats,
                                min_edge_cm=shortest,min_area_cm2=min_area)
        print(obj.name,report[obj.name],flush=True)
        pieces.append((pts,faces))

    (pts,ts),(ap,af),(mp,mf)=pieces[:3]
    body=BVHTree.FromPolygons(pts,ts,all_triangles=True)
    for xyz,faces in pieces[:3]:
        connected(faces,xyz,BVHTree.FromPolygons(xyz,faces,all_triangles=True))
    assert abs(max(v.x for v in pts)-40.)<.001
    lip=studio.bounds([v for v in pts if v.x>39.999])
    for i in range(3):
        assert abs((lip[0][i]+lip[1][i])/2-(40.,-.24,1.63)[i])<.01
    assert body.ray_cast(Vector((-30,0,7.62)),Vector((1,0,0)))[0] is None
    for x,z in ((1,-8.),(19,-4.5),(25.5,-4.5)):
        assert body.ray_cast(Vector((x,9,z)),Vector((0,-1,0)))[0] is not None
    gap=10.
    for i in range(105):
        turn=hinge(i/104.)
        vs=[turn@v for v in ap]
        moving=BVHTree.FromPolygons(vs,af,all_triangles=True)
        hits=body.overlap(moving)
        assert not hits,('cover collision',i,pts[ts[hits[0][0]][0]],vs[af[hits[0][1]][0]])
        assert moving.ray_cast(Vector((-30,0,7.62)),Vector((1,0,0)))[0] is None
        if i%4==0:gap=min(gap,min(body.find_nearest(v)[-1] for v in vs))
    assert gap>.06,gap
    for held in (False,True):
        for i in range(121):
            mt=mag_pose(.16+.48*i/120.,held)
            vs=[mt@v for v in mp]
            moving=BVHTree.FromPolygons(vs,mf,all_triangles=True)
            hits=body.overlap(moving)
            assert not hits,('mag collision',held,i,pts[ts[hits[0][0]][0]],vs[mf[hits[0][1]][0]])
    if exported:
        from collections import Counter
        def faces(obj):
            me=obj.data
            def vertex(i):
                co=obj.matrix_world@me.vertices[me.loops[i].vertex_index].co
                return tuple(round(u,4) for u in (*co,*me.uv_layers[0].data[i].uv))
            return Counter(tuple(sorted(vertex(i) for i in p.loop_indices)) for p in me.polygons)
        assert faces(objs[-1])==faces(objs[0])+faces(objs[2]),'split mesh or atlas mismatch'
        for o in (objs[0],objs[-1]):display(o)
    print('cover clearance',gap,flush=True)
    return dict(meshes=report,cover_gap_cm=gap,cover_samples=105,mag_samples_per_path=121,lip=lip)

def audit():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    objs = []
    for suffix in (*SUFFIXES,''):
        name = 'SM_'+NAME+suffix
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=str(ROOT/'fbx'/(name+'.fbx')),use_custom_normals=True)
        added = set(bpy.data.objects)-before
        assert len(added)==1
        obj = added.pop()
        assert obj.name==name and obj.type=='MESH'
        objs.append(obj)
    report = measure(objs,exported=True)
    report['atlas_gap_px'] = min(studio.atlas_gap([objs[i],objs[(i+1)%3]]) for i in range(3))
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
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'ChimeBaked.blend'))
        forge.configure_cycles(bpy.context.scene,samples=8,use_gpu=True)
        render([bpy.data.objects['SM_'+NAME+s] for s in SUFFIXES],ROOT/'review')
        return
    if '--audit' in sys.argv:
        audit()
        return
    folder=ROOT/('study' if STUDY else 'review')
    for d in (folder,ROOT/'fbx',ROOT/'textures'):
        d.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc=bpy.context.scene
    sc.unit_settings.system='METRIC'
    sc.unit_settings.scale_length=.01
    bpy.context.preferences.filepaths.save_version=0
    forge.configure_cycles(sc,samples=8,use_gpu=True)
    objs=make_meshes()
    source=measure(objs)
    if STUDY:
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ChimeStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    # Guarantee a full moat on both sides of every island in a shared bake.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ChimeSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    display(objs[0],True)
    seated=assembly(objs)
    seated.hide_set(False)
    for obj in [*objs,seated]:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    seated.hide_set(True)
    source['meshes'][seated.name]=dict(triangles=len(seated.data.loop_triangles),bounds=studio.bounds([v.co for v in seated.data.vertices]))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ChimeBaked.blend'),compress=True)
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
    print('Chime complete',flush=True)


if __name__=='__main__':
    main()
