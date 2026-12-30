"""Blender 5.3. Build the complete ModArena arsenal in cm, X into the bore.
Run in a clean headless process. No network or external models are used.
"""
import bpy, bmesh, re, math, json, os
from math import sin, cos, pi, radians, sqrt
from mathutils import Vector, Matrix
from pathlib import Path
from contextlib import contextmanager

OUT=Path(os.environ.get("MA_ATELIER",r"C:\MA-Work\Atelier153"))
SRC=Path(__file__).resolve().parents[3]/'Source/ModArena'
OUT.mkdir(exist_ok=True,parents=True)
# Work in linear values. The outer coat and the light are matched to each model.
finishes={
    'Oxide':     ((.041,.054,.069), .82,.31),
    'Steel':     ((.20,.235,.265),  .92,.245),
    'Nickel':    ((.53,.565,.60),   .94,.19),
    'Copper':    ((.67,.266,.095),  .9,.23),
    'Bronze':    ((.49,.323,.109),  .88,.29),
    'Grip':      ((.016,.019,.023), .025,.71),
    'Ceramic':   ((.60,.65,.63),    .19,.30),
    'Glass':     ((.008,.063,.10),  .65,.09),
    'Walnut':    ((.216,.066,.024), .02,.36),
    'Lining':    ((.005,.007,.009), .16,.55),
    'Signal':    ((.17,.22,.29),    .59,.31),
    'Ion':       ((.025,.77,1),     .13,.18),
}
O,S,N,C,B,G,W,L,H,D,A,I=finishes.keys()
# key, mechanical family, coat sRGB, light sRGB, travel cm/degrees,
# cycle seconds, rear stock length, rail/optic pattern, body half width
specs="""
Pulse         carbine   535e69 ffb54b  2.2 .105 12 ghost  2.26
Tide          pump      712331 ffa748  5.4 .545 13 twin   4.25
Nova          rotor     973c1e ffa527 72.0 .195 10 drum   3.78
Flux          saw       335968 24f8ec 90.0 .34   6 claw   3.15
Comet         cylinder  a33721 ff4e28 60.0 .525  9 arc    4.10
Vortex        launcher  a9491b ff7924  3.7 .53  11 hex    4.32
Arc           coil      066483 46dcff 60.0 .17   8 fork   3.17
Prism         cannon    286580 43f9ff  5.0 .72  11 azure  8.31
Eclipse       field     086044 35ffa9 45.0 .28  11 crown  4.40
BFG10K        cannon    1b593a 28ff6a  5.5 .20  12 azure  6.40
Lance         cannon    463969 9e91ff  6.0 .64  10 violet 8.05
Rime          rail      88aaaa 72e6ff  3.8 .55   9 frost  3.10
Surge         coil      66284a ff448a 45.0 .29   8 corona 3.14

Duet          slide     26736a 66ffe6  3.0 .18   5 twin   4.81
Loop          coil      711735 f53277 60.0 .345 11 halo   3.54
Vault         field     706033 b5fd47 60.0 .43  10 bio    4.00
Chorus        rotor     8d472a ff9953 90.0 .185  8 twin   3.50
Needle        bolt      51465c b694ff  5.8 .62  13 long   2.48
Nexus         rail      274d86 58adff  3.6 .42   9 lens   3.18
Bloom         flak      b87519 ffb126  4.6 .47  10 bloom  4.60
Wisp          rockets   6d3032 ff6741 60.0 .49   9 salvo  4.47
Crown         launcher  7f532c ffd05a  4.5 .83  13 can    4.91
ImpactHammer  piston    915626 ff9125  7.8 .36   9 piston 3.40
Minigun       rotor     625345 ff9c36 60.0 .175 10 six    4.22
Translocator  disk      217072 45fbff 90.0 .33   4 disc   2.75

Swift         carbine   3c5543 a5fbb9  2.0 .105  9 scout  2.14
Bastion       pump      635d3c ffbc44  6.1 .52  13 trench 2.84
Mender        syringe   a3c1b1 47ffbb  3.3 .21   8 cross  2.66
Anchor        cylinder  51533c ffa84b 60.0 .56   7 drum   3.92
Kite          bolt      435445 bbeaff  4.0 .37   9 short  2.42
Weaver        carbine   454957 bc78ff  2.5 .116  8 box    2.52
Flamethrower  flame     78412b ff7326  1.8 .15   8 pilot  3.10
Incendiary    launcher  724332 ff5c24  3.6 .51   8 napalm 3.75
Tranquilizer  syringe   526d5f 30faaa  2.0 .30   4 vial   1.84
Wrench        jaw       8b5427 ffd16b  1.7 .37   5 jaw    1.66
RailPistol    slide     406471 46edff  2.4 .235  5 diode  1.88

Spark         slide     454950 ffc567  3.1 .14   4 carry  1.56
Wave          carbine   534e45 ffd66c  2.8 .115 13 ak     2.03
SaltPrism     bolt      505947 b5fbbc  7.5 .77  15 marks  2.32
Skip          carbine   353b46 79ede6  2.3 .104  7 pdw    1.89
Reach         carbine   716452 b2e59d  3.3 .217 13 dmr    2.21
Fold          pump      454145 ffb679  4.5 .44  11 over   1.91
Chime         carbine   4f574f ffc062  2.9 .165 10 belt   2.49
Knot          blade     444a48 ff693a  2.0 .24   5 blade  1.14
Veil          slide     323a38 76ddc9  2.6 .161  4 quiet  1.64
M4A1S         carbine   2d343d 42b4ff  2.6 .095 13 quiet  2.08
Deagle        slide     6e747c ffd270  3.6 .245  5 carry  1.88
"""
rows=[s.split() for s in specs.splitlines() if s]
assert len(rows)==47
forms=dict(Swift='Courier',Bastion='Warden',Lance='Beam',Rime='Frost')
def vec(s):
    return tuple(float(x) for x in s.split(','))
view=(SRC/'ArenaViewModel.cpp').read_text()
grips=(SRC/'ArenaGripPose.cpp').read_text()
mu={n:vec(v) for n,v in re.findall(r'case EForm::(\w+): return \{([0-9.,-]+)\}',view.split('FVector Muzzle(')[1].split('default:')[0])}
hand={n:(vec(r),vec(f) if f else None) for n,r,f in re.findall(r'case EForm::(\w+):\s+\{ static const FContact C\{\{([^}]+)\}, \{([^}]*)\}',grips)}
mag={n:(vec(g),float(a)) for n,g,a in re.findall(r'case EForm::(\w+): return \{\{([^}]+)\},([^,]+),',(SRC/'ArenaReloadMotion.cpp').read_text())}
assert len(mu)==47 and len(hand)==47 and len(mag)==9,(len(mu),len(hand),len(mag))
def linear(h):
    return tuple(((int(h[i:i+2],16)/255+.055)/1.055)**2.4 for i in (0,2,4))

# Piecewise machined solids. Each modelling operation produces a closed
# manifold. The bevel is cut before combining the solids into rigid groups.
class Geometry:
    def __init__(self):
        self.v,self.f,self.s=[],[],[]
        self.islands=0
    def solid(self,verts,faces,finish,edge=0,steps=2):
        bm=bmesh.new()
        vs=[bm.verts.new(v) for v in verts]
        for f in faces: bm.faces.new([vs[i] for i in f])
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces[:])
        if edge:
            ed=[e for e in bm.edges if e.is_manifold and e.calc_face_angle(0)>.54]
            if ed:
                bmesh.ops.bevel(bm,geom=ed,offset=edge,segments=steps,profile=.52,affect='EDGES',clamp_overlap=True)
        bm.verts.index_update()
        base=len(self.v)
        self.v.extend([tuple(v.co) for v in bm.verts])
        for poly in bm.faces:
            if poly.calc_area()>1.e-8:
                self.f.append(tuple(base+v.index for v in poly.verts))
                self.s.append(finish)
        self.islands+=1
        bm.free()
    def object(self,label,materials,pivot=(0,0,0)):
        data=bpy.data.meshes.new(label)
        data.from_pydata([Vector(v)-Vector(pivot) for v in self.v],[],self.f)
        data.update()
        assert len(data.polygons)==len(self.s)
        used=[key for key in finishes if key in self.s]
        for key in used: data.materials.append(materials[key])
        uv=data.uv_layers.new(name='UV0')
        for p,key in zip(data.polygons,self.s):
            p.material_index=used.index(key)
            axis=max(range(3),key=lambda k:abs(p.normal[k]))
            for i in p.loop_indices:
                pos=data.vertices[data.loops[i].vertex_index].co
                uv.data[i].uv=(pos[1 if axis==0 else 0]/12,pos[1 if axis==2 else 2]/12)
        data.set_sharp_from_angle(angle=radians(54))
        obj=bpy.data.objects.new(label,data)
        bpy.context.scene.collection.objects.link(obj)
        obj.location=pivot
        bpy.context.view_layer.objects.active=obj
        for p in data.polygons:p.use_smooth=True
        w=obj.modifiers.new('Machined normals','WEIGHTED_NORMAL')
        w.keep_sharp=True
        w.weight=56
        bpy.ops.object.modifier_apply(modifier=w.name)
        return obj

@contextmanager
def group(which):
    global dest
    before=dest
    dest=which
    try:yield
    finally:dest=before

def loft(rings,m,e=0):
    n=len(rings[0]); h=len(rings)
    faces=[tuple(range(n)),tuple(range((h-1)*n,h*n))]
    for i in range(h-1):
        for j in range(n):
            a=n*i+j;b=n*i+(j+1)%n
            faces.append((a,b,b+n,a+n))
    dest.solid(sum(rings,[]),faces,m,e,2)
def section(w,h,r):
    c=min(w,h)*r
    return [(-w+c,-h),(w-c,-h),(w,-h+c),(w,h-c),(w-c,h),(-w+c,h),(-w,h-c),(-w,-h+c)]
def hull(stations,m,e=.065,cut=.41):
    # station: longitudinal position, centre height, half width, half height
    loft([[(x,y,z+t) for y,t in section(w,h,cut)] for x,z,w,h in stations],m,e)
def panel(pts,y,w,m,e=.05):
    loft([[(x,yy,z) for x,z in pts] for yy in (y-w/2,y+w/2)],m,e)
def box(x,y,z,l,w,h,m,e=.055,tilt=0,roll=0):
    mat=Matrix.Rotation(radians(roll),3,'X')@Matrix.Rotation(radians(tilt),3,'Y')
    verts=[tuple(Vector((x,y,z))+mat@Vector((a*l/2,b*w/2,c*h/2))) for a in (-1,1) for b,c in ((-1,-1),(1,-1),(1,1),(-1,1))]
    loft([verts[:4],verts[4:]],m,min(e,min(l,w,h)*.32))
def tube(x,y,z,l,r,m,bore=0,n=24,axis='X',e=.04):
    dirs={'X':(1,0,0),'Y':(0,1,0),'Z':(0,0,1)}
    rod(Vector((x,y,z))-Vector(dirs[axis])*l/2,Vector((x,y,z))+Vector(dirs[axis])*l/2,r,m,bore,n,e)
def rod(start,end,r,m,bore=0,n=16,e=.04):
    p,q=Vector(start),Vector(end)
    v=(q-p).normalized()
    a=v.orthogonal().normalized()
    b=v.cross(a)
    def hoop(point,radius):
        return [tuple(point+radius*(a*cos(j*2*pi/n)+b*sin(j*2*pi/n))) for j in range(n)]
    face=[]
    if bore:
        verts=hoop(p,r)+hoop(q,r)+hoop(q,bore)+hoop(p,bore)
        for j in range(4):
            k=(j+1)%4
            for i in range(n):
                h=(i+1)%n
                face.append((j*n+i,j*n+h,k*n+h,k*n+i))
        dest.solid(verts,face,m,min(e,(r-bore)*.28,(p-q).length*.25),1)
    else:
        loft([hoop(p,r),hoop(q,r)],m,min(e,r*.22,(p-q).length*.25))
def band(x,z,l,r,w,h,m,angle,slant=0):
    box(x,-r*sin(angle),z+r*cos(angle),l,w,h,m,.045,slant,math.degrees(angle))
def fold_around(count,x,z,l,r,w,h,m,angle=0):
    for j in range(count):band(x,z,l,r,w,h,m,angle+j*2*pi/count)
def screw(x,y,z,r=.23):
    s=1 if y>0 else -1
    tube(x,y,z,.11,r,S,0,12,'Y',.023)
    tube(x,y+.058*s,z,.015,r*.51,D,0,6,'Y',0)
def pin_pair(x,w,z,r=.23):
    for s in (-1,1):screw(x,w*s,z,r)
def line(p,q,y,w,h,m):
    x0,z0=p;x1,z1=q
    box((x0+x1)/2,y,(z0+z1)/2,math.hypot(x1-x0,z1-z0),w,h,m,.024,
        -math.degrees(math.atan2(z1-z0,x1-x0)))
def stripes(x,y,z,n,m,step=.52,length=1.1,tilt=24):
    for i in range(n):box(x+step*i,y,z,.22,.085,length,m,.026,tilt)
def crown(x,y,z,r,m,inner=.62):
    tube(x-.77,y,z,1.50,r,m,r*inner,24)
    tube(x-.12,y,z,.25,r*1.03,S,r*inner,24)
    tube(x-1.37,y,z,.09,r*inner+.02,D,0,24,e=0)
def oval(a,b,p=.68,n=28):
    def curve(v):return math.copysign(abs(v)**p,v)
    return [(a*curve(cos(i*2*pi/n)),b*curve(sin(i*2*pi/n))) for i in range(n)]

def spline(points,steps=4):
    # Cubic Bezier segments. Keep the tangents within the neighbouring
    # sections so tight changes of thickness never turn a shell inside out.
    points=list(map(Vector,points))
    for i,(a,b) in enumerate(zip(points,points[1:])):
        m=(b-points[max(0,i-1)])*.5
        n=(points[min(i+2,len(points)-1)]-a)*.5
        for j,d in enumerate(b-a):
            for tangent in (m,n):
                tangent[j]=0 if tangent[j]*d<=0 else math.copysign(min(abs(tangent[j]),1.8*abs(d)),d)
        for j in range(steps):
            t=j/steps
            yield a*(1-t*t*(3-2*t))+b*t*t*(3-2*t)+t*(1-t)*((1-t)*m-t*n)
    yield points[-1]

def shell(st,m,y=0,p=.68,n=28,steps=4):
    loft([[(x,y+dy,z+dz) for dy,dz in oval(w,h,p,n)] for x,z,w,h in spline(st,steps)],m)

def inset(start,end,y,z,w,h,m,rise=0,p=.76):
    l=end-start
    shell([(start,z,w*.35,h*.22),(start+.13*l,z+.1*rise,w,h),
           (end-.19*l,z+.81*rise,w,h),(end,z+rise,w*.34,h*.19)],m,y,p,16,3)

def hose(points,r,m,n=12):
    pts=list(spline(points,5))
    rings=[]
    for i,v in enumerate(pts):
        tangent=(pts[min(i+1,len(pts)-1)]-pts[max(0,i-1)]).normalized()
        if i==0:u=tangent.orthogonal().normalized()
        b=tangent.cross(u).normalized()
        u=b.cross(tangent)
        rings.append([tuple(v+u*y+b*z) for y,z in oval(r,r,1,n)])
    loft(rings,m)

def grip(x,z,pistol=False):
    h=5.35 if pistol else 4.48
    if kind=='cannon':
        cannon_grip(x,z,pistol)
        return
    def palm(st,m):
        loft([[(x+shift+dx,dy,z+t) for dx,dy in oval(w,r,.72,24)] for t,shift,w,r in spline(st,3)],m)
    palm([(-h-.28,-1.3,2.06,1.38),(-h+.47,-1.04,2.51,1.78),(-h+2,-.63,2.18,1.63),
          (-.11,0,2.29,1.83),(2.,.64,2.06,1.62),(h,.84,2.58,1.65),(h+.75,.77,2.74,1.37)],O)
    palm([(-h-.42,-1.2,2.19,1.5),(-h-.12,-1.16,2.66,1.87),(-h+.34,-1.03,2.59,1.86)],S if sci else G)
    for s in (-1,1):
        shellgrip=[(-h+.57,-1.04,1.66,.37),(-2.,-.41,1.73,.41),(0,0,1.77,.46),
                   (2.1,.42,1.48,.32),(h-.83,1.28,1.24,.16)]
        loft([[(x+k+dx,s*(1.45+dy),z+t) for dx,dy in oval(w,r,.9,16)]
            for t,k,w,r in spline(shellgrip,3)],G)
        for j in range(6):
            t=j*.97-3.07
            inset(x+t*.27-1.27,x+t*.27+.84,s*(1.86-.014*t*t),z+t,.084,.074,O,.46)
        screw(x-.76,1.85*s,z-h+1.11,.21)
    if kind in ('blade','jaw','saw'):return
    t=z+h
    hose([(x+1.1,0,t-3.26),(x+4.8,0,t-3.51),(x+6.63,0,t-3.03),
          (x+7.28,0,t-1.48),(x+7.38,0,t+.75)],.41,O)
    hose([(x+4.48,0,t+.63),(x+3.78,0,t-.83),(x+3.94,0,t-1.83),(x+4.51,0,t-2.33)],.33,B if sci else S)
    tube(x+4.13,0,t+.14,3.21,.54,S,axis='Y')

def cannon_grip(x,z,pistol):
    h=5.35 if pistol else 4.48
    top=z+h
    panel([(x-1.22,top),(x+3.5,top),(x+1.45,z-h),(x-3.03,z-h)],0,3.14,O,.24)
    for s in (-1,1):
        panel([(x-1.13,top-.85),(x+2.86,top-.85),(x+.94,z-h+.38),(x-2.43,z-h+.38)],1.56*s,.41,G,.125)
        for j in range(8):
            t=(j-3.5)*.79
            box(x+t*.18,1.79*s,z+t,2.9,.14,.27,G,.061,11)
        screw(x-.86,1.815*s,z-h+.83)
    box(x-.98,0,z-h-.11,4.95,3.59,.7,O,.16)
    box(x+4.5,0,top-3.5,5.1,1.26,.48,O,.13)
    box(x+7,0,top-1.59,.48,1.25,4.3,O,.09,-11)
    box(x+3.92,0,top-1.20,.47,1.03,2.62,S,.12,19)

def stock(x,z,span,pattern):
    # A cheek rest over a telescoping spine, or a pressure accumulator.
    rear=x-span-2.
    if kind not in ('pump','bolt','carbine') and style not in ('can','frost','lens'):
        r=min(width,3.76)
        rear=x-span*.82
        shell([(rear,z-.31,.64,.61),(rear+1,z-.23,r*.64,r*.56),
               (x-1.3,z,r*.9,r*.84),(x+2,z,r*.78,r*.71)],O,p=.94)
        for s in (-1,1):
            shell([(rear+.57,z-.21,.18,.22),(rear+2.15,z+.33,.7,1.18),
                   (x-1.28,z+.68,.97,1.56),(x+1.6,z,.54,.44)],A,s*r*.61)
            hose([(rear+.67,.52*s,z-.1),(rear+1.5,s*r*.49,z+1.07),
                  (x-.15,s*r*.59,z+1.94),(x+2.5,s*r*.51,z+1.69)],.135,I)
        tube(rear+.13,0,z-.25,.77,1.14,S)
        tube(rear-.26,0,z-.25,.19,.94,D)
        tube(rear-.37,0,z-.25,.11,.73,I,.55)
        return
    classic=pattern in ('marks','ak','scout','trench')
    color=H if classic else A
    tube(x-.87,0,z,5.64,1.57,S)
    for i in range(3):tube(x-3.41+i*.62,0,z,.22,1.78,O)
    shell([(rear,z-2.3,1.95,3.68),(rear+2,z-1.88,2.09,3.62),
           (rear+span*.56,z-.43,1.93,2.14),(x-1.38,z-.11,1.53,1.47)],color,p=.64)
    shell([(rear+.32,z+.77,1.87,.43),(rear+2.95,z+1.32,2.11,1.06),
           (x-4.31,z+1.32,1.98,.82),(x-2.19,z+.75,1.16,.32)],G)
    loft([[(rear+dx+.09*t,dy,z+t) for dx,dy in oval(w,h,.74)]
          for t,w,h in spline([(-6.72,.43,1.62),(-5.88,1.15,2.07),(-2.,1.,2.16),(1.4,1.2,2.12),(2,.45,1.69)])],G)
    for s in (-1,1):
        inset(rear+.49,x-2.19,s*1.86,z-1.97,.29,.86,O,1.72)
        inset(rear+1.26,x-4,s*2.14,z-1.81,.065,.132,B if classic else S,1.17)
        screw(rear+2.12,s*2.06,z-3.31,.37)
        tube(rear+1.16,s*1.04,z-4.93,.56,.72,S,.44,16,'Y')

def optic(x,z,long=False):
    # z is the mounting rail
    if long:
        length=18 if style in ('marks','long') else 12
        for s in (-1,1):
            a=x+s*length*.24
            box(a,0,z+1,1.65,3.4,2.3,O)
            tube(a,0,z+3,1.53,1.97,O,1.46,24)
            pin_pair(a,1.71,z+.9,.24)
        tube(x,0,z+3,length,1.46,O)
        for sign in (-1,1):
            c=x+sign*length*.5
            tube(c,0,z+3,3.86,2.02,O,1.57,32)
            tube(c+sign*1.45,0,z+3,.41,2.11,S,1.58,32)
            tube(c+sign*1.49,0,z+3,.10,1.58,L)
            tube(c+sign*.06,0,z+3,.16,2.067,B,1.82)
            fold_around(26,c-sign*.61,z+3,.83,2.027,.23,.10,G)
        tube(x,0,z+4.6,1.89,1.14,S,0,24,'Z')
        tube(x,0,z+5.35,.64,1.25,O,0,24,'Z')
        tube(x,0,z+3,4.54,.99,O,0,24,'Y')
        pin_pair(x,2.31,z+3,.54)
    else:
        box(x,0,z+.41,4.2,3.11,.77,O,.13)
        tube(x,0,z+2.24,2.24,1.88,O,1.49,12)
        tube(x-1.01,0,z+2.24,.19,1.927,S,1.57,12)
        for s in (-1,1):box(x-1.18,s*1.53,z+1.28,.18,.19,.35,I)
        box(x-.27,0,z+1.04,1.24,.16,.73,O)
        tube(x-1.,0,z+1.48,.24,.10,I,0,10)
        pin_pair(x,1.63,z+.38)

def rail(x,z,span,width=2.75):
    box(x,0,z,span,width-.79,.43,O)
    n=max(2,int(span/.94))
    for j in range(n):
        box(x+span*((j+.5)/n-.5),0,z+.31,span/n*.61,width,.46,O,.074)
def rear_gauge(a,z,w):
    # Clearly visible from the player camera, including on sidearms.
    box(a,0,z,.42,w*1.46,1.95,S,.13)
    box(a-.245,0,z,.18,w*1.27,1.38,D)
    for j in range(5):
        box(a-.354,(j-2)*w*.19,z,.08,w*.112,.62,I if j<4 else S,.012)
    for s in (-1,1):
        tube(a-.26,s*w*.618,z,.16,.097,N,0,8,e=.01)
def magazine(name):
    (x,y,z),slope=mag[name]
    if name in ('Veil','Spark','Deagle'):
        with group(insert):
            box(rx-.81,0,rz-2.74,3.75,2.28,7.23,S,.17,13)
            box(rx-1.19,0,rz-6.19,4.67,3.65,1.14,G,.17,3)
            box(rx-1.19,0,rz-6.32,4.78,3.68,.14,S)
        return
    width=2.91 if style=='pdw' else 3.65
    length=4.05 if style=='pdw' else 6.9
    rise=7.7
    pitch=-math.degrees(math.atan(slope))
    def path(d):return x+slope*d
    lip=z+4.56
    # Keep the well connected even on tall receivers or raked magazines.
    cx=path(-5.2)
    hull([(rx+6.75,(lip+mz)*.5,1.51,(mz-lip)*.5+.18),
          (cx-1,(lip+mz)*.5,1.93,(mz-lip)*.5+.19),
          (cx+length*.53,(lip+mz)*.5,1.83,(mz-lip)*.5+.18)],O,.124)
    box(cx,0,z+5.2,length+1.07,width+.88,2.9,O,.18,pitch)
    box(cx,0,z+4.18,length+1.4,width+1.05,.47,S,.11,pitch)
    for s in (-1,1):pin_pair(cx+s*length*.3,(width+.96)*.5,z+5.59,.19)
    with group(insert):
        box(x,0,z,length,width,rise*1.67,G if style=='ak' else O,.17,pitch)
        for s in (-1,1):
            for j in (-1,0,1):
                box(x+j*length*.23,(width*.5+.042)*s,z-.25,length*.111,.19,8.9,S if j==0 else G,.065,pitch)
            for j in range(5):screw(path(j*1.5-3.)-.35,width*.55*s,z+3-j*1.5,.128)
        box(path(6.24),0,z-6.24,length+.46,width+.45,.99,S,.16,pitch)
        box(path(5.61),0,z-5.61,length+.22,width+.2,.39,G,.04,pitch)

def receiver(x,z,w,h,end,stocklen):
    rear=x-5.28
    stock(rear+1.35,z-.13,stocklen,style)
    high=kind in ('launcher','coil','rockets','field','flak','rail','flame','rotor','piston','cylinder')
    # Offset the waist and crest differently for long actions and energy guns.
    rise=h*(.34 if high else .17)
    peak=x+(1.21 if high else 4.81)
    shell([(rear-1,z-.29,w*.59,h*.56),(rear+.62,z,w*.96,h*.96),
           (peak,z+.13,w,h),(end-2,z-.07,w*.94,h*.96),(end+.53,z-.26,w*.85,h*.71)],O,p=.79 if high else .56)
    shell([(rear-.58,z+.44,w*.48,.46),(rear+2,z+h*.53,w*.84,h*.47),
           (peak,z+h*.58,w*.78,h*.45+rise*.49),(end-2,z+h*.45,w*.81,h*.5),
           (end+.18,z+h*.46,w*.53,.51)],A if high else S,p=.74)
    for sign in (-1,1):
        yy=sign*w
        if high:
            # Side access panel, recessed inspection port and service catches.
            shell([(rear-.46,z-.65,.26,.39),(x-2.6,z-.23,.62,1.63),
                   (x+1.62,z+.13,.77,h*.68),(end-4,z+.64,.62,h*.46),
                   (end-.14,z+.94,.22,.22)],A,yy*.85,.69)
            inset(rear+.93,end-2.81,sign*(w+.26),z-.65,.29,.65,D,1.31)
            inset(x-2.21,end-4.03,sign*(w+.53),z-.46,.09,.21,I,.89)
            for j in range(4):
                line((end-5.56+j*.78,z-.96),(end-4.93+j*.78,z+.19),yy,.51,.29,S)
            if kind in ('coil','field','rail','cylinder','piston'):
                for r,depth,offset,color in ((1.41,.97,.23,O),(1.22,.28,.81,S),(1,.27,.94,D),(.81,.22,1.03,I),(.49,.22,1.17,G)):
                    tube(x-.41,sign*(w+offset),z-.37,depth,r,color,0,24,'Y')
                for j in range(4):
                    inset(x+2.5+j*1.11,x+3.31+j*1.11,sign*(w+.5),z+.58+j*.1,.17,.69,O,.21)
            if kind in ('launcher','flak','rockets','rotor'):
                for j in range(5):
                    y=sign*(w+.51)
                    rod((x-1+j*1.23,y,z-1.45),(x-.22+j*1.23,y,z+1.63),.43,O)
                    rod((x-.49+j*1.23,y,z+.57),(x-.21+j*1.23,y,z+1.69),.45,B)
        else:
            # Matte lower, anodized upper and a separate lock with witness marks.
            shell([(rear+.1,z+.08,.23,.59),(x-2.35,z+.11,.47,1.65),
                   (end-3.16,z+.06,.51,1.47),(end,z+.09,.14,.51)],A,yy*.87,.49)
            panel([(x-2.31,z-.37),(x-.11,z+.81),(x+5.17,z+.67),(x+6.81,z-.69),
                   (x+4.78,z-1.54),(x-.61,z-1.67)],yy,.63,O,.137)
            inset(x-.78,x+5.04,sign*(w+.33),z-.42,.19,.46,D,.02)
            inset(x-.41,x+2.48,sign*(w+.51),z-.43,.066,.123,I)
            for j in range(4):
                inset(end-4.71+j*.88,end-4.12+j*.88,sign*(w+.17),z-.61,.14,.38,G,.73)
        screw(x-3.04,sign*(w+.41),z-.28,.26)
        tube(x+2.93,sign*(w+.14),z-1.42,.77,.75,O,axis='Y')
        screw(x+2.93,sign*(w+.53),z-1.42,.4)
        inset(x+2.52,x+5.54,sign*(w+.5),z-1.65,.23,.32,S if not high else G,-.65)
        if high:
            s=sign
            hose([(rear,s*.6*w,z+.18),(x-2.98,s*.69*w,z+2.44),(peak,s*.62*w,z+h+.22),
                  (end-2,s*.58*w,z+h-.09),(end+1,s*.64*w,z+1.04)],.23,N if style=='frost' else S)
    base=rz+4.49
    shell([(x-2.59,base+.69,1.21,1.18),(x+.27,(base+z)*.5,1.83,abs(z-base)*.5+1.14),
           (x+5,(base+z)*.5,1.76,abs(z-base)*.5+.33),(x+9,z-1.66,1.61,1.89)],O)
    grip(x,rz)
    if aux:
        sx,_,sz=aux
        if sz<z-h-1.38 and style not in ('trench','twin','over','ak','pdw','marks','dmr','belt'):
            loft([[(sx+dx-.13*t,dy,sz+t) for dx,dy in oval(r,r*.89,.71)]
                for t,r in spline([(-2.51,1.79),(-1.99,2.24),(.7,1.94),(z-1-sz,2.46)])],G)
            for j in range(4):
                tube(sx+.17-j*.12,0,sz-1.13+j*.87,.27,2.03,O,axis='Z')

def rifle():
    x=rx; z=mz
    bolt=kind=='bolt'
    a=max(x+11,mx*(.41 if bolt else .39))
    a=min(a,mx-11)
    w=width
    h=2.58 if style!='belt' else 3.15
    receiver(x,z,w,h,a,span)
    for sign in (-1,1):
        box(x+4.45,sign*1.46,(rz+4.53+z-2.15)/2,6.4,.44,max(.95,z-rz-5.4),O,.15)
        if sign>0:pin_pair(x+4.45,w+.06,z-1.89,.21)
        if style=='ak':stripes(a-5,sign*(w+.18),z-1.14,5,S,.55,1.15,-13)
    tip=mx-4.6
    b=max(a+5,tip-(10.5 if bolt else 5.4))
    if style=='ak':b-=2.75
    if style=='quiet':b=min(b,mx-22.5)
    rail(x+4,z+h+.17,13 if mx>45 else 8)
    if bolt or style=='dmr':optic(x+4.8,z+h+.48,True)
    elif style not in ('ak','scout'):optic(x+3.76,z+h+.54)
    # Separate rail-mounted bolt, carrier with pull handle and guided piston.
    tube(a-.53,0,z,5,1.89,S)
    with group(motion):
        box(x+8.41,0,z+1.66,9.57,w*2+.84,1.19,S,.19)
        for side in (-1,1):
            yy=side*(w+.54)
            box(x+8.8,yy,z+1.72,7.57,.27,.71,O)
            stripes(x+6.,yy+side*.16,z+1.7,6,S,.42,.58,17)
            box(x+11.1,yy+side*.16,z+1.7,1.57,.12,.16,I)
        if bolt:
            rod((x+5,-w,z+1.71),(x+3.98,-w-3.77,z+.7),.41,N)
            tube(x+3.87,-w-4.15,z+.6,2.04,.87,O,0,16,'Y')
        else:box(x+6.16,-w-1.06,z+1.66,1.17,2.13,.79,O,.13)
    tube((mx+a)/2-.5,my,z,mx-a+1.,.90,O,.54)
    tube(tip-1.,my,z,2.28,1.28,S,.93)
    if style in ('ak','scout'):
        rod((a,0,z+1.3),(b+1.8,0,z+1.3),.66,S)
        rod((b+.94,0,z+1.3),(b+2.33,0,z+.79),.6,O)
        shell([(a-1,z-.9,1.54,1.41),(a+2,z-.92,2.33,1.88),
               (b-3,z-.64,2.11,1.69),(b,z-.6,1.4,1.2)],H)
        for s in (-1,1):
            inset(a+.61,b-.92,2.04*s,z-1.14,.31,.42,G,.69)
            for j in range(5):inset(a+1+j*.91,a+1.64+j*.91,2.22*s,z-.87,.13,.14,B,.36)
        tube(b+1,0,z-.18,1.32,1.83,O,.89)
    else:
        shell([(a-.86,z-.48,w*.78,1.83),(a+1.06,z-.39,w+.25,2.47),
               (b-2.1,z-.09,2.05,2.15),(b,z-.02,1.5,1.42)],A,p=.74)
        rail((a+b)/2,z+1.98,b-a-.87,2.59)
        for sign in (-1,1):
            count=max(2,int((b-a-1.4)/2.61))
            for j in range(count):
                t=(j+.68)/(count+.31)
                cx=a+t*(b-a)
                y=(w+.19+(1.97-w-.19)*t)*sign
                inset(cx-1.01,cx+.94,y,z-.26,.19,.49,D,.33,p=.55)
                inset(cx-.67,cx+.64,y+sign*.17,z-.26,.05,.084,S,.22)
            hose([(a,sign*1.23,z-1.88),(a+2.2,sign*1.28,z-2.39),
                  (b-2,sign*1.21,z-1.76),(b,sign*1.07,z-.69)],.24,O)
        if style=='belt':
            for i in range(7):
                tube(a-7.+i*.9,-w-.39,z-.21,3.41,.39,B,0,12,'Z')
                tube(a-7.+i*.9,-w-.39,z+1.6,.52,.33,C,0,12,'Z')
        if style=='pdw':
            tube(mx-4,my,z,7.94,1.71,O,.84,28)
            for i in range(5):tube(mx-2.11-i*.85,my,z,.27,1.79,S,1.5)
        if style=='quiet':
            # Iconic M4A1-S long matte-black cylindrical tactical suppressor with QD collar
            tube(mx-9.6,my,z,18.6,1.76,O,.92,32)
            tube(mx-18.8,my,z,1.35,1.94,S,1.45,32)
            for i in range(4):tube(mx-17.6+i*.68,my,z,.24,1.84,G,1.55,28)
            for i in range(3):tube(mx-2.8-i*1.15,my,z,.22,1.81,S,1.55,28)
    if style not in ('pdw','long','marks','dmr','quiet'):
        box(tip-2.,0,z+1.95,.77,1.57,3.82,O,.14)
        tube(tip-2.,0,z+3.86,1.23,.91,O,.68,16)
        box(tip-2.,0,z+3.64,.65,.2,.95,N)
    elif style=='quiet':
        box(b+1.8,0,z+1.95,.82,1.52,3.68,O,.14)
        tube(b+1.8,0,z+3.78,1.18,.88,O,.64,16)
        box(b+1.8,0,z+3.56,.62,.2,.92,N)
    crown(mx,my,z,1.76 if style=='quiet' else 1.26 if bolt else 1.13,O,.52 if style=='quiet' else .62)
    if name in mag:magazine(name)
    else:
        box(x+11,0,z-5.29,6.28,3.63,9.48,O,.28,-8)
        for j in range(3):box(x+10+j*1.29,0,z-6,.52,3.82,6.75,G,.1,-8)
        box(x+11.65,0,z-9.75,6.8,4.18,.92,S,.18,-8)

def sidearm():
    x=rx; w=width; z=mz; a=x-4.18
    grip(x,rz,True)
    paired=style=='twin'
    quiet=style=='quiet'
    end=mx-(10.64 if quiet else 1.7)
    shell([(a,z-2.1,1.06,.62),(x-.6,z-2.36,1.84,1.96),(x+4,z-2.44,2,1.62),
           (x+8,z-1.97,1.72,1.18),(end-.21,z-1.53,1.39,.64)],O)
    shell([(x-2.14,rz+5.17,1.25,1.13),(x+.16,(rz+3.81+z-2)/2,1.67,max(1.41,(z-rz-4)*.5)),
           (x+4.17,z-2.04,1.75,1.59)],O)
    for s in (-1,1):
        inset(x-.81,x+6.03,s*1.76,z-2.49,.29,.67,S,.52)
        screw(x+.43,s*2,z-2.35,.32)
        inset(x+6.2,end-.55,s*1.44,z-2.17,.33,.49,A,.61)
        for j in range(4):inset(x+7.7+j*.96,x+8.34+j*.96,s*1.71,z-2.36,.093,.097,G,.66)
    rear_gauge(a+1.16,z-2.13,1.33)
    for y in ((-3.48,3.48) if paired else (my,)):
        tube((mx+1)/2,y,z,mx-1,.91,S,.59,24)
        if quiet:
            tube(mx-5.7,y,z,9.92,1.71,O,.96,32)
            for j in range(4):tube(mx-8.44+j*.73,y,z,.39,1.78,G,1.5)
        crown(mx,y,z,1.07 if not quiet else 1.69,O,.54)
    with group(motion):
        # Duet gets independent rounded slide covers around the two bores.
        for mid in ((-3.48,3.48) if paired else (my,)):
            k=1.63 if paired else w
            shell([(a-.42,z-.13,k*.74,.87),(a+.98,z,k,1.78),
                   (x+6,z-.04,k,1.88),(end-3.55,z,k*.96,1.58),
                   (end,z,k*.76,1.26)],A if not quiet else S,mid,.61)
            for s in (-1,1):
                yy=mid+k*s
                for off,count in ((a+1.31,6),(end-4.03,4)):
                    for j in range(count):
                        t=off+j*.57
                        inset(t-.39,t+.32,yy*.99,z-.78,.129,.24,O,1.61)
                inset(x+1.26,end-4.14,yy,z-.18,.16,.76,D,.37)
                inset(x+2.11,x+9.02,yy+.15*s,z-.16,.104,.48,S,.27)
                inset(x+3.03,x+6.82,yy+.26*s,z-.14,.061,.11,I,.14)
            for j in range(4):
                tube(end-3.3-j*1.22,mid,z+1.62,.18,.45,D,axis='Z')
        if paired:
            shell([(a,z-.51,2.13,.91),(x+2,z-.2,3.69,1.65),(end-1,z-.63,3.37,.73)],O)
        for s in (-1,1):
            box(a+1.33,.86*s,z+1.97,1.35,.86,.79,O)
            tube(a+.59,.86*s,z+2.03,.16,.18,I,0,12)
        box(end-1.3,0,z+2.03,.86,.36,.77,O)
        if paired:rail(x+6,z+1.84,8.)
        if style=='carry':
            box(x+3,0,z+1.71,6.11,1.26,.32,O,.081)
        if name=='Deagle':
            # Iconic Desert Eagle .50 AE heavy triangular flat-sided barrel shroud & full-length Weaver rib
            box(x+9.2,0,z-.10,13.6,2.86,2.82,S,.22)
            box(x+9.5,0,z+1.42,13.2,1.92,.58,O,.09)
            for j in range(6):box(x+4.2+j*1.75,0,z+1.74,.92,2.04,.24,S,.04)
            for s in (-1,1):inset(x+4.0,end-1.2,s*1.46,z-.08,.18,.68,O,.04)
        if style=='diode':box(end-5.7,0,z+1.76,5.1,.44,.14,I)
    if name in mag:magazine(name)


def pump():
    z=mz
    a=rx+10.7
    twin=style=='twin'
    over=style=='over'
    receiver(rx,z-.87,width,2.34,a,span)
    for y,h in (((-2.26,z),(2.26,z)) if twin else ((my,z+.91),(my,z-.91)) if over else ((0,z),)):
        r=1.78 if twin else .881 if over else 1.3
        tube((mx+a)/2-1,y,h,mx-a+1,r,O,r*.76)
        for i in range(3):
            tube(mx-2.6-i*.71,y,h,.34,r+.16,S,r-.01)
        crown(mx,y,h,r+.145,O,.77)
        tube(a+.6,y,h,3.3,r+.28,S,r-.15)
    box(a-2.2,0,z+1.28,3.2,width*1.6,.78,O,.11)
    for s in (-1,1):box(a-2.3,1.07*s,z+1.85,1.3,.55,.62,I)
    for j in range(10):box(a+1.4+j*(mx-a-4.1)/10,0,z+(1.71 if twin or over else 1.3),.82,.95,.5,S)
    rail((mx+a)/2-1.37,z+(1.9 if twin or over else 1.5),mx-a-4.74,1.14)
    if twin:
        # Two recessed status windows straddle the breech. The crescents
        # wrap onto the shoulder so they stay legible over dark cover.
        for side in (-1,1):
            y=side*2.83
            shell([(rx-5.38,z-.28,.41,.48),(rx-3,z+.39,1.29,1.42),
                   (rx+1.66,z+.51,1.24,1.28),(rx+5.41,z+.38,.46,.54)],O,y)
            inset(rx-4.48,rx+4.11,y,z+1.32,.92,.55,S,.08)
            inset(rx-4.13,rx+3.7,y,z+1.52,.76,.43,D,.12)
            inset(rx-3.68,rx+3.21,y,z+1.66,.54,.36,I,.08)
            hose([(rx-4.41,side*2.11,z+.56),(rx-3.81,side*3.21,z+.88),
                  (rx-2,side*4.01,z+.94),(rx+1.36,side*4.11,z+.59)],.21,I)
            for j in range(3):
                t=rx+.67+j*.83
                rod((t-.44,y-.79,z+2.01),(t,y+.79,z+1.99),.12,O)
        for j in range(5):
            tube(rx+3.1+j*1.32,-width-.19,z,3.16,.554,C,0,12,'Z')
            tube(rx+3.1+j*1.32,-width-.19,z+1.42,.64,.6,B,0,12,'Z')
    tube((mx+a)/2-2.2,0,z-2.43,mx-a-3.4,1.12,S)
    tube(mx-4.26,0,z-2.43,2.7,1.38,O)
    with group(motion):
        x=aux[0]+1.8
        h=z-3.34
        m=H if style=='trench' else A
        shell([(x-6,h+.36,1.21,.94),(x-4.54,h,2.37,1.77),
               (x+2,h+.08,2.03,1.44),(x+5.19,h,2.39,1.79),(x+6.28,h+.41,1.64,.99)],m)
        for i in range(8):
            u=x-3.34+i*1.09
            hose([(u-1,-1.78,h+.63),(u-.37,-2.14,h-.47),(u,0,h-1.56),
                  (u-.37,2.14,h-.47),(u-1,1.78,h+.63)],.218,G if not twin else O)
        for s in (-1,1):
            box(x-3.28,s*1.59,h+1.1,13.82,.34,.52,N)
            box(x,s*2.28,h+.66,6.4,.27,.31,C if twin else S)
        pin_pair(x+4.53,2.31,h+.17)

def shroud(x0,x1,z,r,m=A,count=8):
    # Cluster hollow vents between twisted, crowned vanes.
    tube((x0+x1)*.5,0,z,x1-x0,r-.42,O,r-.78,32)
    for d in (x0+.27,x1-.27):tube(d,0,z,.55,r+.06,S,r-.7,32)
    petals(x0+.23,x1-.23,z,r,count,m,.32)

def petals(a,b,z,r,count,m,twist=.4,flare=0):
    for j in range(count):
        for trim in (False,True):
            rings=[]
            for i in range(11):
                t=.13+i*.067 if trim else i*.1
                u=j*2*pi/count+twist*(t-.5)
                h=sin(pi*t)**.75
                mid=r-.13+flare*t*t+.23*h+(.41 if trim else 0)
                cross=oval((.08 if trim else .61)*r*pi/count*(.51+h*.72),
                           (.084 if trim else .46)*(.32+.84*h),.83,8 if trim else 16)
                rings.append([(a+(b-a)*t,(mid+v)*sin(u)+y*cos(u),z+(mid+v)*cos(u)-y*sin(u)) for y,v in cross])
            loft(rings,(I if sci and j%2==0 else S) if trim else m)

def capacitor_cannon():
    """Coaxial pressure shell and moving induction sleeve. All X values are cm."""
    z=mz
    violet=style=='violet'
    back=-span*.79
    rim=width
    nose=mx-11.8

    def turn(profile,finish,edge=.048,n=48):
        # Revolve a closed section around the beam. The inside wall is real
        # geometry, so the bore and the annular vents remain open from either end.
        pts=[(x,-r*sin(j*2*pi/n),z+r*cos(j*2*pi/n))
             for x,r in profile for j in range(n)]
        faces=[]
        for k in range(len(profile)):
            a=k*n;b=((k+1)%len(profile))*n
            for j in range(n):
                h=(j+1)%n
                faces.append((a+j,a+h,b+h,b+j))
        dest.solid(pts,faces,finish,edge,2)
    def arc(a,b,inner,outer,theta,half,finish,edge=.06,rake=0):
        # Curved armour tiles with a skewed leading edge and rolled corners.
        cuts=max(4,math.ceil(half*21))
        sections=[]
        for i in range(cuts+1):
            f=i/cuts
            t=theta+half*(2*f-1)
            shift=rake*(f-.5)
            sections.append([(x+shift,-r*sin(t),z+r*cos(t)) for x,r in (
                (a,inner),(a,outer),(b,outer),(b,inner))])
        loft(sections,finish,edge)
    def ring(x,length,r,finish,inside,edge=.04):
        tube(x,0,z,length,r,finish,inside,48,e=edge)

    # Underslung grip and a continuous rubber palm saddle. There is no stock.
    grip(rx,rz,True)
    sx,_,sz=aux
    # The forward saddle straddles the fixed neck below the travel envelope.
    hull([(rx-4.6,z-6.93,1.81,1.88),(rx-.8,z-7.61,2.49,1.68),
          (12.,z-7.58,2.68,1.38),(13.95,z-7.26,2.73,1.71)],O,.22)
    hull([(12.18,z-8.82,2.49,1.35),(15.,z-9.38,3.06,1.51),
          (sx+9,z-9.18,2.79,1.43),(sx+12,z-8.29,1.64,.53)],S,.16)
    box(rx-.97,0,rz-5.52,5.89,4.14,1.49,A,.29,6)
    box(rx-.97,0,rz-6.16,5.94,4.22,.56,G,.17,6)
    line((rx+1.25,z-11.24),(rx+6.94,z-11.24),0,1.9,.68,S)
    line((rx+6.91,z-11.24),(rx+8.37,z-8.26),0,1.9,.69,S)
    for s in (-1,1):
        y=s*2.36
        panel([(rx-4.41,z-7.44),(rx-3.47,z-9.18),(rx+1.93,z-10.22),(rx+3.46,z-8.22),
               (rx+6.13,z-7.52),(rx-1.65,z-6.69)],y,.77,A,.11)
        screw(rx-1.,y+s*.41,z-8.61,.42)
    for side in (-1,1):
        y=side*3.
        line((13.41,z-8.92),(sx+8.2,z-8.92),y,.57,1.54,A)
        line((14.7,z-8.92),(sx+6.89,z-8.92),y+side*.35,.24,.32,G)
        for x in (14.2,sx+7.7):screw(x,y+side*.35,z-8.92,.27)
    box(sx+2,0,sz,13.53,5.82,2.92,G,.46)
    for j in range(8):box(sx-3.3+j*1.56,0,sz-.19,.74,6.01,2.84,O,.19,-12)

    # Rounded breech with a recessed, segmented charge dial facing the player.
    turn([(back,4.84),(back+.31,5.67),(back+1.36,6.52),(back+3.17,7.1),
          (back+5.4,7.38),(12.35,7.38),(14.15,6.28),(14.15,3.62),(back,3.62)],O,.085)
    ring(back+.4,1.64,4.84,D,2.51)
    ring(back-.48,.59,4.92,S,4.46)
    ring(back-.54,.27,4.45,B if violet else C,4.18)
    ring(back-.37,.47,3.41,N,3.01)
    tube(back-.17,0,z,.88,3.04,D,0,40)
    tube(back-.69,0,z,.48,2.43,L,0,40,e=.13)
    ring(back-.89,.19,2.47,O,2.18)
    ring(back-.94,.10,1.68,I,1.37)
    tube(back-.995,0,z,.19,.79,I,0,24)
    for i in range(12):
        a=i*pi/6
        arc(back-.71,back-.37,3.56,4.06,a,.207,I if i!=6 else S,.035)
        tube(back+.21,5.16*sin(a),z+5.16*cos(a),.38,.235,N,0,8,e=.02)
    for j in range(3):
        ring(back+1.8+j*.61,.25,6.87+j*.18,S if j==1 else G,6.43)
    ring(back+3.91,.48,7.45,I,6.88)
    ring(back+4.57,.79,7.74,S,6.9)

    # Scalloped radial armour. Broad brushed cheeks, inset fins and bolts.
    count=8 if violet else 6
    for j in range(count):
        t=2*pi*j/count
        v=pi/count
        coat=A if j%2==0 else S
        arc(back+5.05,11.6,7.21,rim,t,v*.94,coat,.145,1.1)
        arc(back+5.7,10.93,rim-.02,rim+.09,t,v*.52,O,.046,1.1)
        arc(back+6.2,3.,rim+.06,rim+.16,t,v*.16,I,.033,1.1)
        for f in range(4):
            arc(5.14+f*1.28,5.79+f*1.28,rim+.035,rim+.22,t,v*.58,G,.04,1.18)
        for angle in (t+v*.715,t-v*.715):
            y,h=-sin(angle),cos(angle)
            rod((.12,y*(rim-.11),z+h*(rim-.11)),(.12,y*(rim+.132),z+h*(rim+.132)),.273,N,.115,10,.02)
    ring(12.37,1.56,rim+.13,S,6.31,.15)
    ring(12.39,.67,rim+.2,G,7.73)
    ring(13.51,.63,7.62,C,5.64)

    # Exposed bus rings behind the sliding sleeve. Its rear lip stops at
    # x=14.55 on full recoil, clear of the fixed body and the muzzle bell.
    tube((mx-4+12)/2,0,z,mx-16,4.38,O,2.14,40)
    start=14.55+travel
    ring((14.+nose)/2,nose-14.,5.19,L,4.11)
    for j in range(4):
        x=14.42+j*(start-15.21)/3
        ring(x,.76,6.16,C if j%2==0 else S,5.1)
        ring(x+.34,.19,6.21,N,5.99)
    ring(start-.75,.68,6.12,I,5.17)
    for i in range(3):
        ring(nose-.75-1.56*i,.83,5.28,I,5.12)
    with group(motion):
        for x in (start+.84,nose-1.62):
            ring(x,1.66,7.39,O,6.44,.13)
            ring(x,.6,7.51,N,7.25)
        # Closely spaced conducting windings inside the hollow sleeve.
        left=start+1.82;right=nose-2.62
        ring((left+right)/2,right-left,5.69,I,5.36)
        for end in (left+.25,right-.25):ring(end,.77,6.58,S,5.34)
        for j in range(11):
            x=left+.56+j*(right-left-1.12)/10
            ring(x,1.08,6.07,C if j%3 else O,5.6)
        for j in range(6):
            t=pi*j/3
            arc(left-.22,right+.28,6.32,7.17,t,.277,A if j%3==0 else S,.115)
            arc(left+.62,right-.52,7.15,7.24,t,.146,O,.044)
            arc(left+1.44,right-1.38,7.21,7.32,t,.057,I,.04)
            for u in (left+.76,right-.86):
                arc(u-.18,u+.18,7.22,7.42,t,.25,N,.033)
    # Flared overbore with a deep inner barrel, luminous throat and a thick rim.
    turn([(nose,5.01),(nose,6.16),(nose+1.74,7.16),(mx-4.35,7.16),(mx-3.13,6.83),
          (mx-3.13,3.97),(mx-6.83,3.97),(mx-6.83,2.25),(nose,2.25)],O,.095)
    ring(nose+.74,.67,7.02,I,6.34)
    for j in range(8):
        t=pi*j/4
        arc(nose+1.93,mx-4.12,6.93,7.67,t,.333,S if violet else A,.138,-.85)
        arc(nose+2.68,mx-4.78,7.61,7.74,t,.118,D,.058,-.75)
    ring(mx-3.54,.59,7.27,C,6.36)
    turn([(mx-3.08,6.32),(mx-2.57,7.09),(mx-.77,7.09),(mx,6.33),
          (mx,4.82),(mx-.62,4.16),(mx-3.34,4.16),(mx-3.34,6.2)],S,.072)
    ring(mx-1.61,.67,7.14,O,6.91)
    ring(mx-.095,.19,5.98,O,5.21)
    ring(mx-1.66,.71,4.18,I,3.93)
    ring(mx-4.91,2.9,3.98,D,3.44)
    ring(mx-6.54,.48,3.67,I,2.64)
    tube(mx-7.,0,z,.63,2.64,D,0,32)

def power():
    z=mz
    w=width
    a=rx+12.5
    h=3.41 if kind=='field' else 2.78
    receiver(rx,z,w,h,a,span)
    tube((a+mx)/2,0,z,mx-a,1.43,S,.94,32)
    glow=I
    rear=rx-3
    # Raised floating dorsal bridge, leaving a clear channel through the centre.
    for s in (-1,1):
        y=s*(w-.32)
        hose([(rear,y,z+.98),(rx+1,y,z+h+.91),(a-4,y,z+h+.77),
              (a+.36,y,z+2.42)],.58,N if style=='frost' else S)
        inset(rx+1,a-3,y,z+h+1.44,.17,.135,I,-.19)
    if style=='lens':optic(rx+5.3,z+h+1.21,True)
    if kind=='rail':
        b=mx-5.6
        tube((a+b)/2,0,z,b-a,1.77,I,1.3,32)
        for s in (-1,1):
            y=s*(w-.21)
            shell([(a-1,z,.39,1.71),(a+5,z,.99,3.27),(b-5,z+.13,.68,2.08),
                   (b+2,z+.21,.29,.82)],A,y)
            yy=y+s*.76
            inset(a+1,b-2,yy,z-.31,.31,1.12,O,.47)
            inset(a+3,b-3,yy+s*.31,z-.23,.13,.18,I,.28)
            for t in (a+1.,b-2.5):screw(t,yy,z,.45)
            rod((a+2,y*.61,z+2.45),(b-.56,y*.61,z+2.06),.24,N,0,12)
        with group(motion):
            for j in range(6):
                x=a+6.8+j*(b-a-9.8)/6
                tube(x,0,z,1.32,2.24,C if j%2 else S,1.79,24)
                box(x,0,z+2.,1.43,2.24,1.56,O)
                box(x,0,z+2.81,.87,1.67,.11,I)
            for s in (-1,1):
                y=s*(w+1.05)
                box(a+10,y,z-.01,9.71,.89,1.19,S,.16)
                box(a+10,y+s*.47,z,.038+7.74,.16,.24,I)
        shroud(b,mx-1.51,z,2.92,W if style=='frost' else O,8)
        crown(mx,0,z,2.29,N,.75)
    else:
        r=w+.48
        tail=mx-(7.1 if style!='fork' else 12.)
        tube((tail+a)/2,0,z,tail-a,r-.92,L,1.34,28)
        for j in range(7):
            tube(a+1.74+j*(tail-a-3.48)/6,0,z,1.11,r-.84,I,r-1.12,28)
        if style=='crown':
            for u in (a+4,tail-4):
                tube(u,0,z,.68,r+1.45,O,r+.65,32)
                tube(u,0,z,.46,r+1.51,N,r+1.31,32)
        if style=='halo':
            for s in (-1,1):
                line((a-2,z-1.74),(a+2,z-5.24),s*2.78,.91,.83,N)
                line((a+2,z-5.24),(tail,z-4.91),s*2.78,1.53,1.11,A)
                line((tail,z-4.91),(tail+3,z-2.12),s*2.78,.91,.83,N)
        # Copper windings alternating with floating ceramic pole shoes.
        for x in (a,tail):
            tube(x,0,z,2.23,r+.16,S,r-.85,32)
            tube(x+.29,0,z,.87,r+.25,O,r-.86,32)
        if style=='bio':
            for s in (-1,1):
                tube(a+4,s*(w-1),z+3.7,8.11,1.44,I)
                for t in (-1,1):tube(a+4+t*3.68,s*(w-1),z+3.7,1.67,1.62,S)
        with group(motion):
            count=8 if travel==45 else 6
            for j in range(6):
                tube(a+1.71+j*(tail-a-3.44)/5,0,z,.59,r-.47,C,r-.96)
            petals(a+.82,tail-.82,z,r,count,A,{'halo':-.92,'bio':.7,'fork':-.35,'crown':1.24}.get(style,.52))
        if style in ('halo','corona','crown'):
            for t in (0,1):tube(tail+t*2,0,z,.72,r+1.21,A,r-.21,32)
        if style=='fork':
            for s in (-1,1):
                y=s*2.81
                rod((tail,y,z),(mx-1,y*1.36,z),1.01,A)
                rod((tail+3,y*1.1,z+.94),(mx-1,y*1.36,z+.94),.22,I)
        tube((tail+mx)/2,0,z,mx-tail-1.8,1.98,O,1.4)
        crown(mx,0,z,2.21,C)
        for j in range(3):tube(mx-2.03-j*.71,0,z,.34,2.36,S,1.92)
    for j in range(4):tube(rx+1+j*1.69,0,z-2.76,.41,1.48,C,0,16,'Y')

def rotary():
    z=mz;w=width
    a=rx+12.3
    receiver(rx,z,w,3.45,a,span)
    r=w+.45
    count=6 if style=='six' else 4 if style=='twin' else 5
    if style=='salvo':count=6
    radius=r*.59
    tube(a,0,z,3.53,r+.07,S,0,32)
    shroud(a-4.8,a+1.64,z,r+.13,O)
    for s in (-1,1):
        y=s*(w-.26)
        hose([(rx-1,y,z+2.16),(rx+3,y,z+5.28),(a-1,y,z+5.26),(a+4,y,z+1.46)],.63,O)
        inset(rx+1.31,a+2.12,y,z+5.02,.77,.69,A,-.27)
        stripes(rx+5,s*(w+.28),z-1.54,6,B,.71,1.65)
    # Moving breech and exposed barrel cluster; each bore is hollow.
    with group(motion):
        tube((a+mx)/2,0,z,mx-a-1.,.98,O)
        for j in range(count):
            y,h=radius*sin(2*pi*j/count),z+radius*cos(2*pi*j/count)
            bore=.78 if kind=='rotor' else 1.23
            tube((a+mx)/2, y,h,mx-a-.65,bore,S if style!='six' else O,bore*.66,16)
            crown(mx,y,h,bore+.15,O if style!='salvo' else A,.71)
            tube(a+4.41,y,h,4.13,bore+.23,C,bore,16)
        for k,t in enumerate((a+3.,a+9.,mx-4.14)):
            tube(t,0,z,1.32,r,S if k==1 else A,r-.53,32)
            fold_around(count,t,z,.81,r+.04,1.09,.19,I if k!=1 else O)
        if style=='salvo':
            tube((a+mx)/2,0,z,mx-a-7.43,r-.11,A,r-.48,24)
            fold_around(6,(a+mx)/2,z,mx-a-9.,r+.03,.62,.4,S)
    if style!='salvo':
        for y in (-w-.25,w+.25):
            tube(rx+4,y,z-2.46,6.5,2.51,A)
            tube(rx+.51,y,z-2.46,1.16,2.08,O)
            tube(rx-.17,y,z-2.46,.44,1.13,S)


def heavy():
    z=mz; w=width; a=rx+11; r=w+.61
    receiver(rx,z,w,3.51,a+1,span)
    if kind=='cylinder':
        b=mx-9.75
        tube((a+b)/2,0,z,b-a+1,2.08,O)
        for u in (a,b):
            tube(u,0,z,1.94,r+.24,S,1.28,32)
            tube(u,0,z,.74,r+.46,O,1.31,32)
        box((a+b)/2,0,z+r+.29,b-a+2.58,2.76,.81,A,.14)
        rail((a+b)/2,z+r+.78,b-a)
        with group(motion):
            for j in range(6):
                t=j*pi/3; y=sin(t)*(r-1.74);h=z+cos(t)*(r-1.74)
                tube((a+b)/2,y,h,b-a-1,1.61,A)
                for u in (a+1.47,a+2.17,b-1.62):tube(u,y,h,.46,1.72,B,1.45,16)
                band((a+b)/2,z,b-a-4,r-.19,.74,.38,O,-t)
                band(b-3.2,z,1.39,r+.02,.54,.08,I,-t)
        tube((b+mx)/2,0,z,mx-b-1,r-.61,O,r-1.04)
        shroud(b+1.21,mx-1.9,z,r-.24,A)
        crown(mx,0,z,r-.37,S,.82)
        return
    if kind=='piston':
        shroud(a-2,mx-14,z,w+.43)
        for j in range(9):tube(a+j*1.41,0,z,.44,w+.67,S,w+.2)
        for t in (0,pi/2,pi,3*pi/2):
            y,h=4.16*sin(t),z+4.16*cos(t)
            tube(a+6,y,h,12.6,.77,C)
            tube(a+15,y,h,6,.41,N)
        with group(motion):
            tube(mx-10,0,z,16.6,2.62,N)
            tube(mx-4.2,0,z,2.03,4.74,O)
            tube(mx-2,0,z,2.63,5.41,A)
            tube(mx-.37,0,z,.76,4.88,S)
            fold_around(12,mx-2.76,z,3.55,5.42,1.65,.38,O)
            fold_around(12,mx-2.76,z,2.55,5.645,.46,.14,I)
        return
    if kind=='flame':
        # Split pressure bottles and braided lines converge at a copper pilot.
        tube((mx+a)/2,0,z,mx-a,1.27,O,.72,32)
        shroud(a-1,a+8,z,3.09,S,7)
        for s in (-1,1):
            y=3.74*s
            shell([(rx-2,z+.73,.67,.67),(rx+.11,z+1.19,2.12,2.12),
                   (rx+10,z+1.19,2.23,2.23),(a+2,z+1.19,.88,.88)],A,y,1,32)
            for k in (1.73,9.42):
                tube(rx+k,y,z+1.19,1.12,2.33,O,1.91)
                tube(rx+k,y,z+1.19,.33,2.37,B,2.21)
            inset(rx+2.64,rx+8.84,s*5.92,z+1.28,.19,.48,D)
            inset(rx+3.08,rx+7.62,s*6.09,z+1.28,.07,.18,I)
            hose([(rx-2,y,z+.74),(rx-4.14,s*3.98,z+.91),(rx-4.8,s*3.23,z-.95),
                  (rx-.61,y,z-2.77),(a+4,s*3.67,z-2.62),(a+10,s*1.65,z-.51)],.51,G)
            hose([(a+1,y,z+1.24),(a+4,s*4.21,z+1.37),(a+9,s*2.61,z+.12),
                  (mx-17,s*1.43,z-.31),(mx-9,s*1.62,z-.31)],.51,C)
            for k in (a+2,a+3):tube(k,y,z+1.23,.64,.94,B)
        for j in range(9):tube(mx-11-j*.76,0,z,.36,1.95-j*.057,S,1.19)
        with group(motion):
            tube(mx-5.91,0,z,10.42,2.07,O,1.79)
            for j in range(7):tube(mx-2.27-j*1.11,0,z,.43,2.25,C if j%2 else I,1.83)
            petals(mx-11.71,mx-1.26,z,2.42,8,S,.63,1.07)
            tube(mx-1.05,0,z,1.53,3.51,O,2.54,40)
            tube(mx-1.11,0,z,.47,3.61,B,3.44,40)
        hose([(mx-18,0,z-1.13),(mx-14,0,z-3.87),(mx-9,0,z-4.05),(mx-2,0,z-4.07)],.54,B)
        tube(mx-3.63,0,z-4.02,5.61,.81,O)
        tube(mx-.71,0,z-4.02,1.41,.49,I)
        return
    # An uninterrupted barrel under an independently sliding heat jacket.
    flak=kind=='flak'
    b=mx-10.6
    tube((mx+a-1)/2,0,z,mx-a-1,r-.84,O,r-1.38,32)
    for j in range(8):
        tube(a+2+j*1.27,0,z,.54,r-.26,C if flak else S,r-1.11)
    shroud(a-6,a+2,z,r,A)
    if flak:
        for s in (-1,1):
            y=s*(r-.19)
            tube(a-4,y,z-.54,11.,1.94,S)
            for j in range(8):tube(a-8+j,y,z-.54,.53,2.17,A,1.64,16)
            rod((a-6,y,z+1.4),(b,y,z+2.44),.48,N)
    elif style=='napalm':
        tube(a+4,0,z-4.4,16.8,2.18,A)
        for k in (-2,9):tube(a+k,0,z-4.4,1,2.29,S,1.88)
    else:
        optic(rx+3,z+r+.25,style=='can')
    with group(motion):
        shroud(a+7,b+2.34,z,r+.26,A,10)
        tube(b+2.16,0,z,1.56,r+.66,S,r-.86,32)
        cnt=12 if flak else 8
        petals(b+.36,mx-.91,z,r+.12,cnt,B if flak else A,.35,.92)
    crown(mx,0,z,r-.28,O,.81)
    tube(mx-1.74,0,z,.55,r-.16,B if flak else S,r-1.11,32)
    if flak:fold_around(12,mx-1.14,z,2.26,r-.21,1.23,.78,S,pi/12)

def instrument():
    z=mz; w=width; a=rx+9
    if name=='Mender':receiver(rx,z,w,2.73,a+2,span)
    else:
        grip(rx,rz,True)
        shell([(rx-4,z-1,1.32,1.32),(rx-2,z-1,w,2.23),(a,z-.36,w,2.41),(a+3,z-1.43,w*.83,1.55)],A)
        box(rx+.8,0,z-3.15,4.56,3.46,2.83,O,.27)
        rear_gauge(rx-4,z-1,w*.69)
    if kind=='disk':
        for s in (-1,1):
            inset(rx-2,rx+8,s*w,z-1,.31,1.73,O,.24)
            tube(rx+.12,s*(w+.28),z-1,.57,1.91,S,0,24,'Y')
            tube(rx+.12,s*(w+.59),z-1,.19,1.39,L,0,24,'Y')
            tube(rx+.12,s*(w+.72),z-1,.21,1.04,I,.68,24,'Y')
            stripes(rx+3,s*(w+.24),z-1,5,N,.65,1.52)
        x=mx-6
        for s in (-1,1):
            y=s*4.88
            rod((a,0,z-1.99),(x,y,z-1.99),1.09,S)
            inset(x-5,x+4,y,z-1.3,1.04,1.12,A,.25)
            stripes(x-2,y+s,z-1.3,6,I,.64,.87)
        tube(x,0,z-1.47,1.68,4.62,O,0,32,'Z')
        with group(motion):
            for h,r,m in ((-.41,5.74,S),(.24,5.43,I),(.89,5.34,A),(1.54,4.12,O),(2.19,2.67,L)):
                tube(x,0,z+h,.67,r,m,0,40,'Z')
            for j in range(8):
                t=j*pi/4
                rod((x+1.6*cos(t),1.6*sin(t),z+2.52),(x+3.7*cos(t+.31),3.7*sin(t+.31),z+1.96),.188,I)
        return
    b=mx-6
    tube((mx+a)/2,0,z,mx-a,.82,N,.4)
    tube((a+b)/2,0,z,b-a,w-.54,L)
    for s in (-1,1):
        y=s*(w+.04)
        box(rx+2,y,z-.29,3.18,.44,1.01,W)
        box(rx+2,y,z-.29,1.01,.44,3.18,W)
        for j in range(7):box(a+2+j*(b-a-4)/6,y*.91,z,.17,.36,1.07 if j%2 else 1.61,O)
        rod((a,y*.76,z+.91),(b,y*.76,z+.91),.34,S)
        box((a+b)/2,y*.91,z-.69,b-a,.48,.54,O)
        rod((a,y*.64,z-1.46),(b,y*.64,z-1.46),.41,S)
    for u in (a,b):tube(u,0,z,2.66,w+.21,A,.87)
    with group(motion):
        tube((a+b)/2,0,z,b-a-3.44,w-.4,I,w-.76)
        tube(a+4,0,z,1.85,w+.16,S,w-.66)
        rod((rx+1,0,z+1.88),(a+5,0,z+1.88),.46,S)
        box(rx+2,0,z+2.24,3,2.78,.78,A,.15)
    crown(mx,0,z,.87,S)

def toolhead():
    z=mz
    if kind=='saw':
        x=mx-8
        grip(rx,rz,True)
        shell([(rx-4,z,1.89,1.98),(rx+1,z+.31,3.18,3.62),(x-5,z,2.91,3.1),(x,z-1,1.73,1.82)],A)
        rear_gauge(rx-4,z,2.1)
        for s in (-1,1):
            inset(-1,12,3*s,z+.22,.54,2.15,O,-.35)
            stripes(2,s*3.47,z,8,S,.84,3.12)
            line((6,z-1.56),(x,z),s*1.68,1.,2.13,S)
            tube(x,s*1.4,z,2,2.58,O,0,20,'Y')
            screw(x,s*2.4,z,.73)
        with group(motion):
            tube(x,0,z,.94,6.94,S,0,56,'Y')
            tube(x,0,z,1.05,5.74,O,2.46,36,'Y')
            tube(x,0,z,1.13,4.72,I,4.28,36,'Y')
            for j in range(20):
                t=j*pi/10
                def polar(r,u):return (x+r*cos(t+u),z+r*sin(t+u))
                panel([polar(6.2,0),polar(8,.026),polar(7.66,.17),polar(6.2,.27)],0,1.08,N)
                if j%2==0:panel([polar(3,0),polar(3,.3),polar(6.6,.54),polar(6.7,.34)],0,1.18,A)
        return
    grip(rx,rz,True)
    # Smooth, guardless tool grips. The blade has a separate crossguard.
    line((rx,rz+2.75),(rx+4,z-1),0,2.98,3.72,S)
    rear_gauge(rx-1.37,rz+3.5,1.49)
    if kind=='jaw':
        a=mx-9.5
        shell([(-1,z-1,1.41,1.97),(5,z-.9,1.69,1.95),(a-7,z-1,1.32,1.43),(a,z-1,1.69,2.51)],A)
        for s in (-1,1):
            box(a/2,s*1.28,z-1,a-6,.22,1.62,O,.095)
            box(a/2,s*1.41,z-1,a-8,.12,.44,B)
        panel([(a-4,z),(a,z-3),(mx-2,z-4),(mx,z-2),(mx-1,z-1.1),(a+2,z-.42),(a+1,z+4),(a-2,z+4)],0,3.38,S,.16)
        for j in range(7):tube(a-1,0,z-2+j*.7,.46,2.25,O,0,20,'Z')
        with group(motion):
            panel([(a,z),(a,z+4.6),(mx-2,z+5.5),(mx,z+3.16),(a+3,z+2.31),(a+3,z)],0,3.08,N,.14)
            for j in range(7):box(a+3+j*.8,0,z+2.49+j*.073,.37,2.93,.56,O)
            pin_pair(a+1,1.62,z+3,.67)
    else:
        shell([(0,z-2.63,1.21,1.7),(3,z-1.36,1.54,2.43),(6,z-1.15,1.44,2.19)],O)
        box(6.43,0,z-1.11,1.24,3.63,7.31,A,.175)
        pin_pair(3,1.46,z-.26,.36)
        with group(motion):
            loft([[(x,y,h) for y,h in ((0,t),(-w,t-.14*(t-b)),(-w,b+.34*(t-b)),(0,b),(w,b+.34*(t-b)),(w,t-.14*(t-b)))]
                  for x,t,b,w in ((4,z+.95,z-2.52,.32),(16,z+.95,z-2.52,.32),(21,z+.89,z-1.87,.28),(mx,z+.11,z-.1,.076))],N,0)
            for s in (-1,1):
                line((8,z+.05),(20,z+.05),s*.32,.052,.42,O)
                stripes(8.4,s*.356,z+.05,4,I,.49,.33)
            for j in range(7):box(8+j*.71,0,z+.91,.43,.44,.24,S,.023,16)


def shader(key,finish):
    color,metal,rough=finish
    mat=bpy.data.materials.new(key)
    mat.diffuse_color=(*color,1)
    mat.metallic=metal
    mat.roughness=rough
    mat.use_nodes=True
    bs=mat.node_tree.nodes.get('Principled BSDF')
    for label,val in [('Base Color',(*color,1)),('Metallic',metal),('Roughness',rough)]:
        bs.inputs[label].default_value=val
    if key not in (I,L):
        family={G:'Rubber',D:'Rubber',W:'Coat',A:'Coat',H:'Timber'}.get(key,'Brush')
        nodes=mat.node_tree.nodes
        connect=mat.node_tree.links.new
        for normal in (False,True):
            tex=nodes.new('ShaderNodeTexImage')
            path=OUT/'Textures'/('T_AF_'+family+('_N' if normal else '')+'.tga')
            tex.image=bpy.data.images.load(str(path),check_existing=True)
            tex.image.colorspace_settings.name='Non-Color'
            if not tex.image.packed_file:tex.image.pack()
            tex.location=(-1120,-300 if normal else 310)
            sep=nodes.new('ShaderNodeSeparateColor')
            sep.location=(-775,tex.location.y)
            connect(tex.outputs[0],sep.inputs[0])
            if normal:
                invert=nodes.new('ShaderNodeMath');invert.operation='SUBTRACT'
                invert.inputs[0].default_value=1
                invert.location=(-582,-425)
                connect(sep.outputs[1],invert.inputs[1])
                comp=nodes.new('ShaderNodeCombineColor');comp.location=(-380,-290)
                for i in range(3):connect(invert.outputs[0] if i==1 else sep.outputs[i],comp.inputs[i])
                bump=nodes.new('ShaderNodeNormalMap');bump.location=(-191,-307)
                connect(comp.outputs[0],bump.inputs['Color'])
                connect(bump.outputs[0],bs.inputs['Normal'])
            else:
                tint=nodes.new('ShaderNodeMixRGB');tint.blend_type='MULTIPLY'
                tint.inputs[0].default_value=1
                tint.inputs[1].default_value=(*color,1)
                tint.location=(-334,362)
                connect(sep.outputs[0],tint.inputs[2])
                connect(tint.outputs[0],bs.inputs['Base Color'])
                r=nodes.new('ShaderNodeMath');r.operation='MULTIPLY';r.location=(-334,141)
                r.inputs[0].default_value=rough*1.2
                connect(sep.outputs[1],r.inputs[1]);connect(r.outputs[0],bs.inputs['Roughness'])
    if key==I:
        bs.inputs['Emission Color'].default_value=(*color,1)
        bs.inputs['Emission Strength'].default_value=3.2
    return mat

def fbx(objs,label):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objs:obj.select_set(True)
    path=OUT/'FBX'/(label+'.fbx')
    bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,apply_unit_scale=True,
        mesh_smooth_type='FACE',axis_forward='-Y',axis_up='Z',add_leaf_bones=False,
        bake_anim=False,use_triangles=True)
    return [label, sum(len(o.data.loop_triangles) for o in objs),
            sorted(set(m.name for o in objs for m in o.data.materials))]

def animate(obj,axis,dist,duration):
    obj.rotation_mode='XYZ'
    origin=obj.location.copy()
    for t,k in [(0,0),(.36,1),(1,0)] if axis not in (1,2,3) else [(0,0),(.42,.63),(1,1)]:
        if axis in (1,2,3):
            obj.rotation_euler[axis-1]=radians(k*dist)
            key='rotation_euler'
        else:
            obj.location=origin+Vector((0,0,-k*dist) if axis==4 else (-k*dist,0,0))
            key='location'
        obj.keyframe_insert(data_path=key,frame=1+t*duration*60)

def export():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version=0
    scene=bpy.context.scene
    scene.unit_settings.system='METRIC'
    scene.unit_settings.scale_length=.01
    scene.render.fps=60
    scene.frame_end=75
    finishes[A]=(linear(coat),.54,.316) if kind=='cannon' else (tuple(v*.74 for v in linear(coat)),.63,.384)
    finishes[I]=(linear(light),.16,.22)
    mats={k:shader(k,v) for k,v in finishes.items() if k in frame.s+motion.s+insert.s}
    axis={'coil':1,'field':1,'rotor':1,'rockets':1,'cylinder':1,'saw':2,'disk':3,'jaw':4}.get(kind,0)
    pivot=(mx-8 if axis==2 else mx-6 if axis==3 else 0,0,mz if axis in (1,2,3) else 0)
    label='SM_'+name
    assert I in frame.s and A in frame.s and motion.v and (bool(insert.v)==(name in mag)),name
    obj=frame.object(label+('_Open' if insert.v else ''),mats)
    part=motion.object(label+'_Action',mats,pivot)
    pieces=[obj]
    if insert.v:pieces.append(insert.object(label+'_Mag',mats))
    meshes=[fbx(pieces,label),fbx([part],label+'_Action')]
    if insert.v:
        meshes.extend(fbx([o],o.name) for o in pieces)
        clip=pieces[1]
        for f,z in ((21,0),(38,16),(51,16),(66,0)):
            clip.location=(mag[name][1]*z,0,-z)
            clip.keyframe_insert(data_path='location',frame=f)
    animate(part,axis,travel,duration)
    scene.frame_set(1)
    for scr in bpy.data.screens:
        for area in scr.areas:
            if area.type=='VIEW_3D':
                space=area.spaces.active
                space.clip_end=5000
                space.region_3d.view_distance=(mx+span)*1.41
                space.region_3d.view_location=(mx*.34,0,mz-2)
                space.region_3d.view_rotation=Vector((.41,1,-.28)).to_track_quat('-Z','Y')
                space.overlay.show_overlays=False
                space.shading.color_type='MATERIAL'
                space.shading.light='STUDIO'
                space.shading.show_cavity=True
    bpy.ops.object.select_all(action='DESELECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Blend'/(name+'.blend')),compress=True)
    return dict(name=name,form=form,kind=kind,axis=axis,pivot=pivot,travel=travel,duration=duration,
                shell=finishes[A],ion=finishes[I],meshes=meshes)

def build():
    global name,kind,coat,light,travel,duration,span,style,width,form,mx,my,mz,rx,rz,aux,frame,motion,insert,dest,sci
    for folder in ('FBX','Blend','Textures'):(OUT/folder).mkdir(exist_ok=True)
    data={'materials':dict(finishes),'models':[]}
    cases=['// Generated by Tools/ArmoryForge/Atelier/BuildArsenal.py. Units are cm, degrees, seconds.']
    for index,(name,kind,coat,light,travel,duration,span,style,width) in enumerate(rows):
        if os.getenv('MA_ONLY') and name not in os.environ['MA_ONLY'].split(','):continue
        print('BUILD',name)
        travel,duration,span,width=map(float,(travel,duration,span,width))
        form=forms.get(name,name)
        mx,my,mz=mu[form]
        my=-my  # FBX converts the Blender lateral axis to Unreal handedness.
        (rx,_,rz),aux=hand[form]
        sci=index<25
        frame,motion,insert=Geometry(),Geometry(),Geometry()
        dest=frame
        {'carbine':rifle,'bolt':rifle,'slide':sidearm,'pump':pump,
         'cannon':capacitor_cannon,'rail':power,'field':power,'coil':power,'rotor':rotary,'rockets':rotary,
         'saw':toolhead,'blade':toolhead,'jaw':toolhead,'disk':instrument,'syringe':instrument}.get(kind,heavy)()
        rec=export()
        data['models'].append(rec)
        cases.append('case EForm::%s: return {%d, %s, %s, FVector(%s), FLinearColor(%s), %s};'%(
            form,rec['axis'],travel,duration,', '.join(map(str,rec['pivot'])),
            ', '.join('%.5ff'%n for n in rec['ion'][0]),'true' if kind in ('pump','bolt') else 'false'))
    if len(data['models'])==47:
        (OUT/'manifest.json').write_text(json.dumps(data,indent=2))
        (OUT/'ArmoryProfiles.inl').write_text('\n'.join(cases)+'\n')
if __name__=='__main__':build()

