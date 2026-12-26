"""Object-space surface sources for the 1.5.8 workshop bakes. Units in cm."""
from pathlib import Path

import bpy
import HeroWeapons157 as forge


def instrument_uv(obj, prism, write=False):
    """Store the optical falloff separately from the baked atlas. Check it after FBX reload."""
    mesh = obj.data
    if write:
        assert len(mesh.uv_layers) == 1
        mesh.uv_layers.new(name='Instrument', do_init=False)
        mesh.uv_layers.active_index = 0
    assert len(mesh.uv_layers) == 2
    uv = mesh.uv_layers[1].data
    lo, hi = 1., 0.
    for face in mesh.polygons:
        luminous = mesh.materials[face.material_index].name.partition('.')[0] == 'Ion'
        for i in face.loop_indices:
            x,y,z = obj.matrix_world @ mesh.vertices[mesh.loops[i].vertex_index].co
            target = (.5,.5)
            if luminous and prism:
                # The split panes taper outwards. Preserve the side rails and muzzle.
                gain = 1. if x > -9.6 else max(.026, .32 - .086*(abs(y)+abs(z-3.74)))
                target = (gain,.5)
            elif luminous:
                # Planar rather than per-vertex shading on the triangulated dial.
                target = (.5+y/8.6,.5+(z-.755)/6.8)
            if luminous:
                lo, hi = min(lo,target[0]), max(hi,target[0])
            assert all(0.<=v<=1. for v in target), target
            if write:
                uv[i].uv = target
            else:
                assert max(abs(a-b) for a,b in zip(uv[i].uv,target)) < .003
    assert lo < .08 and hi > .91, (lo,hi)


def finish(material, *, enamel=False, span=22., offset=(.31,.48,.28), amount=.8, seams=()):
    """Drive wear, reflectance and relief from the same material detail."""
    tree=material.node_tree
    nodes=tree.nodes
    link=tree.links.new
    coord=next(n for n in nodes if n.type=='TEX_COORD').outputs['Object']
    bsdf=next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
    tex=nodes.new('ShaderNodeTexImage')
    tile=Path(__file__).parent/'Surfaces'/('Enamel.png' if enamel else 'FieldSteel.png')
    tex.image=bpy.data.images.load(str(tile),check_existing=True)
    if not tex.image.packed_file:
        tex.image.pack()
    tex.projection='BOX'
    tex.projection_blend=.15
    mapping=nodes.new('ShaderNodeMapping')
    mapping.inputs['Scale'].default_value=(1/span,)*3
    mapping.inputs['Location'].default_value=offset
    link(coord,mapping.inputs['Vector'])
    link(mapping.outputs['Vector'],tex.inputs['Vector'])
    gray=nodes.new('ShaderNodeRGBToBW')
    link(tex.outputs['Color'],gray.inputs[0])
    value=gray.outputs[0]

    def remap(source,a,b,low,high):
        node=nodes.new('ShaderNodeMapRange')
        for key,val in zip(('From Min','From Max','To Min','To Max'),(a,b,low,high)):
            node.inputs[key].default_value=val
        link(source,node.inputs['Value'])
        return node.outputs[0]

    def mix(key,factor,source,blend='MULTIPLY'):
        socket=bsdf.inputs[key]
        base=socket.links[0].from_socket
        result=forge.make_mix_rgba(nodes,tree.links,factor,base,source,blend)
        link(result,socket)

    if enamel:
        mix('Base Color',amount,remap(value,.47,.91,.37,1.12))
        # Expose the primer on worn painted areas, including the racing bands.
        chips=remap(value,.20,.53,.98,0.)
        mix('Base Color',chips,(.155,.135,.117),'MIX')
        mix('Metallic',chips,(.76,)*3,'MIX')
        mix('Roughness',amount,remap(value,.48,.94,1.55,.85))
        height=remap(value,.46,.93,.05,1.)
    else:
        mix('Base Color',amount,remap(value,.022,.15,.36,2.24))
        mix('Roughness',amount,remap(value,.024,.16,1.38,.61))
        height=remap(value,.027,.136,0.,1.)
    bump=next(n for n in nodes if n.type=='BUMP')
    bump.inputs['Distance'].default_value=.052 if enamel else .04
    bump.inputs['Strength'].default_value=amount*.66
    link(height,bump.inputs['Height'])

    # Darkened rub edges terminate on each scale. Bake in the part's rest
    # coordinates so the marks travel with the plate, even at full recoil.
    if seams:
        split=nodes.new('ShaderNodeSeparateXYZ')
        link(coord,split.inputs[0])
        for pos in seams:
            distance=nodes.new('ShaderNodeMath')
            distance.operation='SUBTRACT'
            link(split.outputs[0],distance.inputs[0])
            distance.inputs[1].default_value=pos
            absolute=nodes.new('ShaderNodeMath')
            absolute.operation='ABSOLUTE'
            link(distance.outputs[0],absolute.inputs[0])
            rim=remap(absolute.outputs[0],.06,.28,.95,0.)
            mix('Base Color',rim,(.078,.064,.046),'MIX')
            mix('Roughness',rim,(.58,)*3,'MIX')
