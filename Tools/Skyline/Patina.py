import os, numpy as np, struct
from pathlib import Path
out=Path(os.environ['MA_ATELIER'])
rng=np.random.default_rng(1521)
n=1024
x,y=np.meshgrid(np.arange(n)/n,np.arange(n)/n)
def surface(scale):
    a=rng.normal(size=(scale,scale))
    u,v=x*scale,y*scale
    i,j=u.astype(int),v.astype(int)
    u,v=u-i,v-j
    return (1-u)*((1-v)*a[i,j]+v*a[i,(j+1)%scale])+u*((1-v)*a[(i+1)%scale,j]+v*a[(i+1)%scale,(j+1)%scale])
grain=surface(512)
cloud=sum(surface(2**k)*.34 for k in range(2,9))
scratch=np.maximum(0,surface(256)-1.4)
v=np.clip(.85+.08*cloud+.048*grain-.17*scratch,.31,1)
def save(name,rgba):
    (out/(name+'.tga')).write_bytes(struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,n,n,32,40)+(255*np.clip(np.stack(rgba,axis=2),0,1)).astype('B').tobytes())
save('T_SC_Patina',[v,.88-.105*cloud+.057*grain,v,np.ones_like(v)])
dx,dy=np.gradient(v)
save('T_SC_Hone',[np.sqrt(np.maximum(0,1-dx*dx-dy*dy))*.5+.5,dx*.53+.5,dy*.53+.5,np.ones_like(v)])
