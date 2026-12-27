"""Build the r02 Glacier in background Blender. Set MA_ATELIER outside the game.
Pass -- --study for an unbaked review, -- --audit to check existing FBX files,
or -- --review for a new set of renders from the existing baked file.
"""
import json
import os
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
from SurfaceDetail158 import finish

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Glacier158'
STUDY = '--study' in sys.argv
GLOW = '3cddff'
ION = (.045, .72, 1.)
SOCKETS = dict(grip_r=(3, 0, -13.73), grip_l=(22, 0, -12.26), muzzle=(65.12, 0, -1.31))
SUPPORT = (26, -2.1, -12.26)


def ice_mask(bloom=False):
    # Both masks grow from the same lower seal. Frost on the glass remains
    # visible at rest. The taller dendrites use the existing emissive atlas.
    rng = np.random.default_rng(102 if bloom else 158)
    h, w = 384, 1536
    u = np.arange(w) / w
    v = np.arange(h)[:, None] / h
    grain = rng.random((h, w))
    # The glass starts at z=-9, or v=1/12. Break up the edge into crystals.
    edge = .089 + .009*np.sin(81*u) + .011*np.sin(43*u) + .053*grain**6
    mask = np.clip((edge-v)*68, 0., 1.) * (.35+.58*grain)
    if bloom:
        mask.fill(0.)

    def stroke(x, z, a, length, width):
        end = x+length*np.sin(a), z+length*np.cos(a)
        samples = max(2, int(length*1.5))
        xx = np.linspace(x, end[0], samples).astype(int)
        zz = np.linspace(z, end[1], samples).astype(int)
        for d in range(-width, width+1):
            ok = (zz>=0) & (zz<h) & (xx+d>=0) & (xx+d<w)
            np.maximum.at(mask, (zz[ok],xx[ok]+d), .98-.61*abs(d)/width)
        return end

    for n in range(66 if bloom else 82):
        x, z = rng.uniform(152, 1270), 31
        a = rng.uniform(-.72, .72)
        if bloom:
            scale = rng.uniform(5., 17.) if n % 7 else rng.uniform(19., 28.)
        else:
            scale = rng.uniform(1.5, 4.) if n % 15 else rng.uniform(6., 9.)
        for i in range(7):
            a += rng.uniform(-.09, .09)
            x, z = stroke(x, z, a, scale, max(1, round(scale/10)))
            for sign in (-1, 1):
                if bloom and rng.random() < .18:
                    continue
                angle = a + sign*rng.uniform(.59, 1.06)
                length = scale*(7-i)*rng.uniform(.24, .56)
                stroke(x, z, angle, length, max(1, round(scale/15)))
                if bloom:
                    # Interleaved secondary crystals and tapered hoarfrost.
                    for t in rng.uniform(.09, .96, 12):
                        side = rng.choice((-1,1))
                        stroke(x+t*length*np.sin(angle), z+t*length*np.cos(angle),
                               angle+side*.9, (.99-t)*scale*rng.uniform(.33,1.15), 1)
                for t in (.28, .57, .8):
                    stroke(x+t*length*np.sin(angle), z+t*length*np.cos(angle),
                           angle+.75*sign, (.95-t)*scale, 1)
    if bloom:
        # Frost scatters light around the brighter crystal cores.
        halo = mask.copy()
        for radius in (1, 2, 3, 4):
            for axis in (0, 1):
                halo = (np.roll(halo,radius,axis)+2*halo+np.roll(halo,-radius,axis))*.25
        mask = (.61*mask+.72*halo)*np.clip(1.22-v, .25, 1.)*(.35+.65*grain)
    image = bpy.data.images.new('Rime discharge' if bloom else 'Rime edge',
                                width=w, height=h, alpha=False)
    image.colorspace_settings.name = 'Non-Color'
    data = np.ones((h, w, 4), dtype=np.float32)
    data[:, :, :3] = mask[:, :, None]
    image.pixels.foreach_set(data.ravel())
    image.pack()
    return image


def scuff(mat, exposed):
    # Chip only short fragments of each irregular scratch. Stretch the
    # object-space grain across the deck, breaking it over the bevels.
    nt = mat.node_tree
    pos = next(n for n in nt.nodes if n.type=='TEX_COORD').outputs['Object']
    shader = next(n for n in nt.nodes if n.type=='BSDF_PRINCIPLED')
    def node(kind, xy):
        n = nt.nodes.new('ShaderNode'+kind)
        n.location = xy
        return n
    direction = node('VectorMath', (-1100,-800))
    direction.operation = 'MULTIPLY'
    direction.inputs[1].default_value = (.23,1.5,1.8)
    nt.links.new(pos, direction.inputs[0])
    line = node('TexVoronoi', (-860,-790))
    line.feature = 'DISTANCE_TO_EDGE'
    line.inputs['Scale'].default_value = .36
    nt.links.new(direction.outputs[0],line.inputs['Vector'])
    fleck = node('TexNoise', (-850,-1220))
    fleck.inputs['Scale'].default_value = 1.32
    fleck.inputs['Detail'].default_value = 5.
    nt.links.new(pos, fleck.inputs['Vector'])
    ramp = node('MapRange', (-610,-760))
    ramp.inputs['From Min'].default_value = .002
    ramp.inputs['From Max'].default_value = .020
    ramp.inputs['To Min'].default_value = 1.
    ramp.inputs['To Max'].default_value = 0.
    nt.links.new(line.outputs['Distance'], ramp.inputs['Value'])
    scatter = node('MapRange', (-610,-1160))
    scatter.inputs['From Min'].default_value = .519
    scatter.inputs['From Max'].default_value = .615
    nt.links.new(fleck.outputs['Fac'], scatter.inputs['Value'])
    scratch = node('Math', (-360,-770))
    scratch.operation = 'MULTIPLY'
    nt.links.new(ramp.outputs['Result'], scratch.inputs[0])
    nt.links.new(scatter.outputs['Result'], scratch.inputs[1])
    base = shader.inputs['Base Color']
    color = forge.make_mix_rgba(nt.nodes, nt.links, scratch.outputs[0],
                                base.links[0].from_socket, exposed, loc=(-105,-710))
    nt.links.new(color, base)
    for key, value in [('Metallic', .77), ('Roughness', .285)]:
        socket = shader.inputs[key]
        alloy = forge.make_mix_rgba(nt.nodes, nt.links, scratch.outputs[0],
                                    socket.links[0].from_socket if socket.is_linked else (socket.default_value,)*3,
                                    (value,)*3)
        nt.links.new(alloy, socket)


VENTS = (1.15, 5.4, 9.65)


def ivory_finish(mat, cheek=False):
    if cheek:
        finish(mat,enamel=True,span=34.,offset=(.62,.17,.52))
    else:
        finish(mat,enamel=True,span=23.,seams=(-5.6,19.68,32.26,42.45,52.12))
    tree = mat.node_tree
    link = tree.links.new
    shader = next(n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED')
    pos = next(n for n in tree.nodes if n.type == 'TEX_COORD').outputs['Object']

    def node(kind, x, y):
        n = tree.nodes.new('ShaderNode'+kind)
        n.location = (x, y)
        return n

    def op(kind, a, b, x, y):
        n = node('Math', x, y)
        n.operation = kind
        link(a, n.inputs[0])
        if isinstance(b, float):
            n.inputs[1].default_value = b
        elif b is not None:
            link(b, n.inputs[1])
        return n.outputs[0]

    def remap(value, lo, hi, start, end, x, y):
        n = node('MapRange', x, y)
        n.clamp = True
        link(value, n.inputs['Value'])
        for key, v in zip(('From Min','From Max','To Min','To Max'), (lo,hi,start,end)):
            n.inputs[key].default_value = v
        return n.outputs['Result']

    def layer(key, mask, target, x, y, blend='MIX'):
        socket = shader.inputs[key]
        result = forge.make_mix_rgba(tree.nodes, tree.links, mask, socket.links[0].from_socket,
                                     target, blend, loc=(x,y))
        link(result, socket)

    xyz = node('SeparateXYZ', -2740, -1180)
    link(pos, xyz.inputs[0])
    x,y,z = xyz.outputs
    # Dust embedded in the finish survives at gameplay distance. Reveal
    # primer only where clusters of chips break through the painted skin.
    patina = node('TexNoise', -2690, -2700)
    patina.inputs['Scale'].default_value = .46
    patina.inputs['Detail'].default_value = 4.
    link(pos, patina.inputs['Vector'])
    grain = patina.outputs['Fac']
    layer('Base Color', remap(grain,.32,.64,.74,0.,-2400,-2820),
          (.28,.204,.138), -2100,-2750)
    layer('Roughness', remap(grain,.32,.58,.81,0.,-2400,-3040),
          (.69,)*3, -2100,-3070)
    fleck = node('TexNoise', -2640, -3450)
    fleck.inputs['Scale'].default_value = 1.85
    fleck.inputs['Detail'].default_value = 2.
    link(pos, fleck.inputs['Vector'])
    damage = op('ADD', fleck.outputs['Fac'], op('MULTIPLY',grain,.38,-2300,-3400),-2080,-3400)
    # Favor broken wear at the actual vent lips and panel ends. Keep
    # the flat ceramic comparatively clean between the handling marks.
    chip = remap(damage,.898,.988,0.,.8,-1770,-3370)
    if cheek:
        # Distance from the punched slots in the side skin. The dirt at
        # each vent terminates at its actual angled corners.
        dz = op('SUBTRACT',z,2.2,-2450,-540)
        dx = op('ADD',x,op('MULTIPLY',dz,3.3/5.93,-2250,-540),-2030,-540)
        gap = None
        for i, start in enumerate(VENTS):
            row = -280+i*230
            a = op('SUBTRACT',dx,start+.85,-2430,row)
            d = op('SUBTRACT',op('ABSOLUTE',a,None,-2220,row),.85,-2010,row)
            gap = d if gap is None else op('MINIMUM',d,gap,-1780,row)
        end = op('ABSOLUTE',op('ADD',z,.765,-2040,510),None,-1810,510)
        edge = op('MAXIMUM',gap,op('SUBTRACT',end,2.965,-1580,510),-1340,120)
        soot = remap(edge,.02,.53,.94,0.,-1100,120)
        layer('Base Color',soot,(.095,.067,.048),-850,130)
        layer('Roughness',soot,(.74,)*3,-850,-220)
        rim = op('MINIMUM',edge,op('MINIMUM',
                 op('SUBTRACT',z,-6.5,-1700,750),
                 op('ABSOLUTE',op('SUBTRACT',z,3.25,-1900,990),None,-1700,990),-1480,780),-1250,680)
        band = remap(rim,.025,.42,1.,0.,-1060,630)
        worn = op('MULTIPLY',band,remap(damage,.65,.82,0.,1.,-1030,900),-810,790)
        chip = op('MAXIMUM',chip,worn,-590,640)
    layer('Base Color',chip,(.085,.076,.066),-1410,-3230)
    layer('Metallic',chip,(.57,)*3,-1410,-3470)
    layer('Roughness',chip,(.42,)*3,-1410,-3680)
    if cheek:
        return
    # Isolate the tops and chamfers. No shared coordinate crosses a solid
    # cheek or draws a second parting line across the side guides.
    front = op('GREATER_THAN', x, 26., -2480, -1500)
    height = op('ADD', z, op('MULTIPLY', front, 2., -2280, -1500), -2080, -1500)
    top = remap(height, 5.85, 6.7, 0., 1., -1870, -1500)
    shoulder = remap(front, 0., 1., 4.93-.72, 4.65-.88, -2220, -1800)
    lateral = op('ABSOLUTE', y, None, -2220, -2110)
    lip = op('SUBTRACT', lateral, shoulder, -1990, -1820)
    bevel = remap(op('ABSOLUTE', lip, None, -1780, -1820), .04, .48, 1., 0., -1580, -1820)

    # Longitudinal wiping polishes the enamel. Let the troughs retain a
    # little warm dust and a duller reflection between the polished tracks.
    axis = node('VectorMath', -1840, -2190)
    axis.operation = 'MULTIPLY'
    axis.inputs[1].default_value = (.19, 1.35, .92)
    link(pos, axis.inputs[0])
    wipe = node('TexNoise', -1610, -2190)
    wipe.inputs['Scale'].default_value = 1.
    wipe.inputs['Detail'].default_value = 3.
    link(axis.outputs[0], wipe.inputs['Vector'])
    grain = wipe.outputs['Fac']
    layer('Base Color', top, remap(grain,.32,.68,.64,1.04,-1220,-2020), -930,-1700,'MULTIPLY')
    layer('Roughness', top, remap(grain,.32,.68,1.46,.84,-1220,-2350), -930,-2100,'MULTIPLY')

    # A wider broken deposit falls off from the actual scale ends. The
    # raised shoulders rub through first, revealing a smoother alloy below.
    distance = None
    for i, end in enumerate((-5.6, 19.68, 32.39, 42.34, 42.56, 52.12)):
        row = -900 + i*190
        gap = op('ABSOLUTE', op('SUBTRACT', x, end, -2490, row), None, -2290, row)
        distance = gap if distance is None else op('MINIMUM', gap, distance, -2090, row)
    joint = remap(distance, .28, 1.45, 1., 0., -1710, -770)
    dust = op('MULTIPLY', joint, remap(grain,.32,.68,.86,.33,-1510,-1030), -1250, -860)
    dust = op('MULTIPLY', dust, top, -1040, -860)
    layer('Base Color', dust, (.118,.086,.059), -640, -1700)
    layer('Roughness', dust, (.71,)*3, -640, -2100)
    rim = op('MAXIMUM',bevel,remap(distance,.24,.76,1.,0.,-1390,-1110),-1130,-1340)
    rub = op('MULTIPLY',rim,remap(damage,.67,.847,0.,1.,-1260,-1390), -950,-1280)
    rub = op('MULTIPLY', rub, top, -740, -1280)
    layer('Base Color', rub, (.18,.146,.112), -360, -1700)
    layer('Roughness', rub, (.26,)*3, -360, -2100)
    layer('Metallic', rub, (.83,)*3, -360, -2500)
    # Dark elastomer exposed at the ends of each roof panel. Keep this
    # narrow strip on the real returns, including the sloped end faces.
    gasket = remap(distance, .22, .42, 1., 0., -1500, -500)
    layer('Base Color', gasket, (.028,.023,.021), -60,-1700)
    layer('Roughness', gasket, (.62,)*3, -60,-2100)
    layer('Metallic', gasket, (.03,)*3, -60,-2500)


def palette():
    forge.MAT_DEFS.update({
        'Ivory': ((.75,.651,.54),.13,.32,.52,(.38,.34,.31),2.9,(1,4,3),(0,0,0),0,.06,'paint'),
        'Porcelain': ((.69,.605,.52),.26,.34,.55,(.32,.29,.25),2.3,(1,4,3),(0,0,0),0,.05,'paint'),
        'Carbon': ((.16,.17,.19),.52,.28,.44,(.49,.51,.55),3,(1,5,3),(0,0,0),0,.07,'cast'),
        'Basalt': ((.22,.25,.29),.74,.23,.42,(.55,.6,.65),2,(1,9,2),(0,0,0),0,.07,'metal'),
        'BrushedEdge': ((.238,.252,.273),.76,.31,.49,(.71,.74,.77),2,(1,14,2),(0,0,0),0,.072,'metal'),
        'CarbonHeel': ((.19,.18,.175),.53,.38,.57,(.53,.51,.49),3,(1,6,2),(0,0,0),0,.071,'cast'),
        'Seal': ((.065,.081,.102),.12,.41,.58,(.15,.16,.17),4,(1,3,2),(0,0,0),0,.05,'grip'),
        'Petrol': ((.061,.161,.217),.31,.16,.32,(.22,.43,.52),1,(1,1,1),(0,0,0),0,.005,'glass'),
    })
    forge.MAT_DEFS['IvoryCheek'] = forge.MAT_DEFS['Ivory']
    forge.MAT_DEFS['Slide'] = ((.46,.41,.37),.66,.23,.45,(.64,.58,.5),2,(1,10,4),(0,0,0),0,.072,'metal')
    mats = forge.build_procedural_materials(GLOW, 3)
    finish(mats['Slide'],span=16.,amount=.88)
    ivory_finish(mats['IvoryCheek'],cheek=True)
    ivory_finish(mats['Ivory'])
    finish(mats['Porcelain'],enamel=True,span=17.,amount=.72)
    for m in ('Basalt','Carbon','CarbonHeel','BrushedEdge'):
        finish(mats[m],span=19.,amount=.93)
    for m in ('IvoryCheek','Ivory','Slide'):
        scuff(mats[m],(.174,.128,.087))
    for m in ('BrushedEdge','Basalt'):
        scuff(mats[m],(.122,.134,.148))
    nt = mats['Petrol'].node_tree
    def node(kind, xy):
        n = nt.nodes.new('ShaderNode'+kind)
        n.location = xy
        return n
    split = node('SeparateXYZ', (-1200,-700))
    nt.links.new(node('TexCoord', (-1400,-700)).outputs['Object'], split.inputs[0])
    uv = node('CombineXYZ', (-810,-700))
    for index, (axis, offset, size) in enumerate([('X',19,40), ('Z',-10,12)]):
        convert = node('Math', (-1020,-700-170*index))
        convert.operation = 'MULTIPLY_ADD'
        convert.inputs[1].default_value = 1/size
        convert.inputs[2].default_value = -offset/size
        nt.links.new(split.outputs[axis], convert.inputs[0])
        nt.links.new(convert.outputs[0], uv.inputs[index])
    tex = node('TexImage', (-620,-700))
    tex.image = ice_mask()
    tex.extension = 'EXTEND'
    nt.links.new(uv.outputs[0], tex.inputs['Vector'])
    shader = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    color = forge.make_mix_rgba(nt.nodes, nt.links, tex.outputs['Color'],
                                shader.inputs['Base Color'].links[0].from_socket,
                                (.76,.96,1.), loc=(20,-700))
    nt.links.new(color, shader.inputs['Base Color'])
    ice = node('MapRange', (-320,-700))
    ice.inputs['To Min'].default_value = .19
    ice.inputs['To Max'].default_value = .65
    nt.links.new(tex.outputs['Color'], ice.inputs['Value'])
    nt.links.new(ice.outputs['Result'], shader.inputs['Roughness'])
    branches = node('TexImage', (-620,-1250))
    branches.image = ice_mask(bloom=True)
    branches.extension = 'CLIP'
    nt.links.new(uv.outputs[0], branches.inputs['Vector'])
    radiance = forge.make_mix_rgba(nt.nodes,nt.links,branches.outputs['Color'],
                                   (0.,0.,0.),(.36,.76,1.),loc=(-130,-1180))
    nt.links.new(radiance, shader.inputs['Emission Color'])
    shader.inputs['Emission Strength'].default_value = 1.
    return mats


def section(y, lo, hi, bevel):
    return [(-y+bevel,lo), (y-bevel,lo), (y,lo+bevel), (y,hi-bevel),
            (y-bevel,hi), (-y+bevel,hi), (-y,hi-bevel), (-y,lo+bevel)]


def shell(b, sections, mat, edge=.13):
    b.loft_x([(x, section(*spec)) for x,*spec in sections], mat, edge, 2)


def cheek(b, s):
    # Punched through a single skin. Reversing the inner contours makes
    # holes in both faces. Only exposed edges receive a bevel.
    loops = [[(-4,-6.5),(18,-6.5),(27.4,.7),(26,3.25),(-4,3.25),(-5,2),(-5,-5)]]
    for x in VENTS:
        loops.append([(x,2.2),(x+1.7,2.2),(x+5,-3.73),(x+3.3,-3.73)])
    bm = bmesh.new()
    contours = [[Vector((x,z,0)) for x,z in loop] for loop in loops]
    faces = tessellate_polygon(contours)
    layers = []
    for y in (4.5*s, 5.27*s):
        verts = [bm.verts.new((x,y,z)) for loop in loops for x,z in loop]
        for tri in faces:
            bm.faces.new([verts[i] for i in tri])
        layers.append(verts)
    base = 0
    for loop in loops:
        for i in range(len(loop)):
            j, k = base+i, base+(i+1)%len(loop)
            bm.faces.new((layers[0][j],layers[0][k],layers[1][k],layers[1][j]))
        base += len(loop)
    start = len(b.f)
    b.add_bm(bm, 'IvoryCheek', .13, 2)
    # Color the walls inside each hole as well as the backstop. At the
    # glancing player angle the rear wall occludes most of the backstop.
    for i in range(start, len(b.f)):
        points = [Vector(b.v[j]) for j in b.f[i]]
        x, y, z = sum(points, Vector()) / len(points)
        if abs(y)<5.16 and -3.8<z<2.25 and -.1<x<15.1:
            b.m[i] = 'Seal'
    b.box(8,4.51*s,-.9,17,.21,7.35,'Seal',.08)
    for depth, size, r, inner, mat, sides in [
            (5.27,.16,1.08,0,'Basalt',24),(5.39,.18,.88,0,'Seal',24),
            (5.49,.12,.55,.25,'DarkSteel',6)]:
        b.cyl(-2.5,depth*s,-4.75,size,r,inner,mat,n=sides,axis='Y',bevel=.04)


def grip(b):
    b.prism_xz([(-3,-6.4),(19,-6.4),(16,-9.5),(7,-9.5),(4,-11),(-.5,-10)],-3,3,'Carbon',.4)
    b.prism_xz([(1.15,-7.2),(7.6,-7.2),(3.4,-19.15),(-2.25,-19.15)],-1.94,1.94,'Carbon',.45,3)
    for s in (-1,1):
        b.prism_xz([(1.67,-9.6),(6,-9.6),(2.92,-18.5),(-1.39,-18.5)],
                   1.7*s,2.14*s,'BlackRubber',.16)
        for i in range(6):
            b.box(5.4-i*.43,2.13*s,-10.6-i*1.28,1.36,.11,.32,'Seal',.047,2,(0,.1,0))
    for i in range(6):
        b.box(.32-i*.38,0,-10.17-i*1.3,.51,3.64,.77,'BlackRubber',.14,2,(0,.287,0))
    b.prism_xz([(2,-19.18),(11.7,-19.18),(16.65,-8.98),(14.58,-8.98),
                (10.83,-17.94),(2,-17.94)],-.86,.86,'Porcelain',.19)
    # The broad saddle accepts both the centered world grip and the
    # offset first-person contact. No hand geometry belongs to the pickup.
    b.prism_xz([(12,-7),(17,-12.14),(31,-12.14),(34,-9.2),(28,-7)],-2.77,2.77,'Carbon',.37)
    b.box(23.9,0,-11.86,14.6,5.78,1.54,'BlackRubber',.43,3)
    for i in range(10):
        b.box(17.89+1.32*i,0,-12.56,.73,4.65,.32,'Seal',.11)


def window(b, s):
    outlines = [
        ([(17,-5.6),(25.4,1.44),(59,1.44),(53.3,-10.4),(21.3,-10.4)],3.82,4.64,'Basalt',.18),
        ([(18,-5.6),(25.6,1.05),(58.28,1.05),(53,-9.94),(21.45,-9.94)],4.4,4.78,'Seal',.12),
        ([(19.16,-5.6),(26,.48),(57.46,.48),(52.68,-9.39),(21.86,-9.39)],4.55,4.9,'DarkSteel',.12),
        ([(19.8,-5.6),(26.24,.1),(56.95,.1),(52.35,-9),(22.1,-9)],4.76,4.97,'Petrol',.072),
    ]
    for loop,inner,outer,material,edge in outlines:
        b.prism_xz(loop,s*inner,s*outer,material,edge)


def chassis(b):
    shell(b, [(-7,4.55,-7.44,3.56,.78),(15.2,4.55,-7.44,3.56,.78),
              (22,4.32,-10.68,3.56,.78),(52.8,4.25,-10.68,3.56,.78),
              (59.2,4.24,-5.7,3.56,.78)], 'Carbon')
    start = len(b.f)
    shell(b, [(-10.64,4.25,-6.13,5.95,1.26),(-9.52,5.06,-7.18,6.84,1.45),
              (-5.35,5.06,-7.18,6.84,1.45),(-4.38,4.85,-6.9,5.84,1.41)],'Basalt',.2)
    # Finish the existing aft chamfer in brushed steel. Leave the neck dark.
    for i in range(start,len(b.f)):
        if max(b.v[v][0] for v in b.f[i]) < -9.4:
            b.m[i] = 'BrushedEdge'
    shell(b, [(-10.82,4.03,-5.85,5.71,1.1),(-10.55,4.08,-5.9,5.76,1.1)],'CarbonHeel',.084)
    b.box(-10.82,0,0,.08,.18,11.54,'Seal',.026)
    for x,w,h,mat in [(-10.9,.43,4.07,'Seal'),(-11.01,.30,3.85,'Ion')]:
        yz = [(-.05,h),(.05,h),(w,.42),(.92*w,-.38),(.05,-h),(-.05,-h),(-.92*w,-.38),(-w,.42)]
        b.loft_x([(x,yz),(x+.16,yz)],mat,.032,2)
    # Fixed dark forecap and recessed diamond centered on the real Beam lip.
    shell(b, [(55.9,4.4,-6.55,4.8,1.1),(60,4.7,-5.88,4.67,1.3),
              (64.55,4.33,-5.38,4.28,1.2)],'Basalt',.17)
    shell(b, [(64.48,4.18,-5.16,4.04,1.14),(64.88,4.15,-5.1,3.99,1.14)],'Carbon',.09)
    b.cyl(64.95,0,-1.31,.34,2.92,2.32,'DarkSteel',n=4,bevel=.073)
    b.cyl(64.88,0,-1.31,.18,2.39,0,'Seal',n=4,bevel=.04)
    for s in (-1,1):
        cheek(b,s)
        window(b,s)
    grip(b)


def scales(b, a):
    # The tongue retracts under the aft roof. The raised cap stops .42 cm
    # short of the roof even at full stroke, exposing the track ahead.
    shell(b, [(-5.6,4.93,5.45,7.14,.72),(18.5,4.93,5.45,7.14,.72),
              (19.68,4.64,5.45,6.56,.33)],'Ivory',.105)
    b.box(1,0,4.34,13.17,9.1,2.12,'Carbon',.24)
    for s in (-1,1):
        b.prism_xz([(-5.48,3.64),(18.94,3.64),(19.62,4.75),(19.4,5.66),(-5.48,5.66)],
                   4.43*s,4.92*s,'Ivory',.15)
        b.box(24.69,4.68*s,3.92,10.72,.43,1.24,'Carbon',.13)
    b.box(20,0,3.57,24,8.48,.22,'Seal',.07)
    for y in (-2.65,2.65):
        b.box(24.04,y,3.648,16.22,.68,.16,'Gunmetal',.045)
    shell(a, [(16.8,4.08,3.86,5.16,.4),(31.21,4.26,3.86,5.16,.42),
              (32.14,4.23,3.86,4.83,.32)],'Slide',.12)
    for y in (-3.7,3.7):
        a.box(23.6,y,3.87,13.26,.54,.14,'DarkSteel',.055)
    shell(a, [(26.10,4.19,4.95,6.95,.45),(31.27,4.21,4.95,6.89,.45),
              (31.84,4.19,4.95,6.56,.37)],'Slide',.09)
    a.box(26.56,0,6.94,.54,7.46,.17,'BrushedEdge',.067)
    for x, end, height, mat in ((32.39,42.34,6.65,'Ivory'), (42.56,52.12,6.25,'Ivory'),
                                (52.34,57.82,4.88,'DarkSteel')):
        shell(b, [(x,4.65,2.21,height,.88),(end-.89,4.65,2.21,height,.88),
                  (end,4.48,2.21,height-.43,.78)],mat)
        for s in (-1,1):
            b.prism_xz([(x,.98),(x,2.95),(end,2.88),(end-.96,1.07)],
                       3.9*s,4.67*s,mat,.105)

def bounds(vertices):
    return [[round(f(p[i] for p in vertices), 5) for i in range(3)] for f in (min, max)]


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
        assert all(t.area>0 and t.normal.length>.98 for t in mesh.loop_triangles)
        # Unreal welds coincident points. Check the triangulation itself
        # (including new diagonals from FBX), well ahead of its tolerance.
        shortest = min((pts[tri[i]]-pts[tri[i-1]]).length for tri in faces for i in range(3))
        assert shortest>.001, (obj.name, 'collapsed edge', shortest)
        parts.append((pts,faces))
        mats = [mat.name.partition('.')[0] for mat in mesh.materials]
        if exported:
            assert len(faces)==len(mesh.polygons)
            assert mesh.uv_layers.active
            assert all(-.001<=u<=1.001 for loop in mesh.uv_layers.active.data for u in loop.uv)
            expected = ['Chassis_'+NAME] + (['Ion'] if obj == objs[0] else [])
            assert sorted(mats)==expected, mats
        report[obj.name] = dict(triangles=len(faces), bounds=bounds(pts), slots=mats, min_edge_cm=shortest)
        print(obj.name, report[obj.name], flush=True)

    body, action = parts
    fixed = BVHTree.FromPolygons(*body, all_triangles=True)
    # A full sweep enclosure, plus dense BVH sampling to catch touching
    # edges on the exported triangles or drift from changes in the rails.
    lo,hi = bounds(action[0])
    lo[0] -= 6
    # Bound every triangle, including sloped faces, by the swept box of
    # either the thin tongue or the raised nose. A single box includes
    # empty space occupied by the fixed roof when the tongue retracts.
    zones = [[], []]
    for face in action[1]:
        points = [action[0][v] for v in face]
        zones[int(max(p.z for p in points)>5.21)].extend(points)
    sweep = [bounds(points) for points in zones]
    for low, high in sweep:
        low[0] -= 6
    def in_box(tri, low, high):
        return all(min(p[i] for p in tri)<=high[i] and max(p[i] for p in tri)>=low[i]
                   for i in range(3))
    for face in body[1]:
        points = [body[0][v] for v in face]
        assert not any(in_box(points,*box) for box in sweep), ('Fixed face enters swept bounds', points)
    for step in range(61):
        shifted = [p-Vector((step*.1,0,0)) for p in action[0]]
        moving = BVHTree.FromPolygons(shifted, action[1], all_triangles=True)
        assert not fixed.overlap(moving), ('Action contact', step)
    assert abs(bounds(body[0])[1][0]-65.12)<.01
    lip = [v for v in body[0] if v.x>65.11]
    low, high = bounds(lip)
    assert all(abs((low[i]+high[i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    # Cross the actual rear handle at palm height and cast up into both
    # support points. The palm anchors sit just inside the rubber skin.
    grips = {}
    for key, point in [('rear', SOCKETS['grip_r']), ('world', SOCKETS['grip_l']), ('local', SUPPORT)]:
        point = (point[0], -point[1], point[2])  # UE to Blender
        hits = []
        for axis in ((0,1,0),(0,-1,0)) if key=='rear' else ((0,0,1),):
            probe = Vector(axis)
            hit = fixed.ray_cast(Vector(point)-probe*8, probe, 10)[0]
            assert hit is not None, key
            hits.append(list(hit))
            assert (hit-Vector(point)).length < (2.5 if key=='rear' else 1), (key,hit)
        grips[key] = hits

    me = objs[0].data
    ion = [body[0][v] for p in me.polygons if me.materials[p.material_index].name=='Ion'
           for v in p.vertices]
    assert ion
    slit_low,slit_high = bounds(ion)
    np.testing.assert_allclose([slit_low[1:],slit_high[1:]],
                               [[-.30,-3.85],[.30,3.85]],rtol=0,atol=.04)
    return dict(meshes=report, shift_cm=[-6,0], samples=61, swept_box=[lo,hi],
                sweep_zones=sweep, contacts=grips, ion=bounds(ion), lip=[low,high])


def atlas_gap(objs):
    # Overlap detection alone misses the second object's padding overwriting
    # a correctly packed first object. Measure both directions in texels.
    charts = []
    for obj in objs:
        mesh = obj.data
        mesh.calc_loop_triangles()
        pts = [Vector((loop.uv.x*2048,loop.uv.y*2048,0)) for loop in mesh.uv_layers.active.data]
        tree = BVHTree.FromPolygons(pts,[list(t.loops) for t in mesh.loop_triangles],all_triangles=True)
        charts.append((pts,tree))
    gap = min(charts[1-i][1].find_nearest(v)[-1] for i in range(2) for v in charts[i][0])
    assert gap>11., ('Insufficient UV padding', gap)
    return gap


def audit():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length=.01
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
    report = measure(objs, exported=True)
    report['atlas_gap_px'] = atlas_gap(objs)
    (ROOT/'roundtrip.json').write_text(json.dumps(report,indent=2))
    return report


def render(objs, folder):
    scene = bpy.context.scene
    scene.world = bpy.data.worlds.new('Polar studio')
    scene.world.color = (.049,.073,.11)
    scene.cycles.use_denoising = True
    scene.cycles.samples = 6 if STUDY else 18
    for eye,size,strength,color in [
            ((44,28,65),43,72000,(1,.89,.74)), ((25,-40,28),32,71000,(.64,.82,1)),
            ((-45,30,14),40,30000,(.96,.98,1)), ((20,18,-48),36,13000,(.82,.93,1)),
            ((89,-14,10),22,12000,(.82,.88,1))]:
        bpy.ops.object.light_add(type='AREA',location=eye)
        light = bpy.context.object
        light.data.energy = strength
        light.data.size = size
        light.data.color = color
        light.rotation_euler = (Vector((26,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    camera = scene.camera = bpy.context.object
    camera.data.clip_start = .1
    scene.render.resolution_percentage = 100
    scene.render.resolution_x, scene.render.resolution_y = 1280,720
    window = next(m for m in objs[0].data.materials if m.name.startswith(('Petrol','Chassis_')))
    bsdf = next(n for n in window.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    emission = bsdf.inputs['Emission Strength']
    original = emission.default_value
    for key,eye,target,lens,scale in [
            ('side',(26,132,-5),(26,0,-5),0,88),
            ('pickup',(-44,81,22),(21,0,-4),43,None),
            ('rear',(-97,0,-6),(0,0,-6),0,55),
            ('front',(132,0,-6),(0,0,-6),0,55),
            ('play',(-61.8346005846,20.1397377433,17.6146134298),None,23.0389493795,None),
            ('detail',(-11,74,20),(24,0,-3),69,None),
            ('pulse',(-11,74,20),(24,0,-3),69,None)]:
        emission.default_value = original if key=='pulse' else 0.
        objs[1].location.x = -6 if key=='pulse' else 0
        if key=='play':
            # Stable 16:9 Beam frame. Invert the engine's local pose,
            # preserving roll and reflecting UE +Y into Blender -Y.
            forward = Vector((.9955865311,-.0936887250,.0054664340))
            up = Vector((-.0209424199,-.1650114082,.9860692928))
            camera.location = eye
            camera.rotation_euler = Matrix((forward.cross(up), up, -forward)).transposed().to_euler()
            camera.data.type = 'PERSP'
            camera.data.sensor_fit = 'HORIZONTAL'
            camera.data.sensor_width = 36
            camera.data.lens = lens
        else:
            forge.point_camera(camera,eye,target,lens,scale)
        scene.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
    objs[1].location.x = 0
    emission.default_value = original


def bake(objs):
    # The shared helper writes to a byte-backed Blender image. Its pixels
    # setter stores raw byte values, but Cycles provides scene-linear data.
    # Encode color passes once. ORM and DirectX normals stay untouched.
    write = forge.save_image_array
    bake_pass = forge.bake_pass_to_array
    print('Body to slide UV spacing', atlas_gap(objs), flush=True)
    def padded_pass(*args, **kwargs):
        kwargs['margin'] = 5
        return bake_pass(*args, **kwargs)
    def write_color(rgb, path, colorspace='sRGB'):
        if colorspace=='sRGB':
            rgb = np.clip(rgb, 0., 1.)
            rgb = np.where(rgb<=.0031308, 12.92*rgb, 1.055*rgb**(1/2.4)-.055)
        write(rgb, path, colorspace)
    forge.save_image_array = write_color
    forge.bake_pass_to_array = padded_pass
    try:
        return forge.bake_weapon_pbr(NAME,objs,ROOT/'textures',res=2048,samples=12)
    finally:
        forge.save_image_array = write
        forge.bake_pass_to_array = bake_pass


def main():
    if '--audit' in sys.argv:
        audit()
        return
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'GlacierBaked.blend'))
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
    mats = palette()
    body, action = forge.GeoBuilder(), forge.GeoBuilder()
    chassis(body)
    scales(body, action)
    objs = [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((body,action),('','_Action'))]
    source = measure(objs)
    if STUDY:
        render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'GlacierSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'GlacierBaked.blend'),compress=True)
    render(objs,folder)
    result = audit()
    rig = dict(id=NAME, **SOCKETS, ion=ION)
    for key in ('triangles','bounds'):
        rig[key] = {name:entry[key] for name,entry in result['meshes'].items()}
        for name, value in rig[key].items():
            original = source['meshes'][name][key]
            if key=='triangles':
                assert original==value, name
            else:
                np.testing.assert_allclose(original, value, rtol=0, atol=.0001)
    (ROOT/'rig.json').write_text(json.dumps(rig,indent=2,allow_nan=False))
    print('Glacier complete', flush=True)


if __name__=='__main__':
    main()
