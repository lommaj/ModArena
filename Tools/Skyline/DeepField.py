"""Original equirectangular sky painted numerically in Blender's numpy.
All angular coordinates refer to the game's forward X and lateral Y."""
import numpy as np, os, struct
from pathlib import Path
out=Path(os.environ['MA_ATELIER'])
N=8192
H=N//2
pi=np.pi
rng=np.random.default_rng(207)
grid=rng.uniform(-1,1,(512,512)).astype('f')
def noise(x,y):
    i=np.floor(x).astype(np.int32)
    j=np.floor(y).astype(np.int32)
    a,b=x-i,y-j
    a,b=a*a*(3-2*a),b*b*(3-2*b)
    return (1-a)*((1-b)*grid[j&511,i&511]+b*grid[(j+1)&511,i&511])+a*((1-b)*grid[j&511,(i+1)&511]+b*grid[(j+1)&511,(i+1)&511])
def fb(x,y,count=7):
    z=0
    for i in range(count):
        z+=noise(x,y)*(.556**i)
        x,y=1.61*x+1.23*y-7,1.61*y-1.23*x+14
    return z
def exp(a): return np.exp(-np.abs(a))
def projection(theta,phi,lon,lat,tilt):
    a=theta-lon
    h=np.cos(phi)
    l=np.sin(phi)
    z=h*np.cos(a)*np.cos(lat)+l*np.sin(lat)
    x=h*np.sin(a)*2/(1.001+z)
    y=(l*np.cos(lat)-h*np.cos(a)*np.sin(lat))*2/(1.001+z)
    return (x*np.cos(tilt)+y*np.sin(tilt),y*np.cos(tilt)-x*np.sin(tilt),np.clip(z*3,0,1))
atlas=np.zeros((H,N,4),np.uint8)
def strip(row):
    # Independent rows keep the rebuild reproducible regardless of worker order.
    rng=np.random.default_rng(207+row)
    def add(d,col):
        for k in range(3): rgb[:,:,k]+=d*col[k]
    def project(lon,lat,tilt):
        return projection(theta,phi,lon,lat,tilt)
    v,u=np.mgrid[row:row+128,0:N].astype('f')
    theta=(u+.5)*2*pi/N-pi
    phi=pi/2-(v+.5)*pi/H
    rgb=np.zeros((128,N,3),'f')
    X=np.sin(theta)*np.cos(phi)*4
    Y=np.sin(phi)*5+1.6*np.cos(theta)*np.cos(phi)
    n=fb(X+1,Y-4)
    m=fb(X+.78*n,Y-.7*n)
    f=fb(X*2.78+m,Y*3+n)
    dust=exp(1.31*Y-.8*n+.33*m)
    add(np.ones_like(X),(.005,.008,.024))
    add((.31+.13*n)*dust,(.18,.31,.67))
    add(exp(m*1.68+.33*f)*dust*(.65+.3*n+.18*f),(.145,.153,.268))
    add(exp((Y+.45*n)*2)*np.maximum(0,.3+f*.45),(.27,.105,.12))
    # Wisps with structure down to a few texels wide. Keep the background
    # below the disk in brightness so the dark lanes remain visible.
    lace=fb(X*33+m*2,Y*55+n*4,5)
    add(dust*np.maximum(0,lace+.48*m)**2,(.036,.055,.088))
    add(exp((Y+.54*m+.068*lace)*15)*dust*(.35+.15*lace),(.21,.16,.08))

    # Black hole. Define the circular photon ring in a conformal tangent plane.
    x,y,g=project(0,.215,.17)
    r=np.hypot(x,y)
    R=.147
    t=np.arctan2(y,x)
    doppler=1.02-.53*np.clip(x/.26,-1,1)
    ring=r-R
    add(exp(r*4.6)*g*doppler,(.23,.105,.062))
    core=np.clip(.5+ring*1350,0,1)
    rgb*=((1-g)+g*core)[:,:,None]
    grain=fb(np.cos(t)*6+ring*183,np.sin(t)*6+ring*231,5)
    add(core*exp(ring*67)*g*(.79+.43*grain)*doppler,(.62,.26,.107))
    add(exp(ring*1450)*g,(1.55,1.38,1.05))
    add(exp((ring-.004)*880)*g*(.6+.25*grain),(.41,.66,1.))
    # Far-side caustics curve into the plane of the near-side disk.
    # Use elliptical distance for smooth tangents at the ends of the arc.
    for sign,rad,flatten in [(1,.207,1.06),(-1,.181,.59)]:
        h=sign*y-.006
        a=np.arctan2(h/flatten,x)
        ridge=np.hypot(x,h/flatten)-rad
        phase=fb(a*5+ridge*45,ridge*325,5)
        streaks=fb(a*11+ridge*105,ridge*610+.23*phase,4)
        weight=np.clip(h*20,0,1)*g*doppler*core
        add(exp(ridge*74)*weight*np.clip(.66+.34*phase+.23*streaks,.11,1.4),(.95,.44,.17))
        for offset,scale in [(-.016,.4),(-.009,.6),(.002,1.),(.008,.4),(.027,.24)]:
            add(exp((ridge-offset+.0015*phase)*870)*weight*scale,(1.,.76,.49))
    d=(y+.043+.012*exp(x*6))/(.69+abs(x)*.81)
    plume=fb(13*x,120*d+.16*n,5)
    flow=fb(37*x+plume,490*d+.45*plume,4)
    hot=exp(d*49)*exp((x/.48)**2)*g*doppler
    add(hot*np.maximum(.06,.99+.52*plume+.36*flow),(1.17,.53,.18))
    add((hot**2)*np.maximum(0,.76+.41*flow),(.79,.72,.62))
    for j in range(-6,7):
        offset=.0046*j+.00079*j*np.sin(x*(18+j)+j)*.4
        strand=exp((d-offset+.0013*plume)*1150)*exp(abs(j)*.19)*exp((x/.52)**2)
        add(strand*g*np.maximum(0,.93+.29*flow)*doppler,(.95,.72,.43))
    # Quasar with opposing synchrotron jets and translucent bow shocks.
    x,y,g=project(2.03,.28,-.51)
    q=np.hypot(x,y)
    j=x+.009*np.sin(y*18)+.003*n
    add(exp(q*4)*g*(.84+.38*f),(.18,.46,.93))
    add(exp(8*q+q*n*4)*g,(.16,.49,1.1))
    add(exp(j/(.005+abs(y)*.064))*exp(y*2.4)*(.92+.38*f)*g,(.71,1.28,2.18))
    add(exp((abs(j)-abs(y)*.13)*130)*exp(y*3)*g,(.14,.35,.72))
    add(exp(np.hypot(x,y*7)*13)*g,(1.97,1.21,.73))
    add(g*(exp(q*37)*4+.39*exp(x*4)*exp(y*460)),(1,.98,.98))
    # Supernova shock front with torn, expanding knots of dust.
    x,y,g=project(-2.12,.19,.32)
    r=np.hypot(x,y)
    a=np.arctan2(y,x)
    fil=fb(x*9+.31*f,y*9+.29*n)
    edge=r-.351+.075*fil+.02*n
    ray=fb(np.cos(a)*46+r*3,np.sin(a)*46-r*2,4)
    add(exp(4*r)*g*(.68+.41*ray+.19*fil),(1.,.36,.15))
    add(exp(edge*15)*g*(.81+.27*m),(.54,.116,.061))
    add(exp(edge*59)*g*(.61+.31*f),(.69,.37,.26))
    add(exp((edge+.098)*23)*g*(.74+.34*n),(.06,.35,.54))
    add(exp(11*r)*g*(1+.75*ray),(.76,.98,1.6))
    add(g*(exp(r*38)*3+exp(x*282)*exp(y*8)+exp(y*400)*exp(x*5)),(1.,.91,.71))
    # Stellar cores with small halos retain energy at the lower mip levels.
    stars=rng.random(r.shape,dtype='f')
    intensity=np.clip((stars-.99905)/.00095,0,1)
    flare=intensity**6
    visible=np.cos(phi)*core
    twinkle=0
    for axis in (0,1):
        for sign in (-1,1):
            twinkle+=.25*np.roll(flare,sign,axis)+.076*np.roll(flare,sign*2,axis)
    add((.86*intensity+twinkle)*visible,(.97,.97,1.09))
    atlas[row:row+128,:,:3]=np.round(255*np.clip(rgb[:,:,::-1],0,1)).astype('B')
    atlas[row:row+128,:,3]=255
    print('Sky latitude',row)
from concurrent.futures import ThreadPoolExecutor
with ThreadPoolExecutor(max_workers=5) as pool:
    list(pool.map(strip,range(0,H,128)))
(out/'T_Skyline_DeepField.tga').write_bytes(struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,N,H,32,40)+atlas.tobytes())

