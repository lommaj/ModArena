"""Generate the Pyro's rolling fire, smoke and stream atlas with Blender's numpy."""
from pathlib import Path
import os, struct
import numpy as np
out=Path(os.environ['MA_ATELIER'])
N=256
atlas=np.zeros((8*N,8*N,4),np.uint8)
v,u=np.mgrid[0:N,0:N].astype(np.float32)/(N-1)
x=2*u-1
y=1-v
rand=np.random.default_rng(57).uniform(-1,1,(256,256)).astype(np.float32)
clip=lambda a:np.clip(a,0.,1.)

def noise(x,y):
    i=np.floor(x).astype(np.int32)
    j=np.floor(y).astype(np.int32)
    a,b=x-i,y-j
    a,b=a*a*(3-2*a),b*b*(3-2*b)
    return ((1-a)*((1-b)*rand[j%256,i%256]+b*rand[(j+1)%256,i%256])+
            a*((1-b)*rand[j%256,(i+1)%256]+b*rand[(j+1)%256,(i+1)%256]))

def eddies(x,y):
    return noise(x,y)+.49*noise(2.1*x+2,2.1*y-9)+.23*noise(4*x-5,4*y)+.125*noise(8*x,8*y+2)+.057*noise(17*x,17*y)

def paint(i,r,g,b,a):
    k,j=divmod(i,8)
    fade=clip((1-abs(x))*12)*clip(20*y)*clip(20*v)
    # sRGB triplets, straight alpha
    for c,f in enumerate((b,g,r,a*fade)):
        atlas[k*N:k*N+N,j*N:j*N+N,c]=(255*clip(f)).astype(np.uint8)

def fire(i,t,a):
    paint(i,.27+1.73*t,.028+1.13*t**1.36,.013+.70*t**3.3,a)

for i in range(56):
    smoke=32<=i<48
    jet=i>=48
    t=(i%8)*.091
    X=x*2+17*(i//8)
    Y=(y-t)*3
    n=eddies(X,Y*.82+13)
    m=eddies(X-.37*n,Y+6+.33*n)
    d=x+(.125 if jet else .26)*n+.069*m
    r=y+.16*m+.07*n
    lace=abs(eddies(5*d,4*r-3*t)-.04)
    if smoke:
        den=1-1.87*np.sqrt((.66*d)**2+(r-.45)**2)-.28*m-.12*lace
        h=.12+.12*clip(den+.5*m+.23*lace)
        paint(i,h,h*.88,h*.82,clip(den*2))
    else:
        if jet:
            den=1-abs(d)*1.79-.43*lace-.12*m
            a=clip(den*2.1)*clip(y*4)*clip(v*4)
        else:
            den=1-np.sqrt((1.46*d)**2+(1.88*(r-.37))**2)-.33*lace+.11*m
            a=clip(den*4.6)*clip(y*8)*clip(v*5)
        heat=clip(den*1.14+.11-.15*m+.12*lace)
        fire(i,heat,a)
for i in range(56,64):
    fall=clip(1-np.sqrt(x*x+(2*y-1)**2))
    paint(i,1.,1.,1.,fall**(1 if i==56 else 2.8))
(out/'T_RelayFlame.tga').write_bytes(struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,8*N,8*N,32,40)+atlas.tobytes())

