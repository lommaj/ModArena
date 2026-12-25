"""Generate Facing Worlds' sky in the angular coordinates used by Sky.ush.
Start with the uncompressed local DeepField atlas. The planet and satellites
are ray-sphere projections, so coastlines compress toward the limb.
"""
import os, struct
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import numpy as np
out=Path(os.environ['MA_ATELIER'])
N,H=8192,4096
source=np.memmap(out/'T_Skyline_DeepField.tga',dtype=np.uint8,mode='r',offset=18,shape=(H,N,4))
atlas=np.empty_like(source,subok=False)
rng=np.random.default_rng(891)
table=rng.uniform(-1,1,(512,512)).astype('f')
def noise(x,y):
    ix=np.floor(x).astype('i')
    iy=np.floor(y).astype('i')
    x=x-ix.astype('f')
    y=y-iy.astype('f')
    a,b=x*x*(3-2*x),y*y*(3-2*y)
    return ((1-b)*((1-a)*table[iy&511,ix&511]+a*table[iy&511,(ix+1)&511])+
            b*((1-a)*table[(iy+1)&511,ix&511]+a*table[(iy+1)&511,(ix+1)&511]))
def fb(x,y,layers=7):
    z=0
    for j in range(layers):
        z+=noise(x,y)*(.56**j)
        x,y=1.73*x+1.12*y-7,1.73*y-1.12*x+3
    return z
def sat(x):return np.clip(x,0,1)
def mix(x,y,t):return x+(y-x)*t[...,None]
def col(*args):return np.array(args,'f')
def strip(row):
    # Camera-space coordinates on the unit sphere, with a wrapped meridian.
    lon=((np.arange(N,dtype='f')+.5)/N*2-1)*np.pi
    lat=(.5-(np.arange(row,row+64,dtype='f')+.5)/H)*np.pi
    a,b=np.cos(lat[:,None]),np.sin(lat[:,None])
    rgb=source[row:row+64,:,2::-1].astype('f')/255
    for i,(az,el,r) in enumerate([(1.16,-.25,.96),(-1.22,.42,.21),(-.94,-.1,.093),
        (-2.95,.4,.24),(-2.3,-.32,.11),(.44,.86,.078),(2.52,-.59,.156),(-1.75,1.15,.139)]):
        d=a*np.cos(lon-az)
        h=d*np.cos(el)+b*np.sin(el)
        hit=h>np.cos(r+.135)
        if not hit.any():continue
        x=(a*np.sin(lon-az))[hit]
        y=(b*np.cos(el)-d*np.sin(el))[hit]
        dist=np.hypot(x,y)/np.sin(r)
        if i:
            dist+=.089*fb(3*x/np.sin(r),3*y/np.sin(r),4)
        nz=np.sqrt(sat(1-dist**2))
        u,v=x/np.sin(r),y/np.sin(r)
        base=rgb[hit]
        if i:
            relief=fb(5*u+nz,5*v-3*nz)
            stria=fb(19*u+relief*2,37*v+nz)
            shade=sat((-1)**i*u*.79+.46*v+.19*nz+.18*relief+.11*stria)
            rock=col(.048,.056,.083)+col(.62,.57,.51)*((.8+.24*relief+.18*stria)*shade)[:,None]
            rgb[hit]=mix(base,rock,sat((1-dist)*250))
            continue
        # Cloud systems in differential rotation. Land is visible in the clearings.
        wx=u+fb(u*4,v*5)*.037
        wy=v+fb(12+u*5,v*5)*.068
        for cx,cy,strength in [(.17,-.14,4.8),(-.48,.31,-3.3),(.67,.35,-2.7)]:
            dx,dy=wx-cx,wy-cy
            t=strength*np.exp(-17*(dx*dx+dy*dy))
            wx,wy=cx+dx*np.cos(t)-dy*np.sin(t),cy+dy*np.cos(t)+dx*np.sin(t)
        storm=fb(68*u+1.2*wx,56*v+wy,5)
        cloud=fb(wx*8,wy*14,7)
        lace=fb(wx*57+.53*cloud,wy*129+.53*cloud,5)
        clouds=sat((cloud+.44*lace+.33*storm-.032)*1.18)
        clouds*=sat(.91+.13*storm+.12*lace)
        land=fb(4*u-12+.48*cloud,4.8*v+17+.11*storm,9)+.08*storm
        soil=mix(col(.26,.34,.24),col(.87,.62,.41),sat(.43+.6*fb(u*19,v*19)))
        sea=mix(col(.023,.126,.32),col(.07,.57,.74),sat((land-.32)*5))
        ground=mix(sea,soil,sat((land-.57)*38))
        globe=mix(ground,col(.99,.995,1),clouds)
        sunlight=sat(.67*nz+.72*v-.44*u+.061)
        globe*=.14+.86*sunlight[:,None]
        glow=np.exp(-np.abs(dist-1)*44)
        globe+=col(.08,.32,.72)*((1-nz)**3)[:,None]
        haze=col(.15,.46,1.05)*glow[:,None]+col(.03,.11,.39)*np.exp(-np.abs(dist-1)*16)[:,None]
        rgb[hit]=mix(base,globe,sat((1-dist)*680))+haze*sat((h[hit]-np.cos(r+.135))*10)[:,None]
    atlas[row:row+64,:,:3]=np.rint(sat(rgb[:,:,::-1])*255).astype('B')
    atlas[row:row+64,:,3]=255
with ThreadPoolExecutor(max_workers=6) as pool:list(pool.map(strip,range(0,H,64)))
(out/'T_SC_OrbitalSky.tga').write_bytes(struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,N,H,32,40)+atlas.tobytes())

