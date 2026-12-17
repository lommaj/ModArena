"""Rook original outfit fit, skin and UV assembly. Offline only, centimetres, Z-up."""
import hashlib, math, zipfile
from pathlib import Path
from collections import defaultdict

for name,digest in {
    'system.zip':'b542127a8e25547c7c29c19f2d1d2adb9a664c80396ecd694095dbc8028a0107',
    'base.obj':'8e761e6624b8f54536409135d1636da63b32486a90d4897f84e121d144f6fb4c',
    'young.target':'70e228ba7164737dae664454394536fc5935fa48d333c1a97d77e2dc6eacc5f5'
}.items():
    with open(name,'rb') as stream: assert hashlib.file_digest(stream,'sha256').hexdigest()==digest, name
z=zipfile.ZipFile('system.zip')

class V(tuple):
    def __new__(cls,*args):return super().__new__(cls,args)
    def __add__(a,b):return V(*(x+y for x,y in zip(a,b)))
    def __sub__(a,b):return V(*(x-y for x,y in zip(a,b)))
    def __mul__(a,s):return V(*(x*s for x in a))
    def dot(a,b):return sum(x*y for x,y in zip(a,b))
    def cross(a,b):return V(a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
    def length(a):return math.sqrt(a.dot(a))
    def norm(a):return a*(1/max(1e-9,a.length()))
zero=V(0,0,0)
def mean(v):return sum(v,zero)*(1/len(v))
def obj(src):
    pts,uv,f=[],[],[]
    g=''
    for line in src.splitlines():
        if line.startswith('v '):pts.append(V(*map(float,line.split()[1:])))
        if line.startswith('vt '):uv.append(V(*map(float,line.split()[1:3])))
        if line.startswith('g '):g=line[2:]
        if line.startswith('f '):f.append((g,[tuple(int(a)-1 for a in v.split('/')[:2]) for v in line.split()[1:]]))
    return pts,uv,f
pts,uv,f=obj(Path('base.obj').read_text())
for row in Path('young.target').read_text().splitlines():
    if not row or row.startswith('#'):continue
    i,x,y,a=row.split()
    pts[int(i)]+=V(float(x),float(y),float(a))
groups=defaultdict(set)
for group,face in f:
    groups[group].update(i for i,j in face)
joints={g[6:]:mean([pts[k] for k in ids]) for g,ids in groups.items() if g.startswith('joint-')}
def proxy(asset):
    geo,tex,tris=obj(z.read(asset+'.obj').decode())
    maps=z.read(asset+'.mhclo').decode().split('verts 0\n')[1].splitlines()
    out=[]
    for row in maps[:len(geo)]:
        r=row.split()
        if len(r)==1:out.append(pts[int(r[0])])
        else:
            assert len(r)==9
            out.append(sum((pts[int(r[i])]*float(r[i+3]) for i in range(3)),zero)+V(*map(float,r[6:])))
    assert len(out)==len(geo)
    return out,tex,tris
def dimensions(ps):
    return tuple((round(min(a),3),round(max(a),3)) for a in zip(*ps))
bones={}
for row in Path('Pose.txt').read_text().splitlines():
    name,x,y,a=row.split()
    bones[name]=V(float(x),float(y),float(a))

def linear(t,curve):
    for (a,va),(b,vb) in zip(curve,curve[1:]):
        if t<=b:return va+(vb-va)*max(0.,(t-a)/(b-a))
    return curve[-1][1]
def smooth(a,b,t):
    x=min(1,max(0,(t-a)/(b-a)))
    return x*x*(3-2*x)
def blend(w1,w2,t):
    return {k:w1.get(k,0)*(1-t)+w2.get(k,0)*t for k in set(w1)|set(w2)}
def weight(y,pairs):
    for (a,A),(b,B) in zip(pairs,pairs[1:]):
        if y<b:return blend({A:1},{B:1},smooth(a,b,y))
    return {pairs[-1][1]:1}

def mapbody(p,section):
    x,y,d=p
    s=1 if x>=0 else -1
    side='l' if s==1 else 'r'
    suffix='_'+side
    q=abs(x)
    g=lambda name:joints[side+'-'+name]
    h=linear(y,[(-8.43,0),(-7.46,8.25),(-3.11,50.25),(1.15,94.),(5.81,143.6),(6.86,152.8),(7.83,162.6),(10,186.9)])
    # Keep the heels level, with the knees and ankles centered on the template.
    shift=linear(y,[(-8.43,5.6),(-7.45,5.6),(-3.11,3.),(1.15,1.2),(2.,0.)])
    front=linear(y,[(-8.43,1.1),(-7.45,1.1),(-3.11,.35),(1.15,-2.8),(4.,-.7),(6.,1.2),(6.85,0.),(7.82,3.9),(10.,3.9)])
    width=linear(y,[(-8.43,10.),(5.,10.),(6.8,10.2),(7.15,11.55),(10.,11.55)])
    pos=V(x*width-s*shift*smooth(0,.8,q),front-d*width,h)
    bodyweights=weight(y,[(1.7,'pelvis'),(2.2,'spine_01'),(2.85,'spine_02'),(3.45,'spine_03'),(4.3,'spine_04'),
        (5.72,'spine_05'),(6.53,'neck_01'),(6.9,'neck_02'),(7.18,'head')])
    if section in ('Eyes','Hair','Brows'):return pos,{'head':1.}
    if y<1.6:
        lw=weight(y,[(-7.83,'foot'+suffix),(-7.,'calf'+suffix),(-3.71,'calf'+suffix),
            (-2.51,'thigh'+suffix),(.54,'thigh'+suffix),(1.6,'pelvis')])
        if section=='Boots':
            lw=blend(lw,{'ball'+suffix:1},smooth(1.16,1.90,d))
        leg=1 if section in ('Boots','Denim') else 0
        bodyweights=blend(bodyweights,lw,leg)
    if (y>1.60 and q>1.35) or (section=='Skin' and q>3.6):
        # Shoulder-to-cuff weights are derived from the fitted garment. Fine
        # fingers keep the palm pose, with the open hand entirely on its wrist.
        arm=smooth(1.35,2.60,q)*smooth(1.0,2.5,y)
        if section=='Skin' and q>3.6:arm=1.
        elbow=smooth(2.97,4.10,q)
        cuff=smooth(4.44,5.20,q)
        shoulder=g('shoulder')
        el=g('elbow')
        hand=g('hand')
        def swage(a,b,parent,child):
            D=b-a
            t=(p-a).dot(D)/D.dot(D)
            off=p-a-D*t
            return bones[parent+suffix]+(bones[child+suffix]-bones[parent+suffix])*t+V(off[0],-off[2],off[1])*10.0
        upper=swage(shoulder,el,'upperarm','lowerarm')
        lower=swage(el,hand,'lowerarm','hand')
        tip=p-hand
        palm=bones['hand'+suffix]+V(tip[0],-tip[2],tip[1])*9.25
        if section=='Skin' and q>4.31:
            # The distal fingertips extend below the hip plane in this pose.
            # Keep them on the palm and let the sleeve overlap the wrist.
            cuff=1.
        ap=upper*(1-elbow)+lower*elbow
        ap=ap*(1-cuff)+palm*cuff
        pos=pos*(1-arm)+ap*arm
        aw=blend({'upperarm'+suffix:1},{'lowerarm'+suffix:1},elbow)
        aw=blend(aw,{'hand'+suffix:1},cuff)
        bodyweights=blend(bodyweights,aw,arm)
    return pos,bodyweights

palette={
    'Skin':('skins/middleage_caucasian_male/middleage_lightskinned_male_diffuse.png',.53),
    'Eyes':('eyes/materials/bluegreen_eye.png',.28),
    'Hair':('hair/short01/short01_diffuse.png',.64),
    'Brows':('eyebrows/eyebrow001/eyebrow001.png',.64),
    'Jacket':('clothes/male_casualsuit05/male_casualsuit05_diffuse.png',.68),
    'Denim':('clothes/male_casualsuit05/male_casualsuit05_diffuse.png',.78),
    'Boots':('clothes/shoes03/shoes03_diffuse.png',.58),
    'Harness':('',.62), 'Band':('',.46), 'Reflector':('',.32)
}
for section,(src,rough) in palette.items():
    if src and section!='Denim':
        Path('T_Rook_'+section+'.png').write_bytes(z.read(src))
Path('T_Rook_Jacket_N.png').write_bytes(z.read('clothes/male_casualsuit05/male_casualsuit05_normal.png'))
Path('T_Rook_Alt.png').write_bytes(z.read('skins/middleage_african_male/middleage_darkskinned_male_diffuse.png'))
vertices=[]
faces=[]
def vertex(p,n,t,w):
    clean=sorted((b,f) for b,f in w.items() if f>.008)
    total=sum(f for b,f in clean)
    assert total>.955 and len(clean)<=8 and n.length()>.99
    assert all(b in bones for b,f in clean)
    row=[clean[0][0],*(round(x,7) for x in (*p,*n,*t)),len(clean)]
    for b,f in clean:row.extend((b,round(f/total,7)))
    vertices.append(row)
    return len(vertices)-1

def surface(section,geo,tex,tris):
    # Exclude all hidden skin before emitting geometry. The imported renderable
    # mesh contains only head/neck and hands under the completed outfit.
    if section=='Skin':
        def keep(i):
            x,y,d=geo[i]
            return y>=6.04 and abs(x)<1.1 or abs(x)>4.31 and 1<y<4.1
        tris=[(g,v) for g,v in tris if g=='body' and all(keep(i) for i,u in v)]
    labels=[section]*len(geo)
    if section=='Jacket':
        adj=defaultdict(set)
        for g,v in tris:
            for k,u in v:adj[k].update(i for i,j in v)
        todo=[min(range(len(geo)),key=lambda i:geo[i][1])]
        while todo:
            i=todo.pop()
            if labels[i]=='Denim':continue
            labels[i]='Denim'
            todo.extend(adj[i])
    transformed={i:mapbody(geo[i],labels[i]) for g,v in tris for i,j in v}
    n=defaultdict(lambda:zero)
    emit=[]
    for g,v in tris:
        for k in range(2,len(v)):
            tri=[v[0],v[k-1],v[k]]
            a,b,c=[transformed[i][0] for i,j in tri]
            normal=(b-a).cross(c-a)
            if normal.length()<.00001:continue
            for i,j in tri:n[i]+=normal.norm()
            emit.append(tri)
    cache={}
    for tri in emit:
        ids=[]
        for i,j in tri:
            if (i,j) not in cache:
                p,w=transformed[i]
                if n[i].length()<.001:n[i]=V(0,-1,0)
                cache[i,j]=vertex(p,n[i].norm(),tex[j],w)
            ids.append(cache[i,j])
        faces.append((*ids,list(palette).index(labels[tri[0][0]])))
    print(section,len(cache),len(emit),dimensions([p for p,w in transformed.values()]))

surface('Skin',pts,uv,f)
for section,asset in [('Eyes','eyes/high-poly/high-poly'),('Hair','hair/short01/short01'),
                      ('Brows','eyebrows/eyebrow001/eyebrow001'),('Jacket','clothes/male_casualsuit05/male_casualsuit05'),
                      ('Boots','clothes/shoes03/shoes03')]:
    surface(section,*proxy(asset))
# Sew raised striped webbing onto the shell. Sample the jacket surface at
# each stitch, so panel seams rise with its padding rather than floating.
shell,tr,polys=proxy('clothes/male_casualsuit05/male_casualsuit05')
segments=[]
for g,v in polys:
    if max(shell[i][1] for i,j in v)<2:continue
    for i in range(2,len(v)):
        a,b,c=[shell[k] for k,t in [v[0],v[i-1],v[i]]]
        det=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
        if abs(det)>1.e-8:
            segments.append((a,b-a,c-a,det,min(a[1],b[1],c[1]),max(a[1],b[1],c[1])))
def fabric(x,y,side):
    heights=[]
    for a,b,c,det,lo,hi in segments:
        if y<lo or y>hi:continue
        u=((x-a[0])*c[1]-(y-a[1])*c[0])/det
        v=((y-a[1])*b[0]-(x-a[0])*b[1])/det
        if min(u,v,1-u-v)>=-.00001: heights.append(a[2]+u*b[2]+v*c[2])
    assert heights,(x,y)
    return (max if side>0 else min)(heights)
def patch(section,side,x,y,width,height,elevation=.044,tilt=0):
    grid={}
    columns=max(2,math.ceil(width/.095))
    rows=max(2,math.ceil(height/.095))
    for i in range(rows+1):
        for j in range(columns+1):
            dy=height*(i/rows-.5)
            xx=x+width*(j/columns-.5)+tilt*dy
            yy=y+dy
            zz=fabric(xx,yy,side)+side*(elevation+.035)
            p,w=mapbody(V(xx,yy,zz),'Jacket')
            grid[i,j]=(p,w)
    index={}
    for (i,j),(p,w) in grid.items():
        across=grid[i,min(j+1,columns)][0]-grid[i,max(0,j-1)][0]
        up=grid[min(i+1,rows),j][0]-grid[max(0,i-1),j][0]
        n=across.cross(up).norm()*side
        index[i,j]=vertex(p,n,(j/columns,i/rows),w)
        if i and j:
            a,b,c,d=index[i-1,j-1],index[i-1,j],index[i,j],index[i,j-1]
            for tri in ((a,b,c),(a,c,d)):
                faces.append((*(tri if side>0 else tri[::-1]),list(palette).index(section)))
for side in (-1,1):
    for shoulder in (-1,1):
        x=shoulder*1.12
        patch('Harness',side,x,4.47,.38,3.74,.06,shoulder*.04)
        patch('Band',side,x,4.47,.23,3.71,.087,shoulder*.04)
        for y in (3.03,3.23,5.44):
            patch('Reflector',side,x+(y-4.47)*shoulder*.04,y,.27,.093,.105,shoulder*.04)
    patch('Harness',side,0,3.61,2.64,.43,.126)
    patch('Band',side,0,3.61,2.59,.23,.157)
# Offset team crest, a split chevron across the rear yoke and forward bib.
patch('Harness',-1,0,4.94,1.83,1.61,.079)
patch('Band',-1,0,4.94,1.65,1.47,.114)
for s in (-1,1):
    patch('Reflector',-1,s*.327,4.92,.258,.94,.14,-s*.47)
patch('Harness',1,-.55,4.96,.74,.48,.08)
patch('Band',1,-.55,4.96,.67,.39,.103)
for x in (-.69,-.51):patch('Reflector',1,x,4.96,.092,.26,.135,-.36)
def check():
    weighted=set()
    for row in vertices:
        assert len(row)==10+row[9]*2
        assert abs(sum(row[11::2])-1.)<.00001
        assert all(w>0 for w in row[11::2])
        weighted.update(row[10::2])
    regions={'head'}|{bone+'_'+side for bone in ['upperarm','lowerarm','hand','thigh','calf','foot'] for side in 'lr'}
    assert not regions-weighted, regions-weighted
    assert {face[3] for face in faces}==set(range(len(palette)))
    for a,b,c,k in faces:
        assert 0<=min(a,b,c) and max(a,b,c)<len(vertices)
        p,q,r=[V(*vertices[i][1:4]) for i in [a,b,c]]
        assert (q-p).cross(r-p).length()>.000001, (a,b,c)
    print('Weighted bones',len(weighted),'impact regions',len(regions))
check()
with open('Rook.mesh','w') as out:
    print(len(vertices),len(faces),len(palette),file=out)
    for name in palette: print(name,.5,.5,.5,file=out)
    for v in vertices: print(*v,file=out)
    for face in faces: print(*face,file=out)
print('Rook',len(vertices),'vertices',len(faces),'triangles')
