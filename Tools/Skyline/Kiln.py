"""Procedural underglaze and fruit skin textures for the Blender/Unreal market.
Texture U follows the wheel, V is the thrown height. Alpha stores roughness.
Each quadrant of the ceramic atlas is one complete wrap, including bleed."""
import numpy as np

def swatch(name,tiles,seed):
    rng=np.random.default_rng(seed)
    n=1024 if name=='Faience' else 512
    v,u=np.mgrid[0:n,0:n].astype(np.float32)/(n-1)
    v=(v-.025)/.95
    def noise(x,y):
        source=rng.standard_normal((y+1,x+1)).astype(np.float32)
        source[:,-1]=source[:,0]
        i,j=np.minimum((u*x).astype(int),x-1),np.minimum((np.clip(v,0,1)*y).astype(int),y-1)
        a,b=u*x-i,np.clip(v,0,1)*y-j
        a,b=a*a*(3-2*a),b*b*(3-2*b)
        return (1-b)*((1-a)*source[j,i]+a*source[j,i+1])+b*((1-a)*source[j+1,i]+a*source[j+1,i+1])
    cloud=noise(16,6)*.5+noise(36,17)*.22+noise(112,49)*.13
    ripple=noise(8,120)
    fleck=rng.standard_normal(u.shape)
    output=np.ones((2*n,2*n,4),dtype=np.float32)
    for index,pal in enumerate(tiles):
        def rgb(h):return np.array([int(h[i:i+2],16)/255. for i in (0,2,4)])
        base,accent,ink,cream,ochre=map(rgb,pal)
        dye=np.broadcast_to(base,(n,n,3)).copy()
        def touch(mask,col):dye[mask]=col
        if name=='Faience':
            # Watercolour-like variation under a glossy transparent glaze.
            t=v+.0025*np.sin(tau*5*u)+.0018*cloud+.00085*fleck
            w=u+cloud*.0019+.0012*np.sin(tau*v*2)
            touch((t<.16)|(t>.83),ink)
            touch((t>.20)&(t<.78),base)
            for z,r,c in ((.083,.015,ochre),(.115,.008,cream),(.18,.016,cream),(.208,.009,ink),
                          (.246,.022,accent),(.254,.005,ochre),(.742,.014,ochre),(.772,.006,cream),
                          (.832,.014,cream),(.907,.008,ochre),(.951,.022,accent),(.982,.009,cream)):
                touch(abs(t-z)<r,c)
            for z in (.302,.687,.873):
                phase=32*w+index*.25
                f=abs((phase%1)-.5)*2
                touch(abs(t-z+.042*(f-.5))<.009,cream)
                touch(((t-z-.008)**2+(f-.82)**2*.005)<.00012,ochre)
            # Alternating rosettes and stepped lozenges with contrasting outlines.
            x=((w*8+.5)%1-.5)*2
            y=(t-.495)/.172
            theta=np.arctan2(y,x)
            rad=np.hypot(x,y)
            d=abs(x)*.92+abs(y)
            for cutoff,col in ((.992,ink),(.931,cream),(.84,accent),(.755,ink)):
                touch(d<cutoff,col)
            petal=rad/(.485+.135*np.cos(theta*(8 if index%2==0 else 6)))
            touch(petal<1.04,ochre)
            touch(petal<.885,cream)
            touch(petal<.61,accent)
            touch(rad<.16,ink)
            touch(rad<.087,ochre)
            for j in (-1,1):
                for k in (-1,1):
                    a=x+.685*j
                    b=y+.56*k
                    touch((a*a+b*b)<.026,cream)
                    touch((a*a+b*b)<.008,accent)
            wear=cloud*.085+fleck*.023+ripple*.024
            touch(fleck>2.83,rgb('985637'))
            rough=.285+.052*cloud+.02*ripple+.09*(fleck>2.26)
        else:
            mottling=np.clip(.3+.3*cloud+.29*np.cos((u*3+.25*v)*tau)+.15*v,0,1)
            dye=dye*(1-mottling[:,:,None])+accent*mottling[:,:,None]
            touch(fleck>2.48,ochre)
            touch(fleck<-2.72,ink)
            wear=.1*cloud+.053*fleck+.063*np.sin(v*pi)
            rough=.45+.09*cloud+.055*fleck
        region=output[(index//2)*n:(index//2+1)*n,(index%2)*n:(index%2+1)*n]
        region[:,:,:3]=np.power(np.clip(dye*(1+wear[:,:,None]),0,1),2.2)
        region[:,:,3]=np.clip(rough,.15,.76)
    # Export straight sRGB RGB with an independent, linear roughness plane.
    # An opacity-aware writer would unpremultiply RGB by the roughness.
    import zlib,struct
    pixels=np.flipud(output).copy()
    pixels[:,:,:3]=np.power(pixels[:,:,:3],1/2.2)
    buf=np.rint(pixels*255).astype(np.uint8)
    def chunk(key,value):
        return struct.pack('>I',len(value))+key+value+struct.pack('>I',zlib.crc32(key+value))
    header=struct.pack('>IIBBBBB',2*n,2*n,8,6,0,0,0)
    data=zlib.compress(b''.join(b'\x00'+row.tobytes() for row in buf),3)
    path=str(out/('T_SC_'+name+'.png'))
    Path(path).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+chunk(b'IDAT',data)+chunk(b'IEND',b''))
    image=bpy.data.images.load(path)
    image.alpha_mode='CHANNEL_PACKED'
    m=bpy.data.materials.new(name)
    m.use_nodes=True
    m.diffuse_color=(.12,.38,.65,1)
    nodes=m.node_tree
    shader=nodes.nodes.get('Principled BSDF')
    sample=nodes.nodes.new('ShaderNodeTexImage')
    sample.image=image
    sample.location=(-600,350)
    nodes.links.new(sample.outputs['Color'],shader.inputs['Base Color'])
    nodes.links.new(sample.outputs['Alpha'],shader.inputs['Roughness'])

def kiln():
    swatch('Faience',[
        ('bb4928','138582','562321','ffe6b7','f49e25'),
        ('1644a3','11b1b2','091d52','fff4d5','ffb32e'),
        ('04857e','92bd43','073849','fff1d0','f7aa20'),
        ('de742e','094d83','7f291f','fff3d5','f9c351')],742)
    swatch('Peel',[
        ('f96107','ffb115','9b3905','ffe2bb','ffd36b'),
        ('529a0b','c6d81a','246003','effaad','e8ed84'),
        ('b70b15','ef421c','6b0b07','fce9bb','fcaf64'),
        ('ffbe05','ffe841','b07e08','fff3b5','fff7a3')],519)

# Each mesh carries the same cylindrical coordinates before and after fracture.
pot_heights={'Tree':74,'Cactus':70,'Flowers':44,'Jug':58}
wheel={}
def ceramic_uv(name,co,mid,axis):
    item=name.removeprefix('SM_SC_Loose')
    if item in wheel:
        index,h,offset=wheel[item]
        x,y,z=co.x+offset.x,-co.y+offset.y,co.z+offset.z
        cy=-mid.y+offset.y
    else:
        index,h=fruit_types.index(item),12.
        x,y,z,cy=co.x,-co.y,co.z,-mid.y
    t=atan2(y,x)/tau+.5
    if x<0 and abs(y)<.001:t=1. if cy>0 else 0.
    v=z/h+.5
    if axis==2 and abs(z/h)>.406 and abs(mid.z+(offset.z if item in wheel else 0)-z)<.0001:
        # Polar caps have no well-defined longitude.
        t=.5+.45*x/h
        v=(.976 if z>0 else .024)+.035*y/h
    return ((index%2+.005+.99*t)*.5,(index//2+.025+.95*min(1,max(0,v)))*.5)


def glazed_vessel(key,h):
    wheel[key]=(list(pot_heights).index(key),h,V((0,0,0)))
    o=-up*h*.5
    turned(o,[(h*z,h*r) for z,r in [(0,.247),(.05,.25),(.09,.23),(.16,.255),
        (.32,.345),(.48,.401),(.56,.41),(.66,.398),(.78,.35),(.88,.285),
        (.94,.283),(.955,.317),(.985,.324),(1,.316),(1,.267),(.92,.24),(.74,.285)]],'Faience',48)
    tube(o+up*h*.772,o+up*h*.92,.254*h,'Ink',24)
    return o+up*h*.91

def sherd(key,band,h):
    # Three curved profiles with jagged abutting edges around six sectors.
    # Store local centres in the same units as the runtime scatter.
    z0,r0=[(.16,.269),(.505,.386),(.844,.326)][band]
    origin=V((r0,0,z0-.5))*h
    name=key+['Foot','Body','Lip'][band]
    wheel[name]=(list(pot_heights).index(key),h,origin)
    def vertex(i,j,inner):
        a=(j/8-.5)*tau/6
        first=.323+.064*sin(5*a*6)+.044*cos(a*12)
        last=.701+.065*cos(a*18)-.03*sin(a*12)
        z=[[.015,.09,.18,first],[first,.438,.556,last],[last,.795,.889,.94,.973,1.]][band][i]
        r=np.interp(z,[0,.09,.32,.48,.56,.66,.78,.88,.94,.973,1],
                      [.25,.23,.345,.401,.41,.398,.35,.285,.283,.324,.316])
        ang=a+.112*sin(17*z)+.048*cos(23*z)
        return h*(radial(ang)*(r-inner*(.038 if z<.95 else .048))+up*(z-.5))-origin
    n=[4,4,6][band]
    points=[vertex(i,j,b) for b in (0,1) for i in range(n) for j in range(9)]
    faces=[]
    off=n*9
    for i in range(n-1):
        for j in range(8):
            a=i*9+j
            faces.append((a,a+1,a+10,a+9))
    outside=len(faces)
    faces.extend(tuple(k+off for k in f) for f in faces[:])
    for row in (range(9),range(off-9,off),range(0,off,9),range(8,off,9)):
        for a,b in zip(row,row[1:]):faces.append((a,b,b+off,a+off))
    poly(points,faces,'Faience')
    cols[-len(faces)+outside:]=['Clay']*(len(faces)-outside)
    return name

