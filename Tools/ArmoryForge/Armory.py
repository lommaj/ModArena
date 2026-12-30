"""Original ModArena decorative low-poly skins, rendered geometry only.
Build.ps1 runs this in a disposable Blender background process. Artist coordinates
match the UE collector pivot. The FBX export reflects Y to match ShieldForge.
"""
import sys
sys.dont_write_bytecode=True
from pathlib import Path
from math import sin,cos,tau,pi,radians,tan
import traceback,struct,zlib,json,hashlib
import bpy,bmesh
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree

def spark():
    # Compact squared silhouette. Open notch and single bright nub for the
    # front alignment cue. A small flush module tucks beneath the dust cover.
    stem()
    slab([(-4.32,-4.02),(-3.61,-2.09),(19.82,-2.09),(19.28,-5.66),
          (9.67,-5.66),(6.34,-6.11),(-3.32,-6.11)],-2.51,2.51,C,.19,2)
    box(7.87,0,-.83,24.71,5.79,4.24,O,.27,.58,n=2)
    box(7.82,0,1.06,23.77,4.32,.86,S,.15,.36)
    pair(6.98,2.86,-1.87,22.18,.32,.55,T,.08,.14)
    for k in range(6):
        pair(-3.34+k*.78,2.88,-.41,.41,.26,2.45,C,.071,.087,.24)
    for k in range(3):
        stripe(15.29+k*1.33,2.925,-.34,.84,1.14,S)
    pair(6.73,2.87,-.38,7.22,.28,1.76,C,.085,.27)
    pair(6.52,3.014,-.42,5.74,.124,1.38,T,.054,.13)
    box(1.11,-2.62,-3.85,4.14,.51,.77,S,.097,.21)
    pin(5.38,2.51,-3.95)
    box(-4.46,0,-.73,.46,4.64,2.86,C,.14,.16)
    for j in range(5):box(-4.72,0,-1.57+j*.43,.16,3.88,.19,O,.025,.046)
    box(-2.12,0,1.45,2.35,5.27,.9,C,.11,.27)
    pair(-2.12,1.65,2.19,2.31,1.68,1.31,C,.17,.24)
    for side in (-1,1):
        rod(-3.32,side*1.57,2.34,.19,.237,E,n=12)
    box(18.01,0,1.97,1.97,.65,1.41,C,.112,.18)
    rod(17.05,0,2.39,.19,.235,I,n=12)
    rod(20.4,0,-.44,1.84,1.51,T,.95,20,.108)
    rod(21.12,0,-.44,.89,1.34,C,.97,20,.068)
    box(15.93,0,-5.96,7.79,3.78,2.25,O,.19,.48)
    rod(18.86,0,-6.07,4.15,1.29,C)
    rod(20.89,0,-6.07,.62,1.26,T,.86)
    for j in range(5):pair(13.55+j*.94,1.89,-6.07,.51,.27,1.16,C,.061,.095)

def wave():
    # Warm field-tan hard cover, straight stock rails, curved dark magazine.
    stem()
    stock(-12.87,O)
    box(7.84,0,-1.48,25.79,6.36,7.62,S,.41,.9,n=2)
    box(7.91,0,-4.73,24.72,6.62,1.91,C,.2,.47)
    box(7.13,0,2.12,24.12,6.01,.94,O,.13,.26)
    side_port(6.8,3.21,.32,11.97)
    pair(-1.6,3.12,-1.59,4.96,.58,1.92,C,.095,.34)
    pin(-1.49,3.47,-1.54,.58)
    for k in range(3):stripe(12.16+k*.86,3.189,-2.92,.46,.81,T)
    box(16.96,0,-6.02,9.02,6.95,3.86,O,.27,.95,-.107)
    slab([(13.11,-6.73),(21.11,-6.73),(22.21,-11.21),(24.76,-16.39),
          (28.01,-20.35),(21.38,-24.83),(17.04,-19.42),(14.23,-13.34)],-2.73,2.73,O,.29,2)
    for j in range(4):
        pair(15.07+j*1.62,2.76,-11.21,.94,.39,6.63,C,.092,.18,.254)
        pair(17.69+j*1.65,2.76,-16.52,.94,.39,4.94,C,.075,.18,.488)
        pair(20.92+j*1.44,2.76,-21.34+j*.89,.94,.39,3.62,C,.08,.16,.654)
    box(24.58,0,-22.62,8.54,5.93,1.24,T,.18,.36,.58)
    rod(34.55,0,-.86,34.09,1.59,C)
    box(30.61,0,-.89,23.26,5.36,5.88,S,.31,.79)
    box(30.61,0,-3.86,22.87,4.95,1.58,C,.22,.43)
    for j in range(9):
        pair(21.45+j*2.21,2.71,-.55,1.46,.24,2.65,C,.093,.37,-.24)
        pair(21.45+j*2.21,2.81,-.55,.73,.14,1.86,O,.044,.22,-.24)
        box(21.66+j*2.21,0,-4.58,1.2,5.27,.52,T,.075,.17)
    rail(9.37,2.76,25)
    rail(32.62,2.11,19)
    # Tall, faceted close-range sight housing and open center.
    box(4.64,0,3.75,6.46,5.88,1.54,O,.21,.49)
    rod(4.31,0,6.18,4.44,3.04,C,2.46,8,.147)
    rod(2.06,0,6.18,.52,3.09,S,2.64,8,.071)
    box(3.46,0,4.91,.83,.31,1.42,T,.065,.13)
    box(3.46,0,5.79,.46,.35,.42,I,.072,.10)
    pin(4.45,2.96,3.87)
    rod(41.73,0,-.86,2.16,2.42,O,n=16)
    box(41.73,0,1.99,1.82,2.66,3.56,O,.156,.29)
    sight(41.73,3.01,True)
    rod(52.22,0,-.86,5.68,2.33,O,1.24,18)
    rod(54.9,0,-.86,1.18,2.48,C,1.42,18)
    for i in range(4):rod(46.03+i*1.16,0,-.86,.61,1.79,T if i==2 else O,n=16)

def salt_prism():
    # Long, uninterrupted barrel. Large glass and a swept round knob on the near face.
    stem()
    stock(-13.21,S,True)
    slab([(-4.59,-.31),(17.75,.36),(29.28,-.47),(34.81,-1.86),(34.81,-3.98),
          (20.22,-5.62),(14.09,-6.29),(-4.59,-5.24)],-3.14,3.14,S,.31,2)
    rod(10.49,0,.21,30.41,2.49,O,n=24)
    rod(17.08,0,.21,2.03,2.89,C)
    pair(5.96,3.14,-2.22,18.41,.45,2.48,O,.14,.31)
    pair(7.32,3.41,-1.97,12.73,.21,1.23,C,.078,.18)
    pair(8.03,3.54,-1.97,9.97,.21,.85,T,.051,.13)
    rod(.99,-3.69,.01,5.19,.71,T,axis='Y')
    box(.96,-5.97,-1.14,1.17,1.24,3.71,O,.19,.54,-.43)
    rod(.31,-6.19,-2.94,2.17,1.08,C,n=18,b=.21,axis='Y')
    rod(.31,-7.24,-2.94,.39,.79,T,n=16,axis='Y')
    rail(7.33,2.81,23)
    optic(6.82,7.02,23.11,3.08,O)
    box(16.19,0,-7.62,8.67,5.52,6.17,C,.26,.66)
    box(16.19,0,-10.54,8.91,5.92,.93,T,.14,.26)
    pair(16.21,2.81,-8.23,6.09,.42,2.51,O,.11,.23)
    for j in range(6):pair(19.94+j*2.36,3.12,-2.43,1.34,.26,1.72,C,.095,.25,.44)
    rod(43.87,0,.21,43.43,1.44,O,n=24)
    for x in (25.22,26.51,27.8,29.09,30.38,31.67,32.96,34.25,35.54):
        rod(x,0,.21,.73,1.68,C,n=16)
    rod(64.19,0,.21,8.41,2.36,O,1.08,20,.18)
    rod(68.06,0,.21,1.31,2.57,C,1.24,20,.13)
    for j in range(3):pair(62.18+j*1.96,2.23,.21,1.36,.39,1.82,C,.085,.29)
    # Folded twin support struts with rubber heel clamps.
    for y in (-2.47,2.47):
        box(39.06,y,-4.66,14.71,1.37,1.39,C,.181,.39,-.12)
        box(45.79,y,-5.43,2.17,1.78,2.17,T,.123,.29,-.12)
    rod(32.24,0,-3.79,7.73,1.42,O,axis='Y')
    pin(32.24,3.89,-3.79,.62)

def nova():
    # Q3A Heavy 6-Barrel Rotary Chaingun: six spinning barrels, CNC barrel clamps,
    # heavy cylindrical drive housing, top chainsaw arch handle & belt-fed ammo box.
    stem()
    stock(-12.8,C,True)
    # Contoured armored receiver & cylindrical rotary motor drum
    slab([(-4.6,.9),(-2.8,2.8),(18.5,2.8),(21.2,1.2),(21.2,-4.6),
          (18.2,-6.5),(10.8,-6.5),(8.4,-5.4),(-4.6,-5.4)],-3.6,3.6,O,.28,2)
    lathe([(14.0,3.2),(15.0,4.6),(21.5,4.8),(22.8,4.1)],O,0,0,.14,20,note='motor_drum')
    lathe([(21.0,4.3),(22.6,4.6),(23.5,4.1)],T,0,0,.14,20,note='motor_collar')
    pair(7.0,3.6,-1.6,20.5,.45,3.2,S,.12,.45)
    side_port(6.2,3.72,.2,11.5)
    # Side-mounted heavy ammunition box with visible brass cartridge belt
    box(16.2,-2.2,-11.2,13.6,11.2,12.2,S,.42,.95,n=2)
    box(16.2,-2.2,-17.0,14.0,11.8,1.5,O,.2,.4)
    box(16.2,-2.2,-5.8,14.0,11.8,1.5,O,.2,.4)
    box(16.2,-7.9,-11.2,10.8,.55,7.4,O,.16,.45)
    for i in range(5):
        box(12.4+i*1.9,-8.2,-11.2,.88,.35,6.2,T,.09,.18)
    for i in range(5):
        x=11.6+i*2.15
        rod(x,-5.2,-2.9,6.6,.85,S,n=12,axis='Y')
        rod(x,-8.4,-2.9,.55,.82,T,n=12,axis='Y')
        rod(x,-8.62,-2.9,.35,.48,E,n=12,axis='Y')
    # Top arched industrial carry handle & rear heat LEDs
    slab([(1.5,2.6),(4.6,2.6),(7.2,7.2),(21.5,7.2),(24.2,2.6),(27.2,2.6),
          (23.8,9.2),(5.2,9.2)],-1.45,1.45,O,.24,2,note='carry_arch')
    box(14.5,0,8.2,13.2,3.4,1.65,C,.22,.42)
    for i in range(4):
        box(10.8+i*2.4,0,9.05,1.1,2.6,.35,I if i==0 else T,.04,.08)
    # Six-barrel rotating Gatling cluster + central drive shaft
    rod(38.2,0,.14,32.5,1.15,C,n=12)
    for b in range(6):
        ang=b*tau/6.0+pi/6.0
        by,bz=2.32*cos(ang),.14+2.32*sin(ang)
        rod(38.6,by,bz,34.4,.78,O,inner=.42,n=12,b=.05)
        rod(55.4,by,bz,1.55,.88,T,inner=.44,n=12,b=.04)
    # Three heavy machined circular rotary barrel clamp discs
    for cx,col in ((27.5,T),(39.5,S),(51.6,T)):
        rod(cx,0,.14,1.65,3.75,col,n=20,b=.12)
        rod(cx,0,.14,.65,3.98,C,inner=3.45,n=20,b=.06)
    # Underside heat rail + cooling ribs
    box(30.5,0,-4.4,15.4,4.2,2.2,C,.18,.42)
    for i in range(5):
        box(25.2+i*2.4,0,-5.1,1.3,5.0,1.4,O,.12,.28)
    sight(14.5,8.8,True)

def comet():
    # Q3A 40mm Revolving Grenade Launcher: wide fluted 6-chamber revolving drum
    # with visible brass/crimson 40mm shells, flared 40mm muzzle bell & ladder sight.
    stem()
    stock(-11.8,O)
    # Arched heavy upper frame spanning over the exposed grenade drum
    slab([(-4.6,.6),(-2.8,2.6),(10.5,2.6),(11.6,4.2),(24.6,4.2),(25.8,2.2),
          (25.8,-4.5),(23.4,-4.5),(23.4,1.4),(11.2,1.4),(11.2,-5.6),(-4.6,-5.6)],
         -3.2,3.2,O,.24,2,note='gl_frame')
    box(12.0,0,3.5,26.0,4.2,1.6,T,.18,.38)
    rail(11.0,4.35,16)
    pair(2.0,3.25,-.8,9.4,.42,4.1,S,.12,.55)
    for i in range(3):
        stripe(.4+i*.95,3.52,-.8,.55,.82,E if i==2 else I)
    # Exposed 6-chamber revolving 40mm grenade cylinder drum
    rod(17.5,0,-4.6,13.6,6.4,C,n=24,b=.18)
    for x in (11.1,23.9):
        rod(x,0,-4.6,1.35,7.35,T,n=24,b=.14)
        rod(x,0,-4.6,.62,7.62,O,inner=6.85,n=24,b=.08)
    # Six outer flutes + seated 40mm grenades with brass rims & crimson warhead domes
    for i in range(6):
        ang=i*tau/6.0+pi/6.0
        cy,cz=4.65*cos(ang),-4.6+4.65*sin(ang)
        rod(17.5,cy,cz,12.2,2.28,O,inner=1.78,n=16,b=.09)
        # Brass cartridge base + olive body + rounded crimson/gold grenade nose
        rod(14.5,cy,cz,4.2,1.68,T,n=14,b=.08)
        lathe([(16.4,1.65),(20.2,1.65),(22.1,1.32),(23.1,.72),(23.5,.18)],S,0,cy,cz,14,note='grenade')
    # Wide-bore flared 40mm launcher barrel (lathe profile with stepped rings & bell muzzle)
    lathe([(24.0,4.2),(25.4,4.8),(37.2,4.5),(38.6,5.2),(41.4,5.4),(42.6,4.9),
           (42.6,3.7),(41.2,3.5),(24.6,3.5)],O,0,0,-.18,24,closed_loop=True,note='gl_barrel')
    rod(26.2,0,-.18,5.5,3.6,C,n=18)
    for x,col in ((27.6,T),(32.4,S),(36.8,T),(40.8,S)):
        rod(x,0,-.18,1.15,5.65 if x>39 else 5.15,col,inner=4.3,n=20,b=.1)
    # Chunky fold-up grenade ladder sight + angled tactical foregrip
    box(36.2,0,5.2,2.4,2.8,2.2,O,.14,.28)
    pair(36.2,1.1,6.5,.6,.35,2.2,C,.05,.09)
    for h in range(3):
        box(36.2,0,5.6+h*.72,.45,2.3,.24,I if h==1 else T,.03,.06)
    sight(4.2,4.55)
    box(31.4,0,-5.4,9.6,5.2,3.1,C,.18,.48)
    box(31.8,0,-9.8,4.9,4.4,8.6,S,.3,.72,.16)
    for i in range(4):
        box(32.2-i*.18,0,-7.8-i*1.35,5.3,4.9,.58,C,.09,.16,.16)

extra={
    'Spark':(spark,[.16,.18,.20],[.18,.95,.42],[21.565,0,-.44],[17.05,0,2.39]),
    'Wave':(wave,[.34,.28,.19],[1,.22,.12],[55.49,0,-.86],[41.73,0,5.7]),
    'SaltPrism':(salt_prism,[.16,.24,.15],[1,.22,.14],[68.715,0,.21],[6.82,0,7.02]),
    'Nova':(nova,[.46,.27,.09],[1,.48,.08],[56.59,0,.14],[14.5,0,10.6]),
    'Comet':(comet,[.44,.11,.08],[1,.38,.08],[42.775,0,-.18],[36.2,0,7.0]),
}
assert bpy.app.background
args=sys.argv[sys.argv.index('--')+1:]
out,hands=map(Path,args[:2])
batch=args[2] if len(args)>2 else "First"
assert batch in ('First','Second','Third','Relay','Salt','Fixed','Circuit','All','Projection','Audit')
assert out.resolve()==Path('C:/MA-Work/ArmoryLab')
log=out/('Build.log' if batch=='First' else batch+'.log')
log.write_text('')
def say(line):
    with log.open('a') as f:print(line,file=f,flush=True)

O,T,E,S,C,I='Obsidian','Titanium','Enamel','Signal','Carbon','Ion'
paints={
    O:([.026,.044,.065],.67,.34,0),
    T:([.32,.41,.47],.86,.25,0),
    E:([.78,.84,.76],.30,.28,0),
    S:([.98,.163,.018],.31,.28,0),
    C:([.007,.012,.018],.14,.52,0),
    I:([.024,.93,.69],.06,.18,3.2),
}
vertices,faces,colors,part=[],[],[],[]
def shape(vs,fs,color,bevel=0,n=1,note='part'):
    mesh=bmesh.new()
    points=[mesh.verts.new((x,-y,z)) for x,y,z in vs]
    for f in fs:mesh.faces.new([points[j] for j in f])
    bmesh.ops.recalc_face_normals(mesh,faces=list(mesh.faces))
    if bevel:
        bmesh.ops.bevel(mesh,geom=list(mesh.edges)+list(mesh.verts),offset=bevel,segments=n,clamp_overlap=True)
    bmesh.ops.remove_doubles(mesh,verts=list(mesh.verts),dist=.0005)
    bmesh.ops.dissolve_degenerate(mesh,edges=list(mesh.edges),dist=.0001)
    bmesh.ops.triangulate(mesh,faces=list(mesh.faces))
    assert all(e.is_manifold and e.is_contiguous for e in mesh.edges) and mesh.calc_volume()>0,note
    mesh.verts.index_update()
    base=len(vertices)
    vertices.extend(tuple(v.co) for v in mesh.verts)
    part.append((len(faces),note))
    faces.extend(tuple(base+v.index for v in f.verts) for f in mesh.faces)
    colors.extend([list(paints).index(color)]*len(mesh.faces))
    mesh.free()

def cut(x,z,l,h,k,angle=0):
    a,b=l*.5,h*.5
    k=min(a*.87,b*.87,k)
    s,c=sin(angle),cos(angle)
    p=[(-a+k,-b),(a-k,-b),(a,-b+k),(a,b-k),(a-k,b),(-a+k,b),(-a,b-k),(-a,-b+k)]
    return [(x+u*c-v*s,z+u*s+v*c) for u,v in p]

def slab(path,lo,hi,color,b=.08,n=1,axis='Y',note='plate'):
    assert lo<hi
    p=[(x,d,z) if axis=='Y' else (d,x,z) if axis=='X' else (x,z,d) for d in (lo,hi) for x,z in path]
    m=len(path)
    shape(p,[tuple(range(m)),tuple(range(m,2*m))]+[(i,(i+1)%m,(i+1)%m+m,i+m) for i in range(m)],color,b,n,note)

def box(x,y,z,l,w,h,color,b=.08,k=.08,angle=0,n=1):
    slab(cut(x,z,l,h,k,angle),y-w*.5,y+w*.5,color,b,n)
def pair(x,y,z,l,w,h,color,b=.05,k=.08,angle=0):
    for s in (-1,1):box(x,s*y,z,l,w,h,color,b,k,angle)

def rod(x,y,z,l,r,color,inner=0,n=16,b=.08,axis='X'):
    """Decorative cylinder or open circular rim with edge bevels."""
    a=l*.5
    b=min(b,a*.74,r*.32,(r-inner)*.4)
    rings=[(-a,r-b),(-a+b,r),(a-b,r),(a,r-b)]
    if inner:rings.extend([(a,inner+b),(a-b,inner),(-a+b,inner),(-a,inner+b)])
    pts=[]
    for d,w in rings:
        for i in range(n):
            t=(i+.5)*tau/n
            q,p=w*cos(t),w*sin(t)
            pts.append((x+d,y+q,z+p) if axis=='X' else (x+q,y+d,z+p) if axis=='Y' else (x+q,y+p,z+d))
    fs=[]
    for k in range(len(rings)-(0 if inner else 1)):
        j=(k+1)%len(rings)
        for i in range(n):
            u=(i+1)%n
            fs.append((k*n+i,k*n+u,j*n+u,j*n+i))
    if not inner:fs.extend([tuple(range(n)),tuple(range(len(pts)-n,len(pts)))])
    shape(pts,fs,color,note='rim' if inner else 'pin')

def lathe(profile,color,x0=0,y0=0,z0=0,n=24,axis='X',closed_loop=False,note='lathe'):
    """Revolve a 2D (axial, radius) profile into a smooth tapered/flared manifold solid."""
    pts=[]
    for d,w in profile:
        w=max(w,.03)
        for i in range(n):
            t=(i+.5)*tau/n
            q,p=w*cos(t),w*sin(t)
            pts.append((x0+d,y0+q,z0+p) if axis=='X' else (x0+q,y0+d,z0+p) if axis=='Y' else (x0+q,y0+p,z0+d))
    m=len(profile)
    fs=[]
    for k in range(m if closed_loop else m-1):
        j=(k+1)%m
        for i in range(n):
            u=(i+1)%n
            fs.append((k*n+i,k*n+u,j*n+u,j*n+i))
    if not closed_loop:
        fs.extend([tuple(range(n)),tuple(range(len(pts)-n,len(pts)))])
    shape(pts,fs,color,note=note)

def helix(x0,x1,y0,z0,r_coil,r_wire,turns,color,steps=48,n_seg=8,phase=0.0):
    """True 3D helical induction/accelerator coil wrapped around the X axis."""
    pts=[]
    for s in range(steps+1):
        u=s/steps
        x=x0+(x1-x0)*u
        ang=phase+turns*tau*u
        ca,sa=cos(ang),sin(ang)
        # Tangent along helix
        tx=(x1-x0)
        ty=-r_coil*turns*tau*sa
        tz=r_coil*turns*tau*ca
        tl=(tx*tx+ty*ty+tz*tz)**.5
        tx,ty,tz=tx/tl,ty/tl,tz/tl
        # Radial normal (0, ca, sa), binormal = T x N
        nx,ny,nz=0.0,ca,sa
        bx,by,bz=ty*nz-tz*ny,tz*nx-tx*nz,tx*ny-ty*nx
        bl=(bx*bx+by*by+bz*bz)**.5
        bx,by,bz=bx/bl,by/bl,bz/bl
        cx,cy,cz=x,y0+r_coil*ca,z0+r_coil*sa
        for k in range(n_seg):
            th=k*tau/n_seg
            ct,st=cos(th),sin(th)
            pts.append((cx+r_wire*(ct*nx+st*bx),cy+r_wire*(ct*ny+st*by),cz+r_wire*(ct*nz+st*bz)))
    fs=[]
    for s in range(steps):
        for k in range(n_seg):
            kn=(k+1)%n_seg
            fs.append((s*n_seg+k,s*n_seg+kn,(s+1)*n_seg+kn,(s+1)*n_seg+k))
    fs.append(tuple(range(n_seg)))
    fs.append(tuple(range(steps*n_seg,(steps+1)*n_seg)))
    shape(pts,fs,color,note='helix')

def sawblade(x,y,z,r_root,r_tip,teeth,thick,color):
    """Serrated circular buzzsaw blade lying in the X-Z plane (spinning around Y)."""
    path=[]
    for i in range(teeth):
        a0=i*tau/teeth
        a1=(i+.32)*tau/teeth
        a2=(i+.58)*tau/teeth
        path.append((x+r_root*cos(a0),z+r_root*sin(a0)))
        path.append((x+r_tip*cos(a1),z+r_tip*sin(a1)))
        path.append((x+(r_root+.35*(r_tip-r_root))*cos(a2),z+(r_root+.35*(r_tip-r_root))*sin(a2)))
    slab(path,y-thick*.5,y+thick*.5,color,b=.04,n=1,axis='Y',note='sawblade')

def angled_rod(p0,p1,r0,r1,color,n=12):
    """Tapered strut or prong between two arbitrary 3D points."""
    dx,dy,dz=p1[0]-p0[0],p1[1]-p0[1],p1[2]-p0[2]
    l=(dx*dx+dy*dy+dz*dz)**.5
    ux,uy,uz=dx/l,dy/l,dz/l
    # Pick perpendicular basis
    if abs(uz)<.9:ax,ay,az=0.,0.,1.
    else:ax,ay,az=1.,0.,0.
    bx,by,bz=uy*az-uz*ay,uz*ax-ux*az,ux*ay-uy*ax
    bl=(bx*bx+by*by+bz*bz)**.5
    bx,by,bz=bx/bl,by/bl,bz/bl
    cx,cy,cz=uy*bz-uz*by,uz*bx-ux*bz,ux*by-uy*bx
    pts=[]
    for p,r in ((p0,r0),(p1,r1)):
        for i in range(n):
            t=i*tau/n
            ct,st=cos(t),sin(t)
            pts.append((p[0]+r*(ct*bx+st*cx),p[1]+r*(ct*by+st*cy),p[2]+r*(ct*bz+st*cz)))
    fs=[]
    for i in range(n):
        j=(i+1)%n
        fs.append((i,j,n+j,n+i))
    fs.extend([tuple(range(n)),tuple(range(n,2*n))])
    shape(pts,fs,color,note='strut')

def pin(x,y,z,r=.35):
    for s in (-1,1):
        rod(x,s*y,z,.17,r,T,n=10,b=.033,axis='Y')
        rod(x,s*(y+.089),z,.07,r*.49,C,n=6,b=.018,axis='Y')

def stripe(x,y,z,length,h,paint=S):
    pair(x,y,z,length,.13,h,paint,.025,.055)
def rail(x,z,count,width=2.72):
    box(x,0,z,count*1.01,width,.51,C,.079,.18)
    for j in range(count):
        box(x+(j-count*.5+.5)*1.01,0,z+.37,.63,width+.39,.36,O,.068,.085)

def stem():
    # Shared pad seat. A narrow upper neck keeps clear of the bent thumb.
    slab(cut(0,-12.79,6.76,11.12,1.04),-3.03,3.03,C,.45,2,note='handle')
    for i in range(6):
        slab(cut(0,-17.5+i*.94,7.12,.82,.21),-3.43,3.43,O,.19,note='handle ribs')
    box(0,0,-18.24,7.15,6.76,.62,C,.12,.17)
    box(0,0,-12.03,7.28,6.65,.74,T,.14,.24)
    box(0,0,-10.03,7.58,6.5,3.47,O,.19,.58)
    pair(0,3.29,-10.03,5.46,.25,1.74,C,.075,.23)
    for i in range(4):
        pair(-1.46+i*.96,3.45,-10.03,.39,.16,1.08,E if i==0 else O,.032,.09,.31)
    # Folded trigger bow in the open space ahead of the fingers.
    box(8.32,0,-8.11,10.64,1.57,.91,C,.17,.33)
    box(13.1,0,-6.39,.94,1.56,3.68,O,.15,.25,-.11)
    box(6.98,0,-6.01,.78,1.12,2.13,T,.12,.19,.28)
    box(0,0,-6.94,9.28,5.88,3.06,O,.20,.67)
    pin(-1.14,2.96,-6.74,.46)

def stock(end,paint,solid=False):
    # Tapered shoulder hook and rubber butt sectors. Keep the rear short in view.
    box((end-1.7)*.5,0,-1.55,-end+2.1,4.42,2.89,O,.32,.65)
    rod((end-1.5)*.5,0,-3.64,-end+1.,1.24,C)
    slab([(end,-.16),(end+3.3,-.16),(-2,-1.02),(-2,-3.12),
          (end+3.19,-4.02),(end+2.46,-7.75),(end,-7.75)],-2.63,2.63,paint,.23,2)
    if solid:box(end+4.6,0,-4.25,6.81,4.59,3.36,O,.17,.52,.21)
    else:box(end+4.66,0,-5.16,6.53,1.83,1.45,O,.13,.38,.41)
    box(end-.62,0,-4.,1.57,5.57,8.26,C,.23,.54)
    for j in range(6):
        box(end-1.42,0,-6.92+j*1.15,.33,4.74,.59,O,.07,.095)
    pair(end+1.47,2.64,-3.52,1.26,.22,4.36,C,.06,.14,.1)
    pin(end+1.42,2.74,-2.12,.43)
    box(end+3.25,0,-.165,6.12,5.41,.85,C,.18,.32)
    box(end+3.4,0,.165,5.05,4.69,.37,paint,.095,.145)

def sight(x,z,front=False):
    # Sleek low-profile tactical winged iron sights (replaces oversized keyring hoop).
    box(x,0,z+.42,2.1,2.2,.84,O,.08,.18)
    for s in (-1,1):
        slab([(x-.9,z+.7),(x+.9,z+.7),(x+.45,z+1.85),(x-.55,z+1.85)],s*1.05-.26,s*1.05+.26,C,.05)
    if front:
        box(x,0,z+1.25,.55,.32,1.15,T,.04,.08)
        box(x,0,z+1.82,.48,.28,.26,I,.03,.06)
    else:
        for s in (-1,1):
            box(x-.65,s*.72,z+1.35,.22,.28,.45,I,.03,.05)

def side_port(x,y,z,l):
    pair(x,y,z,l,.48,2.25,O,.105,.33)
    pair(x,y+.24,z,l-.62,.24,1.68,C,.055,.28)
    pair(x+1.32,y+.37,z,l-3.65,.12,1.29,T,.038,.14)
    pair(x+1.58,y+.43,z+.38,l-4.66,.098,.21,O,.018,.042)
    # Offset charging tab only on the side facing the viewer.
    box(x-2.85,-y-1.06,z,1.44,1.91,.87,T,.115,.20)
    box(x-2.63,-y-2.12,z,2.39,.94,1.16,C,.135,.21)
    for j in range(4):box(x-3.29+j*.46,-y-2.57,z,.19,.19,.71,O,.035,.046)
    for d in (-1,1):pin(x+d*l*.531,y-.08,z-1.91,.36)

def pulse():
    # Q3A Heavy Machinegun / Arena Carbine: sculpted angular gunmetal receiver,
    # cylindrical perforated barrel cooling shroud with tapered muzzle compensator,
    # curved dark magazine, and sleek low-profile tactical iron sights.
    stem()
    stock(-12.4,O,False)
    # Sculpted contoured upper/lower receiver (tapered nose, beveled cheeks)
    slab([(-4.7,.2),(-3.1,1.65),(21.6,1.65),(23.6,.3),(23.6,-4.3),
          (20.6,-6.5),(14.2,-6.5),(12.4,-5.3),(-3.7,-5.3),(-4.7,-4.0)],
         -3.1,3.1,O,.28,2,note='mg_receiver')
    # Chamfered upper spine cover
    slab([(-3.5,1.4),(21.0,1.4),(20.2,2.45),(-2.2,2.45)],-2.1,2.1,T,.18,2,note='mg_spine')
    pair(7.6,3.15,-3.6,22.0,.42,2.4,S,.11,.42)
    side_port(6.8,3.22,-.75,12.2)
    for j in range(4):
        stripe(2.2+j*.82,3.34,-4.2,.38,.36,I if j==0 else E)
    # Curved raked combat magazine with ribbed polymer grips
    box(17.7,0,-6.1,8.6,5.8,3.2,O,.16,.55,-.05)
    box(17.7,0,-7.5,9.0,6.1,.85,T,.12,.14,-.05)
    slab([(14.2,-7.3),(21.2,-7.3),(22.7,-15.0),(24.9,-21.2),
          (18.2,-23.0),(15.5,-15.8)],-2.4,2.4,C,.24,2,note='mg_mag')
    for j in range(3):
        pair(16.4+1.85*j,2.45,-12.0,.82,.22,6.8,O,.06,.18,.20)
        pair(18.2+1.85*j,2.45,-18.0,.86,.22,4.8,O,.06,.18,.34)
    box(21.6,0,-22.0,7.9,5.4,1.1,T,.14,.25,.28)
    # Round cylindrical perforated Q3A barrel shroud + stepped lathe barrel + compensator
    lathe([(22.5,2.95),(23.6,3.35),(37.2,3.15),(38.6,2.55)],S,0,0,-1.54,20,note='mg_shroud')
    for j in range(6):
        x=24.6+j*2.15
        rod(x,0,-1.54,.92,3.42,O,inner=2.85,n=16,b=.08)
    # Tapered gas tube above shroud + lower angled handguard grip
    rod(30.4,0,1.25,15.8,.82,C,n=12)
    box(30.2,0,-4.3,14.8,3.9,1.8,C,.2,.42)
    # Stepped heavy steel barrel & sculpted ported muzzle brake (lathe)
    lathe([(37.5,1.85),(39.2,2.1),(44.6,1.65),(45.2,2.25),(48.8,2.25),(49.4,1.95),
           (49.4,1.15),(48.4,1.05),(38.0,1.05)],O,0,0,-1.54,20,closed_loop=True,note='mg_barrel')
    rod(48.9,0,-1.54,.95,2.42,T,inner=1.32,n=20,b=.08)
    for j in range(3):
        pair(45.8+j*1.05,2.15,-1.54,.58,.24,1.25,C,.04,.12)
    # Compact low-profile top rail & sleek winged tactical iron sights
    rail(8.8,2.48,20,2.3)
    sight(1.0,2.52,False)
    sight(37.6,1.72,True)

def optic(x,z,length,r,paint):
    # Tapered lathe precision scope with flared objective & ocular bells
    for d in (-1,1):
        box(x+d*length*.22,0,z-r-1.15,3.1,3.5,3.2,O,.16,.34)
        rod(x+d*length*.22,0,z,1.55,r*.88,T,0,20)
        pin(x+d*length*.22,1.82,z-r-1.5,.38)
    lathe([(-length*.56,r*1.02),(-length*.48,r*1.05),(-length*.34,r*.76),
           (length*.30,r*.76),(length*.46,r*1.12),(length*.56,r*1.10),
           (length*.56,r*.84),(length*.42,r*.66),(-length*.42,r*.66),(-length*.56,r*.80)],
          O,x,0,z,24,closed_loop=True,note='scope_tube')
    for d in (-1,1):
        rod(x+d*length*.36,0,z,.65,r*1.02,paint,inner=r*.74,n=20,b=.07)
        rod(x+d*length*.49,0,z,.52,r*.86,I,n=18,b=.02)
    rod(x,0,z+r*.84,1.65,r*.62,C,axis='Z')
    rod(x,0,z+r*1.10,.42,r*.71,T,axis='Z')
    rod(x,0,z,r*2.32,r*.54,C,axis='Y')
    pin(x,r*1.18,z,r*.34)

def vortex():
    # Q3A Heavy Shoulder Rocket Launcher: massive sculpted cylindrical tube with
    # flared rear exhaust cone, stepped blast collar, 4 cooling fins, twin side reload pods,
    # top rangefinder hood, and a red-tipped conical warhead peeking inside the bore!
    stem()
    box(5.0,0,-5.3,20.4,6.4,3.5,C,.32,.8)
    pair(6.2,3.2,-5.4,13.6,.44,2.1,T,.12,.35)
    # Main lathe-sculpted rocket tube with flared exhaust bell & beveled wide muzzle
    lathe([(-12.2,7.8),(-10.4,7.6),(-8.4,6.1),(24.5,6.1),(26.2,8.4),(27.6,8.4),
           (28.8,6.5),(37.2,6.5),(39.6,7.3),(40.0,6.7),(40.0,5.0),(37.8,4.9),
           (-9.0,4.9),(-12.2,6.3)],O,0,0,1.25,28,closed_loop=True,note='rl_tube')
    # Armored crimson-steel main jacket & heavy reinforcement bands
    rod(9.2,0,1.25,29.5,6.45,S,inner=5.8,n=24,b=.16)
    for x,col in ((-9.2,T),(2.8,C),(15.5,T),(26.8,S),(36.2,T),(39.0,C)):
        rod(x,0,1.25,1.45,6.88 if x!=26.8 else 9.0,col,inner=5.8 if x!=26.8 else 6.4,n=24,b=.12)
    # Rear exhaust grille plug
    rod(-9.2,0,1.25,.8,5.1,C,n=20)
    for j in range(-2,3):
        box(-9.8,0,1.25+j*1.6,.5,8.8,.55,T,.08,.12)
    # Iconic conical rocket warhead nose peeking visibly inside the hollow muzzle!
    rod(10.0,0,1.25,39.0,2.1,C,n=12)
    lathe([(27.5,2.6),(31.8,3.6),(35.2,3.2),(37.8,1.9),(39.2,.65),(39.6,.18)],S,0,0,1.25,20,note='rl_warhead')
    rod(33.2,0,1.25,1.2,3.72,E,n=20,b=.08)
    rod(35.8,0,1.25,.75,3.05,I,n=20,b=.06)
    # Twin side cylindrical rocket reload pods + angled cooling fins
    for s in (-1,1):
        y=s*6.85
        lathe([(1.5,1.9),(3.0,2.55),(32.5,2.55),(35.4,1.95)],O,0,y,.35,16,note='rl_pod')
        for x in (6.5,18.5,29.8):
            rod(x,y,.35,1.35,2.82,T if x==18.5 else S,n=16,b=.09)
        rod(35.6,y,.35,1.2,2.2,C,inner=1.4,n=16,b=.06)
    # Four radial blast-shield struts
    for ang in (pi/4,3*pi/4,5*pi/4,7*pi/4):
        angled_rod((22.5,5.5*cos(ang),1.25+5.5*sin(ang)),(26.8,8.5*cos(ang),1.25+8.5*sin(ang)),.65,.85,T,10)
    # Top rangefinder optic hood & vertical forward grip
    box(7.8,0,7.7,15.8,3.6,1.45,O,.18,.4)
    optic(7.4,9.8,11.8,1.75,S)
    box(14.0,0,-10.2,3.8,4.6,9.4,C,.32,.58,.12)
    for i in range(4):
        box(13.6+.16*i,0,-13.2+1.35*i,4.3,5.0,.72,O,.08,.15)

def prism():
    # Q3A Iconic Twin-Rail Helical Railgun: long razor-sleek split electromagnetic rails
    # framing an open glowing plasma channel, wrapped with a 3D helical accelerator coil
    # and topped by a tapered precision rail-scope!
    stem()
    stock(-12.4,T)
    slab([(-5.4,1.5),(2.8,2.45),(16.2,2.45),(22.8,.4),(23.8,-3.4),
          (19.2,-6.6),(12.5,-6.6),(10.8,-5.4),(-4.2,-5.4)],-3.5,3.5,O,.28,2,note='rail_rec')
    pair(7.6,3.55,-1.4,21.4,.52,4.4,S,.15,.62,-.04)
    pair(7.6,3.86,-1.4,18.2,.32,2.6,C,.08,.48,-.04)
    for j in range(5):
        pair(2.0+2.8*j,4.08,-1.3-.08*j,1.45,.38,2.1,E if j==0 else T,.1,.26,-.28)
    rail(7.2,2.55,14)
    optic(6.2,6.65,19.2,2.35,S)
    # Angled plasma cell magazine beneath breech
    box(17.8,0,-7.9,6.0,6.2,5.2,C,.22,.65,-.2)
    box(17.3,0,-10.0,6.6,6.6,1.2,S,.14,.28,-.2)
    box(25.2,0,-4.2,13.6,5.2,2.5,O,.24,.6)
    # Glowing central plasma core cylinder running down the acceleration channel
    rod(38.0,0,-.12,34.0,1.25,I,n=16,b=.08)
    # True 3D helical induction coil wrapping the glowing core!
    helix(23.5,52.0,0,-.12,2.15,.36,5.5,T,steps=64,n_seg=8)
    # Split twin tapered electromagnetic rails framing the open glowing channel
    for d in (-1,1):
        y=3.25*d
        slab([(20.5,1.8),(58.5,1.35),(62.9,.35),(62.9,-.65),(58.5,-1.65),(20.5,-2.1)],
             y-1.25,y+1.25,O,.22,2,note='rail_arm')
        box(41.0,y+d*1.28,-.12,35.5,.38,1.4,C,.08,.24)
        box(41.2,y-d*1.24,-.12,36.2,.28,.72,I,.04,.12)
        for j in range(7):
            box(25.0+j*5.0,y+d*1.48,-.12,2.6,.22,.58,S if j%2 else T,.04,.09)
        for cx in (22.5,35.5,54.5):
            box(cx,y,-.12,1.8,3.6,4.8,S,.14,.32)
        box(60.6,y,-.12,4.2,3.4,4.2,E,.16,.55)
    # Lower structural cross-bridges tying both rails rigidly to the receiver
    for cx in (22.5,35.5,54.5):
        box(cx,0,-2.6,1.9,8.4,1.65,T,.16,.3)

def tide():
    # Q3A Double-Barrel Combat Shotgun: wide twin side-by-side tapered steel barrels,
    # ventilated bridge rib, sculpted warm-walnut ribbed pump fore-end & side shell saddle!
    stem()
    stock(-12.2,S,True)
    # Contoured shotgun breech receiver
    slab([(-4.6,1.1),(-2.2,2.2),(15.4,2.2),(16.4,.6),(16.4,-5.4),
          (13.8,-6.0),(-4.6,-5.8)],-3.25,3.25,O,.3,2,note='sg_rec')
    side_port(5.4,3.3,-1.2,10.2)
    pair(4.2,3.28,-4.3,15.0,.28,.74,T,.07,.22)
    # Side 4-shell shotgun saddle (crimson casings + brass rims visible in 1P!)
    for j in range(4):
        x=-3.2+1.65*j
        rod(x,-3.65,-1.8,4.6,.82,S,n=14,axis='Z')
        rod(x,-3.65,.3,.68,.88,T,n=14,axis='Z')
        rod(x,-3.65,.68,.25,.56,E,n=12,axis='Z')
    box(-0.75,-3.95,-2.45,7.4,1.55,1.3,C,.14,.2)
    # Wide twin side-by-side heavy tapered shotgun barrels (lathe + twin hollow chokes)
    for y in (-2.26,2.26):
        lathe([(14.0,2.35),(20.0,2.28),(43.8,2.15),(44.6,2.42),(46.8,2.42),(46.9,2.15),
               (46.9,1.62),(44.2,1.58),(14.2,1.58)],O,0,y,.25,20,closed_loop=True,note='sg_barrel')
        rod(24.0,y,.25,22.0,1.62,C,n=16)
        rod(45.7,y,.25,2.2,2.48,T,inner=1.78,n=20,b=.12)
        for x in (16.5,33.2,42.5):
            rod(x,y,.25,1.05,2.42,C,inner=1.95,n=20,b=.08)
    # Ventilated top shotgun rib & crisp glowing bead front sight (no giant hoop!)
    box(30.2,0,2.38,31.4,2.4,.68,C,.1,.16)
    for j in range(11):
        box(16.6+j*2.6,0,2.78,1.55,2.1,.34,O,.05,.09)
    box(44.6,0,3.25,1.6,1.05,1.25,O,.12,.18)
    rod(44.2,0,4.02,.85,.34,I,n=12)
    sight(2.8,2.05,False)
    # Lower tubular shell magazine + sculpted curved walnut/polymer ribbed pump fore-end
    rod(27.0,0,-3.75,28.5,1.88,C,n=18)
    rod(41.2,0,-3.75,1.65,2.04,T,n=18)
    lathe([(16.2,3.4),(17.6,4.0),(31.8,4.0),(33.2,3.3)],S,0,0,-4.45,20,note='sg_pump')
    for i in range(9):
        rod(18.0+i*1.65,0,-4.45,.72,4.18,O,inner=3.65,n=20,b=.08)
    box(42.2,0,-2.2,1.25,5.2,4.8,O,.14,.28)

models={
    'Pulse':(pulse,[.24,.27,.24],[.12,.92,.68],[49.41,0,-1.54],[37.6,0,3.55]),
    'Tide':(tide,[.38,.17,.07],[1,.55,.12],[46.93,0,.25],[44.2,0,4.02]),
    'Vortex':(vortex,[.54,.11,.06],[1,.36,.06],[40.0,0,1.25],[7.4,0,9.8]),
    'Prism':(prism,[.18,.26,.42],[.14,.98,.66],[62.95,0,-.12],[6.2,0,6.65]),
}

def flux():
    # Q3A Iconic Buzzsaw Gauntlet: contoured cyber-armored forearm/knuckle housing
    # driving an exposed 18-tooth circular serrated buzzsaw blade with glowing hub!
    stem()
    # Sleek tapered armored gauntlet forearm/hand cowling
    slab([(-4.4,1.2),(14.5,1.8),(17.2,-1.2),(15.2,-5.8),(-4.4,-5.4)],-3.6,3.6,O,.34,2,note='gauntlet_shell')
    box(3.8,0,1.45,14.2,6.4,1.75,S,.26,.68)
    pair(3.6,3.8,-1.6,14.8,.65,3.2,T,.16,.55)
    for j in range(4):
        box(-4.35,(j-1.5)*1.1,1.35,.42,.65,.55,I if j<3 else E,.04,.08)
    # Armored outer knuckle cages flanking the glove cleanly (zero overlap!)
    for s in (-1,1):
        y=s*7.65
        slab([(-1.0,-2.0),(12.5,-4.4),(13.5,-8.6),(2.2,-7.8),(-1.5,-5.2)],y-1.05,y+1.05,O,.24,2,note='gauntlet_cheek')
        box(6.2,y+s*1.02,-5.4,10.2,.52,2.8,S,.14,.55,-.24)
        # Forward twin titanium fork arms holding the circular saw axle
        angled_rod((11.5,s*6.8,-5.8),(18.6,s*2.1,-5.2),1.55,1.15,T,12)
        angled_rod((11.5,s*6.8,-8.8),(18.6,s*2.1,-5.2),1.25,.95,O,12)
        rod(12.0,s*6.4,-6.3,4.2,2.1,C,axis='Y')
        rod(12.0,s*8.6,-6.3,.9,1.65,T,n=12,axis='Y')
        rod(12.0,s*9.1,-6.3,.32,1.0,I,inner=.52,n=12,axis='Y')
    # Central motor drive housing & heavy axle hub
    box(13.2,0,-5.4,5.4,12.2,6.8,C,.32,.95)
    box(13.8,0,-2.2,6.2,9.2,2.6,S,.24,.6)
    rod(18.6,0,-5.2,4.8,2.15,T,n=18,axis='Y')
    rod(18.6,0,-5.2,5.3,1.35,I,inner=.65,n=16,axis='Y')
    # Iconic 18-tooth serrated titanium buzzsaw blade extending forward!
    sawblade(18.6,0,-5.2,6.4,8.65,18,.68,T)
    rod(18.6,0,-5.2,.82,6.45,O,inner=4.4,n=24,axis='Y')
    rod(18.6,0,-5.2,.92,4.35,I,inner=2.2,n=24,axis='Y')
    # Upper splash guard curved smoothly behind the blade
    slab([(11.8,1.9),(17.8,3.6),(22.6,2.1),(21.6,.8),(16.8,1.9),(12.4,.6)],-1.45,1.45,S,.18,2,note='saw_guard')

def arc():
    # Q3A Iconic 3-Prong Tesla Lightning Gun: glowing cyan plasma capacitor cylinder
    # wrapped by a 3D copper helical coil, ceramic insulator discs & 3 converging Tesla prongs!
    stem()
    stock(-12.0,O)
    slab([(-4.8,1.5),(17.6,2.2),(19.8,.2),(19.8,-4.8),(17.0,-5.6),(-4.8,-5.4)],
         -3.4,3.4,O,.34,2,note='lg_rec')
    box(8.0,0,2.35,21.5,5.6,1.3,T,.18,.4)
    side_port(5.5,3.45,-.8,11.2)
    rail(6.5,3.05,14)
    sight(1.8,3.2,False)
    # High-voltage underside battery pack
    box(16.2,0,-7.6,5.9,6.0,6.6,C,.22,.6)
    for j in range(3):
        box(16.2,0,-7.4-j*1.2,6.4,6.5,.58,S,.08,.14)
    # Glowing central plasma core cylinder + white ceramic insulator rings + copper helix!
    rod(26.5,0,-.1,17.8,2.95,I,n=20,b=.12)
    helix(19.2,34.2,0,-.1,3.75,.42,4.5,S,steps=56,n_seg=8)
    for j in range(6):
        rod(19.6+2.85*j,0,-.1,.85,4.85,E if j%2 else T,inner=3.05,n=20,b=.1)
    # Heavy emitter collar housing
    lathe([(33.8,4.6),(35.4,5.8),(37.6,5.8),(39.2,4.2)],O,0,0,-.1,18,note='lg_collar')
    rod(36.5,0,-.1,1.4,6.1,S,inner=5.0,n=18,b=.1)
    rod(39.4,0,-.1,1.6,2.6,I,n=16,b=.08)
    # Three iconic converging Tesla emitter prongs (left, right, bottom) forming an open arc cage!
    for py,pz in ((4.8,1.2),(-4.8,1.2),(0.0,-5.0)):
        angled_rod((36.5,py,pz),(50.5,py*.68,pz*.68),1.35,.92,O,12)
        angled_rod((50.5,py*.68,pz*.68),(55.2,py*.28,pz*.28),.92,.58,T,12)
        rod(44.0,py*.82,pz*.82,1.1,1.45,S,n=12,b=.08)
        rod(55.3,py*.26,pz*.26,.95,.62,I,n=12,b=.06)
    # Lower structural under-barrel rail
    box(27.5,0,-5.3,15.8,4.6,2.2,C,.22,.6)
    sight(36.5,5.6,True)

def eclipse():
    # Q3A Iconic BFG10K Plasma Cannon: massive sculpted dual-cheek heavy cannon,
    # flared turbine energy muzzle (lathe), visible glowing green plasma core behind
    # curved radiator ribs & twin pressurized side plasma conduits!
    stem()
    box(5.8,0,-5.5,21.4,7.2,3.8,O,.3,.9)
    # Main cylindrical containment chamber (lathe)
    lathe([(-10.8,5.8),(-9.2,7.4),(16.0,7.8),(18.8,6.6)],O,0,0,1.32,24,note='bfg_body')
    rod(-10.2,0,1.32,1.6,6.8,T,inner=5.2,n=20,b=.12)
    rod(-10.5,0,1.32,1.1,4.2,I,inner=2.4,n=20,b=.08)
    for j in range(3):
        box(-10.65,0,.45+j*.88,.48,3.2,.38,E if j==2 else S,.06,.1)
    # Twin sculpted armored side cheeks + glowing vents
    for d in (-1,1):
        slab([(-4.5,-3.2),(18.5,-4.0),(21.0,2.5),(17.5,6.8),(-3.5,6.2)],
             d*7.6-1.5,d*7.6+1.5,S,.36,2,note='bfg_cheek')
        for j in range(5):
            box(.5+j*3.4,d*9.15,1.4,1.65,.42,4.4,I if j==4 else T,.1,.26,-.35)
    # Top armored cooling spine + emitter rail
    box(5.0,0,8.2,17.2,8.6,2.6,O,.34,.75)
    box(5.0,0,9.6,13.8,6.2,.9,T,.16,.3)
    rail(3.8,10.1,9)
    # Visible glowing plasma containment core caged inside curved accelerator rings!
    rod(28.5,0,1.32,21.5,4.85,I,n=24,b=.2)
    for i in range(4):
        x=21.2+i*4.4
        rod(x,0,1.32,1.45,7.9,O,inner=5.4,n=20,b=.14)
        rod(x+.9,0,1.32,.65,7.1,T,inner=5.5,n=20,b=.09)
    # Twin pressurized side plasma conduits bridging cheeks to turbine muzzle
    for d in (-1,1):
        rod(29.2,d*6.9,4.2,22.0,1.65,T,n=16,b=.1)
        rod(29.2,d*6.9,-1.6,22.0,1.65,C,n=16,b=.1)
    # Dramatic flared BFG10K turbine muzzle bell (lathe hollow bore!)
    lathe([(36.8,6.2),(38.6,8.4),(43.2,9.2),(45.2,8.4),(45.4,7.4),
           (45.4,5.6),(43.0,5.2),(37.2,5.0)],O,0,0,1.32,24,closed_loop=True,note='bfg_muzzle')
    rod(42.2,0,1.32,2.8,9.45,S,inner=8.2,n=20,b=.18)
    rod(44.2,0,1.32,1.3,8.6,T,inner=6.8,n=20,b=.12)
    rod(41.2,0,1.32,1.2,5.8,I,inner=4.2,n=20,b=.1)
    # Heavy underside capacitor chin
    box(22.0,0,-7.6,19.8,7.6,4.4,C,.24,.6)
    for i in range(5):
        box(14.8+i*3.5,0,-9.0,1.9,8.2,2.6,T,.22,.4)
    sight(39.8,9.4,True)

last={
    'Flux':(flux,[.24,.28,.32],[.12,1.0,.52],[27.2,0,-5.2],[14.86,0,2.5]),
    'Arc':(arc,[.58,.28,.10],[.05,.90,1.0],[55.59,0,-.10],[36.5,0,7.2]),
    'Eclipse':(eclipse,[.18,.36,.16],[.24,1.0,.26],[45.44,0,1.32],[39.8,0,11.0]),
}

# The conversion armories reuse the common grip and small fittings. Each
# shell changes the outline, color blocking and profile of the top furniture.
def chassis(end,coat=S,solid=False):
    stem()
    if end:stock(end,coat,solid)
    slab([(-4.73,.78),(-3.44,2.04),(17.85,2.04),(20.48,.88),(20.48,-4.29),
          (17.85,-6.05),(11.14,-6.05),(8.04,-5.19),(-4.73,-5.19)],-3.22,3.22,O,.28,2)
    pair(6.51,3.16,-3.64,20.61,.46,2.66,coat,.107,.35)
    side_port(6.52,3.22,-.39,11.57)
    rail(7.64,2.19,19)
    for j in range(4):stripe(-1.19+j*1.07,3.42,-3.49,.71,.62,I if j==1 else C)

def mag(x,w,l,slant=.0,coat=C):
    box(x,0,-6.32,w+.97,6.18,3.3,O,.23,.47)
    box(x,0,-7.71,w+1.21,6.38,.83,T,.14,.23)
    at=x+l*.48*sin(slant)
    box(at,0,-7.19-l*.5,w,5.,l+.16,coat,.23,.57,slant)
    box(at+l*.5*sin(slant),0,-7.03-l,w+.43,5.42,1.12,S,.14,.29,slant)
    for j in (-1,0,1):
        pair(at+w*.23*j,2.54,-7.41-l*.5,w*.123,.25,l*.65,O,.058,.17,slant)

def shroud(start,end,r=2.,paint=S,axis=-1.18):
    rod((start+end)*.5,0,axis,end-start,r,O,n=20)
    l=end-start
    for i in range(3):
        rod(start+l*(.18+i*.31),0,axis,l*.094,r+.23,paint if i==1 else C,r*.9,16)
    rod(end+.93,0,axis,4.14,r+.54,C,r*.59,20,.15)
    rod(end+2.87,0,axis,.62,r+.74,T,r*.7,20,.09)

def ribs(start,end,coat=S):
    l=end-start
    x=(start+end)*.5
    box(x,0,-1.22,l,6.39,6.61,coat,.38,.92)
    box(x,0,-4.18,l*.94,5.78,1.6,C,.18,.44)
    pair(x,3.18,-.81,l*.88,.29,2.97,C,.079,.44)
    count=max(4,int(l/2.03))
    for j in range(count):
        k=x+(j-.5*(count-1))*l*.846/count
        pair(k,3.32,-.87,.96,.25,2.01,O,.058,.29,.32)
        box(k,0,-4.93,.92,5.9,.64,O,.093,.16)
    rail(x,2.28,max(4,int(l*.82)))

def field_glass(x,z):
    box(x,0,z-1.68,5.97,5.37,1.64,O,.18,.41)
    rod(x,0,z,4.62,2.54,C,1.91,12,.11)
    rod(x-2.32,0,z,.48,2.71,S,2.08,12)
    rod(x+2.19,0,z,.52,2.72,T,1.96,12)
    box(x,0,z-.97,.61,.46,2.04,O,.086,.13)
    box(x,0,z+.05,.42,.32,.43,I,.042,.099)
    pin(x,2.69,z-1.78)

def medcross(x,y,z):
    pair(x,y,z,4.55,.47,4.71,E,.13,.61)
    pair(x,y+.26,z,2.97,.19,1.04,S,.052,.129)
    pair(x,y+.32,z,.97,.22,3.21,S,.047,.124)

def swift():
    chassis(-11.76,S)
    mag(15.25,5.42,9.12,.11)
    ribs(18.92,29.77)
    shroud(27.36,41.52,1.44)
    field_glass(6.92,4.88)
    sight(29.17,2.02,True)
    pair(23.61,3.49,.06,8.14,.48,.79,T,.073,.19,-.09)
    box(21.91,0,-6.01,5.94,3.69,3.12,O,.23,.56,-.36)

def bastion():
    chassis(-12.85,T,True)
    mag(16.42,8.01,10.19,-.075,O)
    ribs(19.77,40.26,O)
    optic(6.84,6.02,14.15,2.41,T)
    shroud(37.42,53.4,2.47)
    pair(28.42,3.49,-1.42,17.19,1.02,4.92,S,.25,.94,.038)
    for j in range(6):pair(22.74+2.31*j,4.07,-1.23,.94,.27,3.23,C,.081,.23,.23)
    rod(29.08,0,-5.58,17.29,1.73,T,n=12)
    for k in range(6):rod(22.73+k*2.45,0,-5.58,1.61,2.38,C,n=12)
    box(39.83,0,2.95,2.32,3.24,3.27,T,.19,.32)

def mender():
    chassis(-10.45,E)
    ribs(19.17,34.44,E)
    shroud(32.86,39.8,2.18,E)
    sight(3.21,2.45)
    sight(31.77,2.45,True)
    # Paired vertical medical reservoirs and large ceramic insignia.
    for y in (-2.15,2.15):
        rod(16.47,y,-10.13,12.48,2.07,T,n=16,axis='Z')
        rod(16.47,y,-11.57,7.45,2.21,S,n=16,axis='Z')
        rod(16.47,y,-16.26,1.92,2.39,C,n=16,axis='Z')
        for z in (-8.73,-13.92):rod(16.47,y,z,.62,2.43,E,n=16,axis='Z')
    box(15.71,0,-5.11,7.49,8.63,3.77,E,.24,.74)
    medcross(16.34,4.31,-3.65)
    pair(27.64,3.41,-.86,9.89,.61,3.48,E,.14,.51)
    for j in range(4):stripe(25.14+j*1.81,3.71,-.91,.94,2.14,I if j<2 else C)

def anchor():
    chassis(-12.33,O,True)
    rod(17.51,0,-9.64,10.31,5.97,C,n=20,axis='Y')
    for s in (-1,1):
        rod(17.51,5.09*s,-9.64,.93,6.33,S,n=16,axis='Y')
        rod(17.51,5.56*s,-9.64,.69,4.82,O,n=16,axis='Y')
        rod(17.51,6.01*s,-9.64,.62,3.73,T,2.66,16,.108,'Y')
    shroud(18.29,42.18,3.19)
    # Two flared side shields frame a clear central sight.
    for s in (-1,1):
        slab([(s*3.09,-6.82),(s*7.62,-7.48),(s*10.16,-2.14),(s*9.64,6.24),(s*4.29,8.37),(s*2.76,2.74)],
             21.44,24.56,S,.27,2,'X')
        slab([(s*4.72,-5.75),(s*7.18,-5.98),(s*8.99,-1.65),(s*8.51,5.38),(s*5.39,6.92),(s*4.21,2.54)],
             21.17,21.84,O,.13,1,'X')
        for z in (-1.52,.03,1.58):
            box(21.12,s*6.56,z,.29,2.91,.66,I if z>1 else S,.059,.12)
    field_glass(6.55,4.63)
    box(31.09,0,-5.33,13.19,6.,3.67,C,.27,.93)
    for j in range(6):box(26.1+j*1.92,0,-6.91,.96,6.56,1.56,S,.143,.26,-.119)

def kite():
    chassis(-9.68,T)
    mag(14.71,4.16,12.92,-.23)
    shroud(18.22,31.91,1.39)
    box(23.61,0,-1.38,10.41,5.82,5.21,T,.31,.61)
    pair(23.59,2.94,-.39,8.62,.42,2.61,S,.132,.49)
    for j in range(4):pair(20.79+j*1.85,3.16,-.31,1.01,.19,1.57,C,.048,.19,-.39)
    box(24.55,0,-6.56,4.83,3.87,8.26,C,.22,.57,.39)
    for j in range(3):box(23.47+j*.58,0,-9.19+j*1.44,5.37,4.12,.61,S,.11,.21,.39)
    box(9.11,0,4.91,14.76,2.83,1.69,O,.22,.41)
    for x in (3.32,14.76):box(x,0,3.16,2.13,2.64,3.46,C,.19,.43,.17)
    sight(23.82,1.09,True)

def weaver():
    chassis(-11.36,S)
    ribs(19.12,31.59)
    shroud(29.82,38.81,1.91)
    # Exposed horizontal energy cassette with two pairs of ceramic end caps.
    box(19.45,0,-6.53,14.63,7.29,4.32,T,.31,.67)
    for s in (-1,1):
        rod(20.31,3.28*s,-8.4,15.55,2.36,O)
        for x in (13.86,26.86):rod(x,3.28*s,-8.4,1.19,2.74,E)
        for j in range(5):rod(16.05+j*2.12,3.28*s,-8.4,1.22,2.76,S if j%2 else T)
    box(13.79,0,4.01,8.66,6.61,3.21,O,.17,.42)
    pair(13.62,3.34,4.42,6.16,.26,1.44,S,.071,.17)
    box(9.53,0,4.46,.44,5.72,1.88,C,.08,.13)
    for j in range(6):box(9.23,j*.82-2.05,4.37,.25,.48,1.04,I if j<4 else T,.039,.094)
    sight(31.34,2.22,True)

relay={
    'Swift':(swift,[.22,.30,.24],[.16,.92,.58],[44.7,0,-1.18],[29.17,0,4.71]),
    'Bastion':(bastion,[.42,.26,.11],[1,.55,.12],[56.58,0,-1.18],[6.84,0,6.02]),
    'Mender':(mender,[.58,.12,.10],[.14,1,.52],[42.98,0,-1.18],[31.77,0,5.5]),
    'Anchor':(anchor,[.48,.22,.08],[1,.48,.10],[45.36,0,-1.18],[6.55,0,4.63]),
    'Kite':(kite,[.24,.30,.36],[.24,.82,1],[35.09,0,-1.18],[23.82,0,3.78]),
    'Weaver':(weaver,[.46,.28,.12],[.22,.85,1],[41.99,0,-1.18],[31.34,0,4.91]),
}

def skip():
    chassis(0,S)
    mag(15.34,4.83,14.51,.19)
    # Short receiver, folded skeletal butt rails and over-bore can.
    for z in (-.03,-3.18):rod(-6.28,0,z,10.71,.86,T)
    box(-11.48,0,-2.61,1.83,3.89,7.96,C,.24,.43)
    shroud(18.64,29.95,2.16)
    for j in range(4):
        rod(21.48+j*1.88,0,-1.18,1.06,2.56,O,2.04)
    box(21.19,0,-4.04,5.12,4.41,3.19,O,.18,.48)
    sight(2.76,2.71)
    sight(19.38,1.62,True)

def reach():
    chassis(-13.04,O,True)
    mag(16.53,7.12,6.89,.021)
    ribs(19.52,38.49,S)
    optic(6.42,6.68,21.03,2.76,C)
    shroud(36.41,57.32,1.28,T)
    for x in (40.34,42.01,43.68,45.35):rod(x,0,-1.18,.98,1.94,C)
    box(27.47,0,-5.87,13.81,4.74,2.54,C,.22,.64)
    pair(28.47,2.41,-5.85,9.18,.23,1.44,T,.09,.24)
    pin(32.58,2.58,-5.86,.33)
    for j in range(5):stripe(25.72+j*1.31,2.56,-5.88,.61,.91,O)

def fold():
    chassis(-10.53,S)
    # Over-under profile with a sculpted reddish pump and ribbed fore-end.
    for z in (-3.31,.89):
        rod(29.16,0,z,22.77,2.17,O,1.48,20,.16)
        rod(23.34,0,z,12.12,1.68,C)
        rod(39.91,0,z,2.36,2.36,T,1.64,20,.12)
        for x in (29.44,35.21):rod(x,0,z,1.22,2.36,C,1.89,20,.08)
    box(25.67,0,-4.81,13.63,6.41,4.39,S,.39,.84)
    for j in range(7):
        pair(20.86+j*1.58,3.21,-4.81,.87,.28,3.18,C,.093,.21,.18)
    box(29.24,0,2.95,21.16,2.17,.74,C,.14,.19)
    sight(3.06,2.31)
    box(38.13,0,4.03,1.62,.98,1.94,O,.19,.24)
    rod(37.41,0,4.73,.94,.27,I,n=10)
    pin(16.24,3.27,-.71,1.31)

def chime():
    chassis(-9.7,S)
    mag(15.12,5.93,7.11,-.087,O)
    field_glass(4.72,4.72)
    shroud(17.09,36.55,1.71,C)
    box(25.51,0,-1.31,15.74,6.28,5.47,E,.38,.74)
    # Clear medical ID on twin horizontal cartridge sleeves.
    for s in (-1,1):
        rod(24.41,3.71*s,-3.1,15.82,2.41,C)
        rod(25.62,3.71*s,-3.1,10.64,2.63,S)
        rod(17.21,3.71*s,-3.1,1.37,2.57,T)
        rod(16.55,3.71*s,-3.1,.61,1.91,I,1.41)
    medcross(25.86,6.11,-3.12)
    box(22.21,0,1.75,8.21,4.02,1.87,S,.28,.36)

def knot():
    # Military-styled game knife. The same closed hand wraps the grip.
    # A clipped guard and broad contrasting bevel distinguish the edge at speed.
    slab(cut(0,-12.79,6.76,11.12,1.04),-3.03,3.03,C,.45,2)
    for i in range(7):
        box(0,0,-17.54+i*1.19,6.93,6.87,.84,O,.16,.23)
    box(0,0,-18.39,7.18,6.76,1.03,T,.13,.23)
    box(0,0,-7.35,8.01,7.29,3.61,S,.23,.57)
    box(0,0,-6.62,11.43,9.84,1.34,O,.17,.32)
    pin(-.64,4.91,-6.54,.51)
    # A long, forward-swept single blade and full-length groove.
    slab([(-3.31,-6.35),(-3.14,-2.72),(5.71,3.18),(15.93,7.66),(26.31,8.02),
          (24.21,5.34),(12.59,-1.56),(4.31,-6.37)],-.61,.61,T,.108,2)
    for lo,hi in ((.52,.78),(-.78,-.52)):
        slab([(-2.44,-4.29),(-1.78,-2.98),(6.17,2.44),(15.97,6.79),(23.39,7.29),
              (11.89,.43),(3.56,-4.31)],lo,hi,O,.06)
    pair(9.74,.79,2.83,11.82,.13,.54,S,.039,.14,.495)
    pair(4.26,.81,-.16,1.72,.13,.48,I,.034,.12,.55)
    pair(1.53,.81,-2.21,2.01,.131,.54,E,.044,.14,.54)
    # Wrist stop and lanyard loop.
    rod(5.54,0,-5.14,4.96,1.83,C,1.21,16,.13,'Y')
    rod(5.54,0,-5.14,5.21,1.48,T,1.17,16,.087,'Y')

def veil():
    spark()
    # Compact utility pistol with the flared beacon emitter and hooded rear finder.
    rod(24.11,0,-.44,6.17,2.78,O,1.26,16,.17)
    for j in range(3):
        rod(22.05+1.78*j,0,-.44,1.16,3.35,S if j!=1 else T,2.41,16,.12)
    rod(27.49,0,-.44,1.41,3.52,C,1.62,16)
    rod(28.21,0,-.44,.49,2.93,I,2.21,16)
    box(6.13,0,1.96,8.29,5.06,1.96,T,.23,.39)
    rod(5.24,0,4.07,4.29,2.38,S,1.79,8,.13)
    box(4.62,0,3.46,.56,.42,1.47,C,.061,.134)
    box(4.61,0,4.09,.48,.51,.44,I,.054,.13)

salts={
    'Skip':(skip,[.18,.20,.22],[.18,.95,.42],[33.13,0,-1.18],[19.38,0,4.31]),
    'Reach':(reach,[.22,.24,.22],[1,.22,.12],[60.5,0,-1.18],[6.42,0,6.68]),
    'Fold':(fold,[.30,.18,.10],[1,.48,.12],[41.09,0,-1.21],[37.41,0,4.73]),
    'Chime':(chime,[.18,.24,.20],[.14,1,.52],[39.73,0,-1.18],[4.72,0,4.72]),
    'Knot':(knot,[.24,.20,.16],[.88,.88,.92],[26.31,0,8.02],[15.93,0,7.66]),
    'Veil':(veil,[.20,.22,.24],[1,.62,.14],[28.455,0,-.44],[4.61,0,4.09]),
}

def lance():
    # Iconic Instagib Railgun: razor-sleek split twin accelerator rails, glowing plasma core,
    # 3D helical induction coil & tapered long-range sniper rail-scope.
    chassis(-11.85,T)
    mag(16.33,7.21,5.41,-.071)
    optic(6.11,6.71,16.5,2.55,S)
    rod(39.0,0,-1.15,38.0,1.25,I,n=16,b=.08)
    helix(22.0,55.0,0,-1.15,2.2,.36,6.0,T,steps=64,n_seg=8)
    for d in (-1,1):
        y=3.15*d
        slab([(19.5,1.6),(59.5,1.1),(65.0,.25),(65.0,-.85),(59.5,-1.8),(19.5,-2.4)],
             y-1.2,y+1.2,O,.22,2,note='lance_rail')
        box(41.5,y-d*1.15,-1.15,38.0,.28,.65,I,.04,.1)
        for cx in (22.5,35.5,48.5,58.5):
            box(cx,y,-1.15,1.6,3.4,4.6,S,.14,.28)
    for cx in (22.5,35.5,48.5,58.5):
        box(cx,0,-3.4,1.8,8.0,1.5,T,.14,.28)
    box(61.5,0,-1.15,3.4,7.4,3.8,E,.16,.45)

def rime():
    chassis(-11.91,E)
    field_glass(7.09,4.63)
    shroud(18.21,43.21,2.04,E)
    box(25.53,0,-1.26,15.84,7.09,5.93,E,.49,.99)
    # Insulated coolant bottles, a ringed emitter and raised pressure gauge.
    for s in (-1,1):
        y=s*3.68
        rod(22.78,y,-6.19,18.19,2.91,S,n=20)
        for x in (14.37,30.81):rod(x,y,-6.19,2.24,3.16,C,n=16)
        for x in (17.59,25.67):rod(x,y,-6.19,.79,3.13,T,n=16)
        rod(13.07,y,-6.19,1.03,2.11,E,n=16)
        rod(12.64,y,-6.19,.62,1.27,I,n=16)
        for k in range(5):
            box(21.74+k*2.18,s*3.52,.04,1.31,.41,2.15,C,.086,.27,.25)
    for k in range(4):rod(34.28+k*2.13,0,-1.18,1.07,3.73,S if k%2 else T,1.98,16,.162)
    rod(27.92,0,2.58,3.78,2.22,O,axis='Z')
    rod(27.92,0,4.44,.83,2.46,S,axis='Z')
    rod(27.92,0,4.87,.44,1.74,C,axis='Z')
    box(27.92,0,5.06,.57,2.38,.27,I,.052,.09)

def surge():
    chassis(-10.96,S)
    mag(15.37,5.61,10.29,.24,O)
    shroud(17.89,44.01,1.68)
    # Inverted wing plates over the guard accentuate movement.
    box(27.84,0,-1.61,17.24,6.21,5.51,O,.28,.84)
    for s in (-1,1):
        side=[(16.12,-1.64),(22.48,1.86),(39.42,3.96),(35.33,.24),(23.45,-3.54)]
        slab(side,min(2.85*s,4.52*s),max(2.85*s,4.52*s),S,.22,2)
        for j in range(6):
            box(22.14+j*2.13,s*4.47,-.44+.43*j,1.01,.44,2.11,C,.085,.19,-.64)
    rail(26.47,1.38,13)
    sight(3.44,2.44)
    sight(31.62,1.82,True)
    box(27.04,0,-5.41,13.14,4.67,3.49,C,.19,.61)
    for j in range(4):pair(23.24+2.45*j,2.34,-5.78,1.28,.41,1.61,T,.09,.29)

fixed={
    'Lance':(lance,[.124,.209,.518],[.29,.38,1],[65.12,0,-1.31],[6.11,0,6.71]),
    'Rime':(rime,[.076,.417,.691],[.1,.84,1],[46.39,0,-1.18],[7.09,0,4.63]),
    'Surge':(surge,[.224,.455,.057],[.45,1,.038],[47.19,0,-1.18],[31.62,0,4.51]),
}

def duet():
    stem()
    box(6.63,0,-4.13,20.88,10.19,3.74,C,.23,.68)
    box(3.19,0,-2.42,10.62,11.75,2.24,T,.31,.49)
    # Paired short slides over a single grip bridge.
    for d in (-1,1):
        y=3.48*d
        box(8.78,y,-.73,26.11,5.58,5.35,O,.36,.96)
        box(9.78,y,1.72,23.11,4.86,1.66,S,.23,.56)
        box(17.79,y,-3.66,9.29,4.77,2.96,S,.29,.61)
        rod(22.46,y,.12,3.81,1.89,C,1.11,16)
        rod(24.11,y,.12,1.17,2.17,T,1.27,16)
        rod(22.67,y,-3.33,1.73,.99,O,n=12)
        rod(23.53,y,-3.33,.51,.69,I,n=12)
        for j in range(6):box(-2.03+j*1.05,y+d*2.76,-.41,.49,.36,2.74,T,.081,.14,-.27)
        for j in range(4):box(12.48+j*1.88,y+d*2.72,-.54,1.15,.36,1.58,C,.084,.18)
        box(1.67,y,2.66,2.83,4.27,1.57,C,.17,.31)
        box(20.08,y,3.06,1.91,.94,1.44,O,.151,.29)
        rod(19.18,y,3.33,.38,.33,I,n=8)
        rod(-4.26,y,-.59,.66,1.96,C,n=12)
        rod(-4.63,y,-.59,.41,1.23,T,n=12)
        rod(-4.81,y,-.59,.21,.72,S,n=10)

def loop():
    # UT99 Ripper Razor-Disc Launcher: wide horizontal firing jaws with a visible
    # protruding serrated titanium razor disc ready to fire!
    chassis(-9.28,T)
    field_glass(6.58,4.61)
    # Vertical cylindrical razor-disc drum magazine underneath
    rod(23.8,0,-5.7,11.4,6.6,C,n=20,axis='Z')
    for j in range(5):
        rod(23.8,0,-10.2+1.85*j,1.15,7.1,S if j%2 else T,n=20,axis='Z')
    box(26.8,0,-.36,19.8,14.2,4.5,O,.36,1.0)
    for s in (-1,1):
        y=s*7.1
        box(28.8,y,-.41,19.0,2.1,5.4,S,.3,.8)
        for z in (-2.05,1.35):
            box(36.2,s*3.7,z,12.8,6.6,1.55,T,.22,.44)
            box(38.2,s*3.75,z,11.2,4.4,1.95,O,.2,.46)
    # Visible serrated horizontal titanium razor disc protruding from the firing slot!
    path=[]
    for i in range(16):
        a0=i*tau/16; a1=(i+.35)*tau/16; a2=(i+.65)*tau/16
        path.append((36.5+6.2*cos(a0),6.2*sin(a0)))
        path.append((36.5+7.9*cos(a1),7.9*sin(a1)))
        path.append((36.5+6.8*cos(a2),6.8*sin(a2)))
    slab(path,-.58,-.12,T,b=.03,n=1,axis='Z',note='ripper_disc')
    rod(36.5,0,-.35,.65,4.2,I,inner=2.1,n=20,axis='Z')
    rod(27.2,0,2.05,2.2,5.0,C,n=24,axis='Z')
    rod(27.2,0,3.05,.82,4.4,S,3.2,24,.09,'Z')

def vault():
    # UT99 Bio-Rifle: industrial hazard-steel launcher with twin glowing toxic-green
    # sludge canisters and a wide flared lathe dispersal nozzle!
    chassis(-10.66,S)
    lathe([(17.0,4.2),(20.0,5.2),(33.5,4.8),(37.0,5.8),(39.8,5.4),(39.8,3.9),
           (36.5,3.8),(17.5,3.8)],O,0,0,-.86,20,closed_loop=True,note='bio_barrel')
    rod(23.5,0,-.86,15.5,3.95,C,n=16)
    for x in (20.8,27.8,34.8,38.4):
        rod(x,0,-.86,1.45,5.85 if x>37 else 5.5,S if x<38 else T,inner=4.4,n=20,b=.14)
    # Glowing bio-sludge canisters mounted visibly along the left flank!
    for j in range(3):
        x=4.2+j*4.4
        rod(x,-4.2,.8,6.8,1.95,I,n=16,axis='Z')
        rod(x,-4.2,4.0,1.2,2.15,T,n=16,axis='Z')
        rod(x,-4.2,-2.2,1.2,2.15,O,n=16,axis='Z')
    box(8.5,-4.6,-.6,13.8,3.9,1.5,C,.18,.36)
    box(23.2,0,-6.5,13.4,7.2,4.5,C,.28,.6)
    box(26.8,0,-10.8,6.2,4.9,8.8,S,.36,.65,-.28)
    sight(34.8,4.4,True)

def chorus():
    # UT99 Pulse Gun / Tri-Barrel Plasma Minigun
    chassis(-12.03,S)
    mag(16.03,6.73,10.14,.18)
    ribs(19.1,32.84)
    for y,z in ((0,1.35),(-2.15,-2.25),(2.15,-2.25)):
        rod(38.4,y,z,16.2,1.62,O,inner=1.08,n=16)
        rod(36.5,y,z,8.5,1.15,C,n=12)
        rod(45.8,y,z,1.9,1.92,T,inner=1.22,n=16)
    rod(38.9,0,-.8,2.9,4.95,S,inner=3.4,n=16)
    box(8.6,0,5.9,16.0,3.3,2.6,O,.28,.34)
    for x in (2.5,14.8):box(x,0,3.9,2.8,3.1,4.6,T,.22,.46)
    pair(8.5,1.65,6.0,11.6,.38,1.65,C,.09,.18)
    for j in range(3):stripe(4.8+j*3.65,1.88,6.0,2.05,.88,I)
    sight(31.8,2.7,True)

def needle():
    # UT99 Long-Range Sniper Rifle with flared optic & fluted match barrel
    chassis(-12.59,T,True)
    mag(15.97,7.07,6.09)
    optic(8.12,7.31,24.77,3.15,S)
    rod(39.62,0,.43,47.09,1.38,T,n=20)
    box(27.03,0,-1.97,18.73,6.19,4.31,C,.27,.67)
    for k in range(7):
        rod(20.97+k*2.32,0,.43,1.27,2.59,O if k%2 else S,1.21,12)
        pair(20.97+k*2.32,3.16,-1.92,1.47,.31,2.18,S,.098,.29,-.29)
    for s in (-1,1):
        box(40.27,s*2.17,-1.81,15.91,1.43,1.87,S,.19,.46)
        box(46.26,s*1.73,-.49,2.01,1.97,3.97,O,.14,.32)
    rod(61.48,0,.43,11.92,2.37,C,1.23,20)
    for x in (56.18,58.74,65.18,67.21):rod(x,0,.43,1.13,2.68,S,2.07,20,.14)

def nexus():
    # UT99 ASMD Shock Rifle: glowing violet-blue shock core with 3D helical energy coil,
    # flared split energy cowls & low-profile optic!
    chassis(-10.73,T)
    field_glass(5.74,4.86)
    rod(33.5,0,-.7,30.0,1.75,I,n=18,b=.1)
    helix(21.0,44.0,0,-.7,2.65,.38,5.0,T,steps=56,n_seg=8)
    box(20.5,0,-4.8,13.6,7.0,6.2,O,.42,1.1)
    rod(24.3,0,-6.8,13.2,3.6,S,n=16)
    for x in (18.6,23.5,29.0):rod(x,0,-6.8,1.85,4.2,T,inner=2.95,n=16)
    for d in (-1,1):
        y=d*4.1
        slab([(16.5,2.6),(44.5,2.1),(49.8,.8),(49.8,-2.2),(44.5,-3.6),(16.5,-4.2)],
             y-1.6,y+1.6,O,.32,2,note='asmd_cowl')
        box(30.5,y+d*1.65,-.6,22.0,.45,2.8,S,.14,.55)
        box(30.5,y+d*1.92,-.6,17.5,.24,.65,I,.04,.12)
        for j in range(4):box(22.0+j*5.5,y,2.45,2.6,3.8,1.25,T,.18,.38)
    lathe([(44.0,3.8),(46.2,4.8),(50.2,4.4),(50.6,3.6),(50.6,2.5),(44.2,2.4)],
          T,0,0,-1.18,18,closed_loop=True,note='asmd_muzzle')

def bloom():
    # UT99 Iconic Industrial Yellow-and-Steel Flak Cannon: wide flared trapezoidal
    # shrapnel mouth, glowing red-hot flak shell breech & heavy recoil pistons!
    chassis(-11.94,S)
    box(25.2,0,-1.05,16.4,13.0,9.4,S,.48,1.2)
    # Wide flared trapezoidal UT99 Flak dispersion shroud
    for z in (-5.7,3.65):
        box(29.8,0,z,21.5,13.8,1.95,S,.22,.54)
    pair(30.6,6.65,-1.05,21.2,1.45,8.8,O,.32,1.0)
    for j in range(5):
        pair(24.0+j*2.9,7.4,-1.05,1.5,.42,5.2,T if j%2 else C,.12,.38,-.25)
    # Glowing heated shrapnel chamber & wide multi-port bore
    box(33.5,0,-1.05,12.0,9.6,5.8,C,.24,.6)
    for y in (-3.6,0,3.6):
        rod(39.5,y,-1.05,6.8,1.85,O,inner=1.25,n=14,b=.1)
        rod(35.8,y,-1.05,2.4,1.35,I,n=12,b=.08)
    # Heavy underside flak-shell drum magazine
    box(20.0,0,-9.8,13.0,9.4,10.2,O,.4,.85)
    for j in range(4):pair(15.8+j*2.65,4.75,-10.3,1.35,.38,7.2,S,.14,.28)
    box(20.0,0,-15.0,13.6,9.8,1.7,T,.22,.48)
    sight(4.4,2.55,False)
    sight(30.2,4.45,True)

def wisp():
    # UT99 Iconic Six-Tube Eightball Multi-Rocket Launcher!
    stem()
    box(8.8,0,-5.5,26.0,6.8,3.0,C,.28,.75)
    # Central rotary hub + 6 cylindrical rocket tubes arranged in a classic UT99 circle!
    rod(14.5,0,1.6,41.0,2.8,C,n=16)
    for b in range(6):
        ang=b*tau/6.0+pi/6.0
        by,bz=4.45*cos(ang),1.6+4.45*sin(ang)
        rod(14.5,by,bz,43.0,2.45,O,inner=1.82,n=16,b=.14)
        rod(12.5,by,bz,39.5,1.98,C,n=12)
        lathe([(29.5,1.4),(32.5,1.65),(35.4,.4)],S,0,by,bz,12,note='eightball_rocket')
        rod(-6.8,by,bz,.85,1.95,T,n=12)
    # Heavy circular rotary collar clamps binding all 6 barrels
    for x,col in ((-5.5,T),(4.5,S),(19.5,T),(32.2,S),(35.5,T)):
        rod(x,0,1.6,1.8,7.3,col,inner=6.1,n=24,b=.14)
    # Top UT target-lock scope + underside vertical grip
    box(14.0,0,9.2,22.0,3.6,2.1,O,.24,.65)
    optic(12.0,11.6,14.0,1.85,S)
    box(18.2,0,-10.2,5.0,4.6,9.0,C,.26,.72,.16)
    rod(14.0,0,1.6,2.2,7.5,E,inner=6.8,n=24,b=.1)

def crown():
    # UT99 Redeemer Nuclear Warhead Launcher: heavy shoulder cradle with a visible
    # sculpted guided nuclear missile nosecone & swept stabilizing fins!
    stem()
    box(6.2,0,-5.2,22.2,7.4,4.6,O,.38,.9)
    lathe([(-10.5,6.8),(-8.5,8.0),(19.0,8.2),(22.5,6.8)],O,0,0,1.63,24,note='redeemer_body')
    rod(-9.8,0,1.63,1.8,7.4,T,inner=5.8,n=20)
    rod(-10.4,0,1.63,1.2,4.4,I,inner=2.6,n=20)
    for d in (-1,1):
        y=7.2*d
        box(10.0,y,2.1,31.5,3.9,11.4,O,.38,1.6)
        box(7.5,y+.75*d,3.7,24.2,3.4,8.0,S,.46,1.4)
        for j in range(5):
            box(.4+j*3.9,y+2.4*d,3.4,1.9,.58,5.4,C,.18,.36,-.3)
    box(12.5,0,8.5,23.8,10.4,3.6,O,.42,.85)
    rail(9.7,10.5,14)
    # Open forward armored launch collar
    rod(28.0,0,1.63,11.5,7.9,T,inner=6.3,n=20,b=.18)
    rod(33.5,0,1.63,2.4,8.3,S,inner=6.4,n=20,b=.14)
    # Iconic sculpted Redeemer nuclear warhead sitting visibly in the forward cradle!
    lathe([(16.0,4.8),(25.0,5.2),(35.5,5.0),(41.0,3.8),(45.5,1.9),(48.2,.35)],
          E,0,0,1.63,24,note='redeemer_nuke')
    rod(35.8,0,1.63,2.2,5.3,S,n=24,b=.12)
    rod(41.2,0,1.63,1.3,3.95,I,n=20,b=.08)
    # Four swept tail/stabilizer fins on the Redeemer warhead
    for ang in (pi/4,3*pi/4,5*pi/4,7*pi/4):
        angled_rod((24.0,4.8*cos(ang),1.63+4.8*sin(ang)),(32.5,6.8*cos(ang),1.63+6.8*sin(ang)),.75,.55,C,8)
    box(21.0,0,-8.3,15.0,10.4,7.2,O,.38,.85)
    sight(22.5,10.15,True)

circuit={
    'Duet':(duet,[.26,.29,.32],[.12,.95,.68],[24.695,0,.12],[19.18,0,3.33]),
    'Loop':(loop,[.46,.14,.12],[1,.22,.16],[44.285,0,-.34],[6.58,0,4.61]),
    'Vault':(vault,[.54,.44,.08],[.32,1.0,.12],[39.885,0,-.86],[34.86,0,7.02]),
    'Chorus':(chorus,[.18,.38,.22],[.16,1.0,.42],[46.535,0,-.91],[31.87,0,5.44]),
    'Needle':(needle,[.24,.28,.34],[.28,.75,1],[67.775,0,.43],[8.12,0,7.31]),
    'Nexus':(nexus,[.20,.26,.46],[.42,.24,1],[50.79,0,-1.18],[5.74,0,4.86]),
    'Bloom':(bloom,[.72,.52,.06],[1,.44,.06],[42.865,0,-1.12],[29.96,0,7.2]),
    'Wisp':(wisp,[.44,.16,.10],[1,.38,.08],[36.385,0,1.6],[12.0,0,11.6]),
    'Crown':(crown,[.46,.18,.12],[1,.36,.08],[48.49,0,1.63],[24.0,0,12.2]),
}
groups=dict(First=models,Second=extra,Third=last,Relay=relay,Salt=salts,Fixed=fixed,Circuit=circuit)
catalog={k:v for group in groups.values() for k,v in group.items()}
assert len(catalog)==sum(map(len,groups.values()))==36
models=groups.get(batch,catalog)

def fbx(path,verify_slots=False):
    raw=path.read_bytes()
    def array(key,fmt):
        i=raw.index(key+fmt)+len(key)+1
        n,packed,size=struct.unpack_from('<III',raw,i)
        data=raw[i+12:i+12+size]
        return struct.unpack('<'+str(n)+fmt.decode(),zlib.decompress(data) if packed else data)
    vs=array(b'Vertices',b'd')
    fs=array(b'PolygonVertexIndex',b'i')
    if verify_slots:
        assert b'LayerElementSmoothing' in raw
        assert all(m.encode()+b'\x00\x01Material' in raw for m in paints)
        assert list(array(b'Materials',b'i'))==colors
        assert list(array(b'UVIndex',b'i')) and len(array(b'UV',b'd'))%2==0
    assert all(i<0 for i in fs[2::3])
    return [(x,-y,z) for x,y,z in zip(*[iter(vs)]*3)],[(a,b,~c) for a,b,c in zip(*[iter(fs)]*3)]

def create(name,draw,tint,glow,muzzle,sight):
    say("Checking "+name)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.unit_settings.system='METRIC'
    scene.unit_settings.scale_length=.01
    bpy.context.preferences.filepaths.save_version=0
    key='SM_'+name
    for layer in (vertices,faces,colors,part):layer.clear()
    paints[S]=(tint,.53,.37,0)
    paints[I]=(glow,.06,.18,1.8)
    draw()
    data=bpy.data.meshes.new(key)
    data.from_pydata(vertices,[],faces)
    assert not data.validate()
    data.update()
    for label,(base,metal,rough,glint) in paints.items():
        m=bpy.data.materials.new(label)
        m.use_nodes=True
        m.diffuse_color=(*base,1)
        bsdf=next(v for v in m.node_tree.nodes if v.type=='BSDF_PRINCIPLED')
        for k,v in [('Base Color',(*base,1)),('Metallic',metal),('Roughness',rough),('Emission Color',(*base,1)),('Emission Strength',glint)]:
            bsdf.inputs[k].default_value=v
        data.materials.append(m)
    uvs=data.uv_layers.new(name='UV0')
    for p,coat in zip(data.polygons,colors):
        p.material_index=coat
        axis=max(range(3),key=lambda k:abs(p.normal[k]))
        for i in p.loop_indices:
            co=data.vertices[data.loops[i].vertex_index].co
            uvs.data[i].uv=(co[1 if axis==0 else 0]/55,co[1 if axis==2 else 2]/55)
    obj=bpy.data.objects.new(key,data)
    scene.collection.objects.link(obj)
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj
    bpy.context.view_layer.update()
    assert min(p.area for p in data.polygons)>1e-8
    data.calc_tangents(uvmap='UV0')
    assert all(l.tangent.length>.98 for l in data.loops)
    data.free_tangents()
    assert set(colors)==set(range(6)),set(colors)
    path=out/(key+'.fbx')
    if batch!='Audit':
        bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,apply_unit_scale=True,
            mesh_smooth_type='FACE',axis_forward='-Y',axis_up='Z',add_leaf_bones=False,bake_anim=False)
    vs,fs=fbx(path,True)
    assert len(vs)==len(vertices) and len(fs)==len(faces)
    # BMesh can reorder triangles inside each bevel between processes.
    # Confirm the vertex cloud here and compare exact exported faces to
    # their archived geometry hash below.
    assert sorted((x,-y,z) for x,y,z in vs)==sorted(vertices)
    tree=BVHTree.FromPolygons(vs,fs,all_triangles=True)
    blocks=[j for j,(i,_) in enumerate(part) for _ in range(i,part[j+1][0] if j+1<len(part) else len(fs))]
    contacts={}
    for side,hand in gloves.items():
        hits=tree.overlap(hand)
        contacts[side]=len(hits)
        if hits and side=='R':
            parts=sorted({blocks[a] for a,_ in hits})
            say(f"{name} {side} touches {parts}")
            for ix in parts[:12]:
                pts=[vs[v] for a,_ in hits if blocks[a]==ix for v in fs[a]]
                say(str((ix,part[ix][1],[(round(min(r),2),round(max(r),2)) for r in zip(*pts)])))
    linked=[{i} for i in range(len(part))]
    for i,j in tree.overlap(tree):
        a,b=blocks[i],blocks[j]
        if a==b or linked[a] is linked[b]:continue
        linked[a].update(linked[b])
        for idx in linked[b]:linked[idx]=linked[a]
    loose=[i for i in range(len(part)) if i not in linked[0]]
    if loose:
        say(f"{name} loose pieces {loose[:12]}")
        for ix in loose[:8]:
            pts=[vs[v] for a in range(len(fs)) if blocks[a]==ix for v in fs[a]]
            say(str((ix,part[ix][1],[(round(min(t),2),round(max(t),2)) for t in zip(*pts)])))
    bounds=[[min(t),max(t)] for t in zip(*vs)]
    report=dict(name=key,materials=paints,triangles=len(fs),positions=len(vs),cm=list(obj.dimensions),bounds=bounds,
                muzzle=muzzle,sight=sight,parts=len(part),contacts=contacts,loose=loose,
                geometry=hashlib.sha256(json.dumps([vs,fs,colors]).encode()).hexdigest())
    if name=='Duet':
        report['muzzles']=[[24.695,y,.12] for y in (-3.48,3.48)]
    if batch=='Audit':
        assert json.loads((out/(name+'.json')).read_text())==json.loads(json.dumps(report))
        assert (out/(name+'.blend')).stat().st_size>1024
    else:
        (out/(name+'.json')).write_text(json.dumps(report,indent=2))
        bpy.ops.wm.save_as_mainfile(filepath=str(out/(name+'.blend')))
    say(f"{key} tri={len(fs)} parts={len(part)} dimensions={list(obj.dimensions)}")
    return not any(contacts.values()) and not loose

def hand_trees():
    raw=(hands/'SK_Glove_R.fbx').read_bytes()
    vs,fs=fbx(hands/'SK_Glove_R.fbx')
    grip={'R':BVHTree.FromPolygons(vs,fs,all_triangles=True)}
    factors=[0.]*len(vs)
    for bone in (b'index_02',b'index_03'):
        chunk=raw.split(bone+b'\x00\x01SubDeformer',1)[1].split(b'DeformerL',1)[0]
        def read(tag,fmt):
            i=chunk.index(tag+fmt)+len(tag)+1
            count,packed,size=struct.unpack_from('<III',chunk,i)
            buf=chunk[i+12:i+12+size]
            return struct.unpack('<'+str(count)+fmt.decode(),zlib.decompress(buf) if packed else buf)
        for i,w in zip(read(b'Indexes',b'i'),read(b'Weights',b'd')):factors[i]+=w
    tris=[f for f in fs if any(factors[i]>0 for i in f)]
    for angle in [.55]+[i*.25 for i in range(1,11)]:
        pose=list(vs)
        c,s=cos(radians(angle)),sin(radians(angle))
        for i,(x,y,z) in enumerate(vs):
            w=factors[i]
            if w>0:pose[i]=(x+w*((c-1)*(x-5)-s*(y-4.87)),y+w*(s*(x-5)+(c-1)*(y-4.87)),z)
        grip[str(angle)]=BVHTree.FromPolygons(pose,tris,all_triangles=True)
    return grip

def project(name,tuned=False):
    import numpy as np
    vs,fs=fbx(out/('SM_'+name+'.fbx'))
    xyz=np.array(vs)
    idx=np.array(fs)
    stats={}
    # Use a centered UE camera, stable + representative dynamic poses at
    # both 4:3 and the reference aspect. Deliberate equip dip excluded.
    for size,fit in ((4/3,1.2),(16/9,1.),(4/3,.9),(32/9,.5)):
        for p,y,r,dy,dz in ((3,-7,-15,0,0),(4.4,-9,-18,.31,-.85),
                            (1.6,-9,-18,1.17,1.49),(4.4,-5,-13,-1.17,-2.46),
                            (1.6,-5,-9.4,-.31,.58),(3,-8,-17,.43,.32)):
            key=f"{fit}/{p},{y},{r}"
            p,y,r=map(radians,(p,y,r))
            forward=(cos(p)*cos(y),cos(p)*sin(y),sin(p))
            right=(sin(r)*sin(p)*cos(y)-cos(r)*sin(y),sin(r)*sin(p)*sin(y)+cos(r)*cos(y),-sin(r)*cos(p))
            up=(-cos(r)*sin(p)*cos(y)-sin(r)*sin(y),-cos(r)*sin(p)*sin(y)+sin(r)*cos(y),cos(r)*cos(p))
            scale=min(fit,.98) if tuned else fit
            coord=(xyz@np.array([forward,right,up]))*scale+np.array([54. if tuned else 52.,16.2+dy*fit,(-12.25+dz)*fit])
            slope=(16/9 if fit==.9 else size)*.5/tan(radians(38))
            x=coord[:,1]*slope/coord[:,0]
            h=-coord[:,2]*slope/coord[:,0]
            mask=np.logical_and(abs(x)<size/2,abs(h)<.5)
            near=float(np.min(coord[:,0])*.33)
            visible=round(float(np.mean(mask)),4)
            spanx=round(float(np.ptp(x[mask])),4)
            spany=round(float(np.ptp(h[mask])),4)
            edge=round(float(size/2-np.max(x[h<.5])),4)
            # Find the largest guaranteed empty square around the reticle
            # using the same conservative face check as ArenaGearProjection.
            fx=x[idx]
            fy=h[idx]
            clear=float(np.min(np.maximum.reduce([np.min(fx,axis=1),np.min(fy,axis=1),-np.max(fx,axis=1),-np.max(fy,axis=1)])))
            stats[key]=dict(visible=visible,depth=round(near,4),reticle=round(clear,5),
                            span_x=spanx,span_y=spany,edge=edge)
    minima={k:min(row[k] for row in stats.values()) for k in stats[key]}
    say(f"{name} {minima}")
    return stats

def review():
    report={k:project(k) for k in models}
    (out/'Projection.json').write_text(json.dumps(report,indent=2))
    say("Testing mount X=54 and maximum scale .98")
    report={k:project(k,True) for k in models}
    (out/'ProjectionFit.json').write_text(json.dumps(report,indent=2))

try:
    if batch=='Projection':review()
    else:
        gloves=hand_trees()
        passes=[create(k,*v) for k,v in models.items()]
        assert all(passes),passes
        digests=[json.loads((out/(k+'.json')).read_text())['geometry'] for k in models]
        assert len(set(digests))==len(models)
        say(f"{len(digests)} unique meshes, {len(digests)*len(gloves)} grip checks, all connected")
    say("ARMORY ready")
except Exception:
    say(traceback.format_exc())
    raise
