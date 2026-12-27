"""Swift r03. Collector-space marks, dimensions in centimetres."""
import HeroWeapons157 as forge
from SurfaceDetail158 import finish


def surface(material):
    name = material.name
    if name in ('Chalk','Stream','Fin'):
        finish(material, enamel=True, span=16., amount=.87)
    elif name in ('Char','Coal','Gunmetal','DarkSteel'):
        finish(material, span=16., amount=.57 if name=='Gunmetal' else .73)

    tree = material.node_tree
    link = tree.links.new
    shader = next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
    if name in ('Char','Coal','Gunmetal','DarkSteel'):
        # Keep the brushed roof satin at grazing angles after 2K normal baking.
        bump = next(n for n in tree.nodes if n.type=='BUMP')
        bump.inputs['Distance'].default_value = .02
    pos = next(n for n in tree.nodes if n.type=='TEX_COORD').outputs['Object']
    normal = next(n for n in tree.nodes if n.type=='NEW_GEOMETRY').outputs['Normal']

    def node(kind):
        i = len(tree.nodes)
        n = tree.nodes.new('ShaderNode'+kind)
        n.location = (-1900+220*(i%12),-1450-260*(i//12))
        return n

    def op(kind,a,b=0.):
        n = node('Math')
        n.operation = kind
        for i,v in enumerate((a,b)):
            if isinstance(v,(float,int)):
                n.inputs[i].default_value = v
            else:
                link(v,n.inputs[i])
        return n.outputs[0]

    def ramp(value,start,end,low=0.,high=1.):
        n = node('MapRange')
        link(value,n.inputs[0])
        for i,k in enumerate((start,end,low,high),1):
            n.inputs[i].default_value = k
        return n.outputs[0]

    def layer(key,mask,rgb,blend='MIX'):
        socket = shader.inputs[key]
        src = socket.links[0].from_socket if socket.is_linked else (socket.default_value,)*3
        color = forge.make_mix_rgba(tree.nodes,tree.links,mask,src,rgb,blend,
                                    loc=(1010,-1000-200*(len(tree.nodes)%14)))
        link(color,socket)

    def noise(scale):
        m = node('VectorMath')
        m.operation = 'MULTIPLY'
        link(pos,m.inputs[0])
        m.inputs[1].default_value = scale
        n = node('TexNoise')
        link(m.outputs[0],n.inputs['Vector'])
        n.inputs['Scale'].default_value = 1.
        n.inputs['Detail'].default_value = 3.
        return n.outputs[0]

    def axes(vector):
        n = node('SeparateXYZ')
        link(vector,n.inputs[0])
        return n.outputs[:3]

    def mul(a,b):
        return op('MULTIPLY',a,b)

    def band(a,mid,inner,outer):
        return ramp(op('ABSOLUTE',op('SUBTRACT',a,mid)),inner,outer,1.,0.)

    x,y,z = axes(pos)
    side = op('ABSOLUTE',y)
    ny = op('ABSOLUTE',axes(normal)[1])
    grain = noise((3.6,3.6,3.6))
    # Roll the worn line around the bevel, broken by the actual grain.
    lip = band(ny,.716,.068,.28)
    if name in ('Chalk','Stream','Fin'):
        if name=='Stream':
            layer('Base Color',.24,(.076,.256,.211))
        peel = ramp(op('ADD',grain,mul(lip,.178)),.625,.72)
        layer('Base Color',peel,(.118,.091,.074))
        layer('Roughness',peel,(.58,)*3)
        burnish = mul(lip,ramp(grain,.53,.67))
        layer('Base Color',burnish,(.376,.34,.29))
        layer('Metallic',burnish,(.83,)*3)
        layer('Roughness',burnish,(.276,)*3)
        if name!='Fin':
            # Dust collects around the three actual recessed seat fasteners.
            for cx,cz in ((2.841,5.917),(14.832,.479),(35.601,2.238)):
                d = op('ADD',op('POWER',op('SUBTRACT',x,cx),2.),op('POWER',op('SUBTRACT',z,cz),2.))
                rim = mul(ramp(d,.083,.59,.84,0.),ramp(grain,.28,.66,.65,1.))
                layer('Base Color',rim,(.19,.125,.076),'MULTIPLY')
                layer('Roughness',rim,(.61,)*3)
        return

    if name in ('Black','BlackRubber'):
        # Contact follows the rubbed crowns of the lower ribs, not their valleys.
        pad = mul(band(x,22.1,9.8,11.),ramp(z,-4.4,-5.35))
        if name=='Black':
            crown = mul(pad,op('MAXIMUM',ramp(side,2.412,2.51),ramp(z,-8.812,-8.89)))
            layer('Base Color',pad,(.022,.019,.018))
            layer('Base Color',crown,(.043,.047,.049))
            layer('Roughness',crown,(.36,)*3)
            # Absorbing scanner recess around the existing six Ion bars.
            trough = mul(band(x,5.47,2.47,2.7),band(z,.659,.53,.699))
            trough = mul(trough,ramp(side,3.67,3.79))
            layer('Base Color',trough,(.003,.002,.001))
            layer('Roughness',trough,(.72,)*3)
        else:
            layer('Base Color',pad,(.012,.010,.009))
        layer('Base Color',1.,ramp(grain,.31,.71,.62,1.48),'MULTIPLY')
        bump = next(n for n in tree.nodes if n.type=='BUMP')
        link(grain,bump.inputs['Height'])
        bump.inputs['Distance'].default_value = .048
        bump.inputs['Strength'].default_value = .46
        return

    # Linear polish follows the X stroke on the guide faces and the two
    # slide feet. Leave the lower cast shell matte without crossing scratches.
    brush = noise((.33,9.,9.))
    runner = mul(band(x,21.61,8.4,9.),band(z,4.64,.33,.61))
    runner = mul(runner,ramp(side,2.43,2.84,1.,0.))
    # The scanner corner and the aft rolled shoulder are handled most.
    rim = mul(band(x,5.,4.85,5.65),band(z,1.,2.23,2.86))
    rim = mul(rim,ramp(side,2.94,3.4))
    heel = mul(band(x,-6.,5.6,6.25),ramp(z,1.3,4.))
    contact = op('MAXIMUM',runner,mul(lip,op('MAXIMUM',rim,heel)))
    glint = mul(contact,ramp(brush,.31,.68,.21,.84))
    layer('Base Color',glint,(.32,.307,.283))
    layer('Roughness',glint,(.205,)*3)
    layer('Metallic',glint,(.86,)*3)
    layer('Roughness',runner,ramp(brush,.32,.68,.38,.19))
    layer('Base Color',mul(lip,ramp(grain,.5,.69,0.,.53)),(.39,.36,.33))
