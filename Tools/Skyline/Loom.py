"""Deterministic tileable market finishes and a surveyed road-wear mask.
Generated in linear geometry space. TGA stores pigment as sRGB and roughness
in alpha, with a companion tangent-space DirectX normal. No external images.
"""
import struct

# Projection repeat in cm. Yards and cargo keep the grain scale of real boards.
weaves={'Limewash':725,'Packing':226,'BluePine':227,'Flax':118,'Kilim':90,'Sienna':118}

def textile_map(key,pixels):
    n,m,c=pixels.shape
    header=struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,m,n,32,40)
    path=out/('T_SC_'+key+'.tga')
    data=(np.clip(pixels,0,1)*255+.5).astype('B')
    path.write_bytes(header+data[:,:,[2,1,0,3]].tobytes())
    return str(path)

def yarn_material(name,tex,norm):
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    nt=mat.node_tree
    inputs=nt.nodes.get('Principled BSDF').inputs
    if name=='Wool':inputs['Sheen Weight'].default_value=.17
    for path,bump in ((tex,False),(norm,True)):
        src=nt.nodes.new('ShaderNodeTexImage')
        src.image=bpy.data.images.load(path)
        src.image.alpha_mode='CHANNEL_PACKED'
        src.location=(-1080,-205 if bump else 300)
        if bump:
            src.image.colorspace_settings.name='Non-Color'
            inv=nt.nodes.new('ShaderNodeVectorMath')
            inv.operation='MULTIPLY_ADD'
            inv.inputs[1].default_value=(1,-1,1)
            inv.inputs[2].default_value=(0,1,0)
            inv.location=(-750,-200)
            nm=nt.nodes.new('ShaderNodeNormalMap')
            nm.location=(-444,-166)
            nt.links.new(src.outputs[0],inv.inputs[0])
            nt.links.new(inv.outputs[0],nm.inputs[1])
            nt.links.new(nm.outputs[0],inputs['Normal'])
        else:
            nt.links.new(src.outputs[0],inputs['Base Color'])
            nt.links.new(src.outputs[1],inputs['Roughness'])

def woven_surfaces():
    seed=np.random.default_rng(1847)
    def wave(nx,ny=None):
        ny=ny or nx
        def knots(k):
            t=np.arange(n,dtype='f')*(k/n)
            i=t.astype('i')
            f=t-i
            return i,(i+1)%k,f*f*(3-2*f)
        a=seed.standard_normal((ny,nx),dtype='f')
        i,j,u=knots(nx)
        l,r,v=knots(ny)
        row=(1-u)*a[:,i]+u*a[:,j]
        return row[l]*(1-v[:,None])+row[r]*v[:,None]
    def blend(a,b,t):
        return np.asarray(a,dtype='f')+(np.asarray(b,dtype='f')-np.asarray(a,dtype='f'))*t[:,:,None]
    def clamp(t):return np.clip(t,0.,1.)
    for name in weaves:
        n=2048 if name=='Limewash' else 1024
        x=np.arange(n,dtype='f')[None,:]/n
        y=x.T
        broad=wave(4)+wave(9)*.56+wave(20)*.28
        fine=wave(48)*.39+wave(128)*.24+wave(382)*.16
        grain=seed.standard_normal((n,n),dtype='f')
        if name=='Limewash':
            # Irregular chalk islands over an ochre earth render. The chips have
            # dark undercut edges, hairline striations and vertical rain marks.
            grit=wave(13)+.67*wave(29)+fine*.89+grain*.105
            outline=.68*broad+.64*grit+.16*wave(450,6)
            holes=clamp(8*(outline-1.13))
            chips=clamp(10*(outline-1.23))
            pigment=blend([.849,.788,.682],[.57,.432,.313],holes)
            stain=clamp(.29*wave(133,6)+.2*wave(55,9)+.17*broad-.18)
            light=1-.21*(holes-chips)+.025*grain+.03*broad+.055*fine-.14*stain
            height=.68-.43*holes+.014*grain+.045*fine+.032*grit
            rough=.84+.043*grit
        elif name in ('Packing','BluePine'):
            # Saw marks, narrow age lines and the elliptical grain around knots.
            vertical=name=='BluePine'
            a,b=(y,x) if vertical else (x,y)
            bend=wave(3,27)
            if vertical:bend=bend.T
            along=wave(11,476)+.57*wave(73,217)+.32*wave(6,784)
            if vertical:along=along.T
            rings=0.
            for s,t in ((.29,.26),(.81,.82),(.69,.51),(.13,.68)):
                dist=np.sqrt(((a-s)*.62)**2+(b-t)**2)
                rings=rings+np.cos(990*dist+2*bend)*np.exp(-dist*49)
            stria=np.sin(tau*(b*119+2.1*bend+fine*.09)+rings*1.7)
            scratch=clamp(-along-.85)
            light=.98+.12*broad+.058*along+.034*stria-.113*scratch-.36*rings+.037*grain
            fleck=clamp(5*(.74*broad+.52*along+fine+.13*grain-1.33))
            pigment=blend([.297,.435,.524] if vertical else [.629,.481,.335],[.667,.525,.38],fleck)
            height=.53+along*.058+.035*stria-.09*scratch-.12*fleck+.023*grain
            rough=.67+.041*along+.11*fleck
        else:
            warp=np.cos(tau*245*x+.5*np.sin(tau*6*y))
            weft=np.sin(tau*247*y+.43*np.cos(tau*3*x))
            woven=warp*weft+.37*warp+.23*weft
            nap=wave(221,4)+wave(4,221)
            light=.955+.085*woven+.039*nap+.047*broad+.035*grain+.04*fine
            height=.46+.095*woven+.026*nap+.035*grain
            rough=.855+.046*woven
            pigment=np.array([.883,.799,.658] if name=='Flax' else [.623,.324,.209],dtype='f')
            if name=='Kilim':
                # A stepped rosette, opposing hooks and narrow guard borders.
                def diamond(repeat):
                    return abs((x*repeat+.5)%1-.5)+abs((y*repeat+.5)%1-.5)
                d=np.floor(diamond(2)*32)/32
                band=np.minimum(y,1-y)
                pigment=blend([.439,.158,.109],[.143,.232,.225],((d<.31)|(d>.78))| (band<.126))
                for mask,col in [((abs(d-.31)<.022)|(abs(d-.71)<.021),[.794,.584,.311]),
                      ((abs(d-.2)<.032)|(abs(d-.51)<.018)|(diamond(10)<.18),[.673,.442,.27]),
                      ((abs(band-.136)<.011)|(abs(band-.024)<.006),[.819,.697,.493]),
                      ((band<.11)&(diamond(16)<.32),[.743,.411,.226])]:
                    pigment[np.broadcast_to(mask,(n,n))]=col
        tex=textile_map(name,np.dstack((pigment*light[:,:,None],rough)))
        du=np.roll(height,1,1)-np.roll(height,-1,1)
        dv=np.roll(height,1,0)-np.roll(height,-1,0)
        vec=np.dstack((du,dv,np.ones_like(height)))
        vec/=np.linalg.norm(vec,axis=2)[:,:,None]
        norm=textile_map(name+'_N',np.dstack((.5+.5*vec,np.ones_like(height))))
        yarn_material(name,tex,norm)
    yarn_material('Wool',*wool_atlas())
    # A continuous 13.77 m x 69.12 m wear map. U increases east, V south.
    n=2048
    u=833+np.arange(n,dtype='f')[None,:]*102/n
    v=34+np.arange(n,dtype='f')[:,None]*512/n
    noise=wave(19,71)+.62*wave(43,193)+.29*wave(221,844)+.13*wave(640,1482)
    cloud=wave(6,25)+.55*wave(19,37)
    left=846+.9*np.sin(v*.11)
    right=932-15*clamp((v-352)/13)+.8*np.cos(v*.086)
    margin=np.minimum(u-left,right-u)
    path=886+5*np.sin(v*.026)+4*np.cos(v*.051)
    cart=np.abs(np.abs(u-path)-4.25+.14*noise)
    # Stone crowns, cross traffic and loose grit break the imprint. The two
    # wheels leave unequal pressure marks and a faint dusty ridge to either side.
    crown=wave(94,457)
    pressure=clamp(.59+.32*wave(16,74)+.31*noise-.48*crown)
    track=clamp((1.26+.33*noise-cart)*1.38)*pressure*clamp(.72+.36*cloud+.12*noise)
    drain=clamp((4.7+noise-abs(u-851-.84*np.cos(v*.11)))*.42)
    accumulation=clamp(.116+.155*cloud+.102*noise+.47*clamp(1-margin/14)+.39*drain)
    fade=clamp((v-48)/30)*clamp((514-v)/50)*clamp((u-833)/6)*clamp((935-u)/5)
    pigment=blend([.825,.698,.517],[.397,.333,.259],clamp(.94*track+.41*drain))
    pigment*=1+.076*noise[:,:,None]
    path=textile_map('Carriage',np.dstack((pigment,fade*clamp(accumulation+.47*track))))
    traffic=bpy.data.images.load(path)
    traffic.alpha_mode='CHANNEL_PACKED'
    traffic.name='T_SC_Carriage.tga'
    return traffic

def wheel_marks(nodes,shader,base,traffic):
    # Ground-only material. Read position in the mirrored Blender survey.
    geo=shader('NewGeometry',-1610,1020)
    axes=shader('SeparateXYZ',-1400,1020)
    nodes.links.new(geo.outputs['Position'],axes.inputs[0])
    uv=shader('CombineXYZ',-1010,1020)
    for i,(k,scale,offset) in enumerate([(1,-1/(13.5*102),-321/102),(0,1/(13.5*512),34/512)]):
        mul=shader('Math',-1200,1000-i*188)
        mul.operation='MULTIPLY_ADD'
        nodes.links.new(axes.outputs[k],mul.inputs[0])
        mul.inputs[1].default_value=scale
        mul.inputs[2].default_value=offset
        nodes.links.new(mul.outputs[0],uv.inputs[i])
    tex=shader('TexImage',-811,1050)
    tex.image=traffic
    tex.extension='CLIP'
    nodes.links.new(uv.outputs[0],tex.inputs[0])
    mix=shader('MixRGB',-337,619)
    nodes.links.new(tex.outputs[1],mix.inputs[0])
    nodes.links.new(base,mix.inputs[1])
    nodes.links.new(tex.outputs[0],mix.inputs[2])
    return mix.outputs[0]
