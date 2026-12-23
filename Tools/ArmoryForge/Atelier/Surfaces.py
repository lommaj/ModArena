"""Seamless albedo/roughness masks and DirectX tangent normals, tiled every 12 cm."""
import os,struct
from pathlib import Path
import numpy as np
root=Path(os.environ['MA_ATELIER'])/'Textures'
root.mkdir(exist_ok=True)
rng=np.random.default_rng(417)
size=512
y,x=np.mgrid[0:size,0:size]/size*(2*np.pi)
def noise(sx,sy):
    ry,rx=np.mgrid[:size,:size]
    vx,vy=np.minimum(rx,size-rx),np.minimum(ry,size-ry)
    n=np.fft.ifft2(np.fft.fft2(rng.standard_normal(x.shape))*np.exp(-((vx/sx)**2+(vy/sy)**2))).real
    return n/n.std()
def write(name,r,g,b):
    pix=(np.clip(np.stack((b,g,r),-1),0,1)*255+.5).astype('uint8')
    (root/('T_AF_'+name+'.tga')).write_bytes(struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,size,size,24,32)+pix.tobytes())
def finish(name,albedo,rough,h):
    dx,dy=[np.roll(h,-1,i)-np.roll(h,1,i) for i in [1,0]]
    l=np.sqrt(dx**2+dy**2+1)
    write(name,albedo,rough,np.zeros_like(x))
    write(name+'_N',.5-.5*dx/l,.5+.5*dy/l,.5+.5/l)
hair=noise(2,171)
dents=noise(13,13)
dust=noise(202,202)
cuts=np.maximum(0,noise(7,156)-2.15)
finish('Brush',.91+.042*hair+.021*dents+.11*cuts,.79+.082*hair+.057*dents+.05*dust-.24*cuts,
       hair*.021+cuts*.11+dust*.009)
knurl=np.clip((np.maximum(np.abs(np.sin(18*(x+y))),np.abs(np.sin(18*(x-y))))-.4)*2,0,1)
finish('Rubber',.67+.22*knurl+.045*dust,.94-.104*knurl+.032*dust,.34*knurl+.038*dust)
grain=.49*np.sin(y*25+noise(2,4)*1.7)+noise(3,73)*.47+noise(3,8)*.32
finish('Timber',.77+.174*grain+.018*dust,.77+.12*grain,.062*grain+.011*dust)
finish('Coat',.92+.018*dents+.045*dust+.089*cuts,.81+.05*dents+.069*dust-.21*cuts,.019*dust+.056*cuts)

