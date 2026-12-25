"""Flat-woven goods. One dye/roughness and normal atlas, mapped along the cloth."""
wool_coords={}

def wool_atlas():
    # Four full rugs with independent selvages. Work in thread coordinates and
    # repeat the edge into a gutter so neighbouring designs cannot bleed at mip 1–5.
    n=2048
    atlas=np.empty((2*n,2*n,4),'f')
    normal=np.empty_like(atlas)
    rng=np.random.default_rng(93547)
    palettes=[
        ('822b25','332932','c99963','e2c696','275355','a34b31','50302b'),
        ('285152','1b2c34','ae613e','d3ba89','ac933f','556761','783c2d'),
        ('aa5738','503233','e1ac68','e2cba1','254158','8a3430','89503d'),
        ('313c50','232935','b68246','dac49a','983b2d','457274','653c37')]
    y,x=np.mgrid[0:n,0:n].astype('f')
    # Warped rows, slubs and little islands of old, faded dye.
    def field(nx,ny):
        grid=rng.standard_normal((ny+1,nx+1),dtype='f')
        u,v=x*nx/n,y*ny/n
        i,j=u.astype('i'),v.astype('i')
        a,b=u-i,v-j
        return ((grid[j,i]*(1-a)+grid[j,i+1]*a)*(1-b)
                +(grid[j+1,i]*(1-a)+grid[j+1,i+1]*a)*b).astype('f')
    for design,palette in enumerate(palettes):
        colors=np.array([list(bytes.fromhex(c)) for c in palette],dtype='f')/255
        u=np.clip((x-64+1.2*field(7,11)+.29*field(95,132))/1919,0,1)
        v=np.clip((y-64+1.55*field(9,13)+.32*field(95,152))/1919,0,1)
        # Resolve motif outlines at full resolution. Irregularity comes from the yarn.
        a=abs(u-.5)
        b=abs(v-.5)
        d=np.minimum(.5-a,(.5-b)*1.4)
        ix=np.zeros((n,n),'B')
        def dye(where,c):ix[where]=c
        def wavelet(t):return abs((t+.5)%1-.5)
        def rosette(dx,dy,r,inks):
            X,Y=abs(dx)/r,abs(dy)/r
            star=np.minimum(np.maximum(X,Y),(X+Y)*.72)
            for size,c in zip((1,.89,.73,.59,.42,.27,.13),inks):
                dye(star<size,c)
        # Broad striped fields, octagonal medallions, hooked diamonds and stars.
        if design==0:
            for j in range(9):
                y0=j*.052
                dye(abs(b-y0)<.003,5)
            for off in (0,.251):
                h=abs(b-off)*1.35
                r=np.maximum(a+h,np.maximum(a,h)*1.28)
                for lim,c in ((.233,1),(.217,2),(.204,6),(.174,4),(.16,3),(.147,0)):
                    dye(r<lim,c)
                rosette(a,h,.084,(1,3,2,1,4,2,3))
                for k in (0,.065,.13):
                    dye((abs(a-k)+abs(h-.202+k)<.012)&(r<.228),3)
            rosette(a-.246,1.4*abs(b-.128),.043,(3,1,1,5,2,1,3))
            rosette(a-.25,1.4*abs(b-.32),.052,(1,2,5,0,3,1,2))
        elif design==1:
            h=wavelet((v-.5)*5)*.238
            q=wavelet((u-.5)*5+.5*np.floor((v-.5)*5+.5))*.21
            for r,c in ((.099,1),(.09,5),(.079,0),(.061,2),(.053,1),(.043,6),(.022,3),(.01,1)):
                dye(q+h<r,c)
            dye((abs(h-.035)<.005)&(q>.022)&(q<.046),4)
            dye((abs(q-.035)<.005)&(h>.022)&(h<.046),4)
            for off in (.10,.30):
                dye(abs(b-off)<.025,1)
                dye(abs(b-off)<.017,2)
                dye(abs(b-off)+wavelet(u*25)*.04<.014,3)
        elif design==2:
            for off in (.087,.259):
                r=abs(b-off)
                for z,c in ((.075,5),(.068,6),(.062,1),(.058,0),(.051,2)):
                    dye(r<z,c)
                rx=wavelet(u*6)*.163
                for z,c in ((.085,1),(.068,4),(.05,3),(.031,5),(.014,1)):
                    dye(rx+r*1.55<z,c)
                dye((rx>.069)&(r<.04),1)
            dye(wavelet(u*23)*.035+wavelet(v*5.8)*.22<.012,3)
        else:
            r=a+b*.83
            for z,c in ((.342,6),(.33,2),(.321,0),(.293,3),(.282,4),(.247,1),(.223,2),(.209,0)):
                dye(r<z,c)
            rosette(a,b*1.36,.118,(3,4,6,3,1,5,2))
            for off in (.106,.24,.37):
                rosette(a-.255,1.3*abs(b-off),.047,(6,2,1,2,5,1,3))
            dye((abs(r-.265)<.009)&(wavelet(u*31)<.26),3)
        # Guard stripes, braided diamond chain and tiny border blossoms.
        along=np.where(.5-a<(.5-b)*1.4,v*21,u*15)
        for z,c in ((.174,1),(.168,2),(.162,6),(.155,3),(.147,4),(.132,2),
                    (.125,1),(.118,3),(.110,1),(.105,5),(.034,1),(.029,2),
                    (.023,1),(.018,0),(.009,6),(.005,3)):
            dye(d<z,c)
        dye((abs(d-.14)<.006)&(wavelet(along*3)<.2),3)
        r=wavelet(along)*.082+abs(d-.069)
        for z,c in ((.037,1),(.029,2),(.023,4),(.014,3),(.007,6)):
            dye(r<z,c)
        dye((abs(d-.012)<.004)&(wavelet(along*4)<.32),2)
        dye((abs(d-.069)<.015)&(wavelet(along+.5)*.1+abs(d-.069)<.013),3)
        # Worn flat weave. Dye changes don't cause geometric relief.
        yarn=field(186,276)
        fuzz=rng.standard_normal((n,n),dtype='f')
        warp=np.sin(tau*(x/7.6+.11*field(32,8)))
        weft=np.sin(tau*(y/6.5+.09*field(13,32)))
        thread=.64*warp*weft+.42*weft+.33*warp
        nap=field(12,290)+.51*field(212,10)
        # Broader weft bundles remain legible after the individual threads mip out.
        rib=np.cos(tau*(y/17.5+.22*field(9,41)+.27*field(3,19)))
        rib*=np.clip(.86+.31*field(19,57),.1,1.3)
        bundle=field(51,139)
        fade=np.clip(.049+.035*field(6,9)+.021*yarn+.018*field(4,113),0,.21)
        dye_color=colors[ix]*(1-fade[:,:,None])+np.array([.83,.69,.52])*fade[:,:,None]
        brightness=(.99+.095*thread+.038*fuzz+.042*yarn+.039*nap
                    +.018*field(17,26)+.038*rib+.043*bundle)
        height=.105*thread+.025*fuzz+.033*yarn+.018*nap+.041*rib+.035*bundle
        du=np.roll(height,1,1)-np.roll(height,-1,1)
        dv=np.roll(height,1,0)-np.roll(height,-1,0)
        vec=np.dstack((du,dv,np.ones_like(height)))
        vec/=np.linalg.norm(vec,axis=2)[:,:,None]
        row,col=divmod(design,2)
        tile=np.s_[row*n:(row+1)*n,col*n:(col+1)*n]
        atlas[tile]=np.dstack((dye_color*brightness[:,:,None],.894+.037*thread+.027*yarn))
        normal[tile]=np.dstack((.5+.5*vec,np.ones_like(height)))
    return textile_map('Wool',atlas),textile_map('Wool_N',normal)

def wool_grid(rows,design):
    # UVs follow the woven surface around the top rail and into the pleats.
    # Both faces share the same dye, including the visible folded return.
    width=len(rows[0])
    points=[]
    for row in rows:
        for q,u,v in row:
            wool_coords[tuple(mirror(q))]=((design%2+.03125+.9375*u)*.5,
                                          1-(design//2+.03125+.9375*v)*.5)
            points.append(q)
    fs=[(j,j+1,j+1+width,j+width) for j in range(len(points)-width) if (j+1)%width]
    poly(points,fs,'Wool')

def drape(p,x,rod,top,w,h,design,balcony=False,gathered=False):
    # Centimetres. Start behind the bar and roll over the top before hanging.
    # Keep the header taut. The cloth fans out into heavier, uneven folds below.
    seed=random.Random(round(7*x+11*h+top+design*478))
    phase=seed.random()*tau
    side=seed.choice([-1,1])
    radius=13.5 if balcony else 3.85
    steps=28 if balcony else 44
    count=13 if balcony else 24
    def at(u,v):
        q=u-.5
        swell=(1-exp(-5*v))*min(1,w/100)
        ridge=sin(tau*(u*2.17+.14*v)+phase)
        fold=sin(tau*(u*4.24-.09*v)+phase*.62)
        twist=sin(tau*(u*6.7+.095*v)+phase)
        roll=max(0,1-10*min(u,1-u))
        offset=(4.9*ridge+2.6*fold+1.15*twist+roll*4.7)*swell
        offset+=v*v*(2.4+2.1*sin(u*10+phase))+1.1*v
        sag=(1.8*(1-4*q*q)+1.4*fold+.68*twist+q*side*6)*v
        hem=(2*sin(9*u+phase)+.34*sin(u*53)+roll*2.7)*v**5
        # A shorter hanging is gathered to one side at the bottom of the fold.
        gather=(1-u)**3*v**2 if gathered else 0
        hem+=9*gather
        offset+=gather*(3.6+4*sin(u*41+phase))
        return p(x+q*w*(1-swell*.042)+side*1.47*v**2+6*gather,
                 rod+radius+offset,top-h*v-sag+hem)
    rows=[]
    for k in range(-10,count+1):
        row=[]
        for j in range(steps+1):
            u=j/steps
            if k<0:
                a=pi*min(1,-k/8)
                point=p(x+(u-.5)*w,rod+radius*cos(a),top+radius*sin(a)+min(k+8,0)*6)
                v=(k+10)*.009
            else:
                point=at(u,k/count)
                v=.09+.91*k/count
            row.append((point,u,v))
        rows.append(row)
    wool_grid(rows,design)
    # Bound tufts split into curling yarn ends. Vary their thread colours
    # along the cream, ochre and dyed rows of the actual hem.
    n=int(w/(2.55 if balcony else 1.92))
    for j in range(n):
        u=(j+seed.uniform(.36,.64))/n
        a=at(u,1)
        length=seed.uniform(2.8,5.8)
        drift=.65*sin(j*.4+phase)+seed.uniform(-.58,.58)
        knot=seed.uniform(.65,1.03)
        shade=seed.choice((.998,.998,.997,.997,.971,.988))
        def tuft(dx,dy,z,width,v):
            return [(a+(p(dx+s*width*.5,dy,z)-p(0,0,0)),u+.002*s,v) for s in (-1,1)]
        wool_grid([tuft(0,.04,.46,1.32,.997),tuft(0,.08,-.15,knot*.6,.995),
                   tuft(0,.21,-.46,knot,.992),tuft(0,.12,-.82,knot*.55,shade)],design)
        for part in ((0,) if balcony else (-1,0,1)):
            tail=[]
            curl=seed.uniform(-.52,.52)
            size=seed.uniform(.23,.47)
            end=length*seed.uniform(.78,1.16)
            for t,width in ((0,.61),(.2,1),(.46,.92),(.69,.8),(.86,.6),(1,.24)):
                shift=drift*t+part*(.1+t*.41)+curl*sin(5.6*t)
                tail.append(tuft(shift,.14+part*.28*t+curl*sin(t*3.9),-.64-end*t,
                                 size*width,shade-.0016*t))
            wool_grid(tail,design)

def rolled_rug():
    # A loose spiral of folded fabric with a bound core, instead of rigid hoops.
    rows=[]
    for j in range(15):
        z=(j/14-.5)*119
        row=[]
        for i in range(101):
            u=i/100
            a=u*tau*2.64
            r=9.5+u*3.14+.18*sin(3*a+z*.07)+.23*sin(z*.11)+.74*u**20
            row.append((radial(a)*r+up*(z+.4*sin(2*a)),u,j/14))
        rows.append(row)
    wool_grid(rows,0)
    tube(-up*59,up*59,9.56,'Kilim',36)
    for sign in (-1,1):
        def spiral(j):
            a=j*tau/22
            return up*59.26*sign+radial(a)*(.6+j*.076)
        for i in range(116):
            tube(spiral(i),spiral(i+1),.63,'Flax' if i%51<14 else 'Kilim',5)

