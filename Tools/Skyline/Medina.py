"""Street masonry, timber screens and rooflines, in the surveyed DustII frame.
These dress the two rendered meshes. Structural solids remain in BuildDustII.
"""
def block(p,x,y,z,w,d,h,key,chip=2.):
    # Dressed stone. Cut corners and roll the two arrises back into the face.
    c=min(chip,w*.15,d*.15,h*.15)
    def loop(v,k):
        a,b=w/2-k,d/2-k
        return [p(x+i,y+j,z+v) for i,j in ((-a+c,-b),(a-c,-b),(a,-b+c),(a,b-c),
                (a-c,b),(-a+c,b),(-a,b-c),(-a,-b+c))]
    loops=[loop(-h/2,c),loop(-h/2+c,0),loop(h/2-c,0),loop(h/2,c)]
    fs=[tuple(reversed(range(8))),tuple(range(24,32))]
    for k in (0,8,16):
        fs.extend((k+i,k+(i+1)%8,k+(i+1)%8+8,k+i+8) for i in range(8))
    poly(sum(loops,[]),fs,key)

def joinery(p,x,y,z,r,key):
    # Eight-pointed star, with smaller pierced centre.
    for k in range(16):
        a,b=k*pi/8,(k+1)*pi/8
        def ray(t,n):return p(x+r*n*cos(t),y,z+r*n*sin(t))
        beam(ray(a,.66 if k%2 else 1),ray(b,1 if k%2 else .66),r*.115,r*.13,key)
    tube(p(x,y-2,z),p(x,y+3,z),.29*r,'Brass',8,.23*r)

def tympanum(p,t,v,sgn):
    # Interlocking cedar lattice set into the arched head above the double doors.
    def q(a,b,h):return p(a,v+sgn*b,h+5)
    for j in range(32):
        def panel(d):
            return [q(r*cos(a*pi/32),d,r*sin(a*pi/32)) for r,a in
                    ((3,j),(282,j),(282,j+1),(3,j+1))]
        prism(panel(0),panel(4),'Hide')
    for s in (-1,1):
        for k in range(-9,10):
            # Clip a diagonal to the semicircle, with a tenon under the rim.
            m=k*47.
            d=2*282**2-m*m
            if d<=0:continue
            a,b=(-m-sqrt(d))/2,(-m+sqrt(d))/2
            a=max(a,-m+1)
            if b-a>4:beam(q(s*a,9+s*2,a+m),q(s*b,9+s*2,b+m),7,6,'Planks')
    for row in range(1,6):
        for k in range(-5,6):
            x,z=k*47,row*47
            if x*x+z*z<243**2 and (k+row)%2==0:
                joinery(q,x,14,z,31,'Lime' if row%2 else 'Terra')
    t(0,v+sgn*12,6,575,36,16,'Planks')
    for i in range(33):
        a=pi*(i+.5)/33
        tube(q(291*cos(a),23,291*sin(a)),q(291*cos(a),29,291*sin(a)),4,'Brass',8)

def barrel():
    # A continuous elliptic vault sprung from masonry piers. The four solid
    # roof strips alternate with three open light wells from the collision plan.
    p,t=local(site(712,524,215),0)
    def section(a,d,h):
        return p((450+h)*cos(a),d,188+(318+h)*sin(a))
    def brick(a,b,start,end,r0,r1,m):
        def ring(y):return [section(i,y,h) for i,h in ((a,r0),(b,r0),(b,r1),(a,r1))]
        prism(ring(start),ring(end),m)
    rand=random.Random(661)
    for bay in range(7):
        start=(bay//2*34+(16 if bay%2 else 0))*13.5
        end=start+(243 if bay%2 else 216)
        for j in range(36):
            if bay%2 and 10<=j<26:continue
            a,b=pi*j/36,pi*(j+1)/36
            brick(a,b,start,end,1,19,'Stone')
            joints=[start,start+(25 if j%2 else 56),start+92,start+154,end]
            for u,v in zip(joints,joints[1:]):
                brick(a+.001,b-.001,u+.35,v-.35,rand.uniform(-1.2,.4),3,
                      'Ashlar' if rand.random()>.2 else 'Terra')
        if bay%2:
            for sign in (-1,1):
                t(sign*291,(start+end)/2,481,9,244,108,'Ashlar')
    for bay,u in enumerate((714,746,780,814,832)):
        d=(u-712)*13.5
        for j in range(31):
            brick((j+.011)*pi/31,(j+.989)*pi/31,d-25,d+25,-33-(j==15)*8,3,
                  'Terra' if j%6==2 else 'Ashlar')
        for sign in (-1,1):
            x=sign*437
            for i in range(5):
                block(p,x,d,18+i*36,54,64,35.7,'Ashlar',2.4)
            for z,w,dep,h in ((9,71,83,18),(153,63,74,8),(169,73,84,20),(185,81,93,10)):
                block(p,x,d,z,w,dep,h,'Calcine' if z==169 else 'Ashlar')
    # Shop recesses. Carved stone returns run back into the north and south walls.
    for u in (731,763,797):
        for side in (-1,1):
            p0,t0=local(site(u,490 if side==1 else 558,215),side*pi/2)
            lintel(lambda x,d,z:p0(x,30+d,z),t0,172,'Ashlar',155,56,19)
            for s in (-1,1):
                for i in range(4):block(p0,s*183,23,19+i*38,33,58,37.4,'Ashlar')
                block(p0,s*183,28,151,47,73,13,'Terra')

def corbel(p,x,y,z):
    # Scrolled brackets under the projecting window seats.
    for d,w,dep,h in [(0,57,86,13),(-14,49,74,14),(-29,42,56,16),(-48,34,34,25),(-68,26,25,13)]:
        block(p,x,y+dep/2,z+d,w,dep,h,'Ashlar' if d in (0,-29) else 'Terra')
    tube(p(x-22,y+39,z-29),p(x+22,y+39,z-29),16,'Ashlar',12)

def oriel(p,t,x,z,w,paint):
    for s in (-1,1):corbel(p,x+s*w*.33,2,z-106)
    block(p,x,40,z-93,w+32,102,18,'Calcine')
    t(x,35,z,w,78,175,'Planks')
    for j in range(3):
        k=x+(j-1)*w/3
        t(k,75,z+11,w/3-10,8,114,'Hide')
        for i in range(-3,4):
            u=k+i*(w/3-17)/7
            t(u,82,z+9,3.4,5,104,paint)
        for h in [-34,3,41]:t(k,85,z+h,w/3-9,6,3.8,'Planks')
        t(k,76,z-66,w/3-12,7,32,paint)
        joinery(p,k,81,z-66,14,'Lime')
    for h in (-86,-46,68,84):t(x,81,z+h,w+5,23,7,paint)
    for s in (-1,1):
        for j in range(4):t(x+s*w*.5,13+j*17,z,7,8,167,paint)
    block(p,x,39,z+97,w+45,139,12,'Planks')
    for i in range(int(w/13)+2):
        a=x-w/2-8+13*i
        tube(p(a,-4,z+117),p(a,113,z+96),6.1,paint,7,7.1)

def finials(t,w,h):
    count=max(2,round(w/98))
    for j in range(count):
        x=w*((j+.5)/count-.5)
        for k in range(4):
            t(x,0,h+14+16*k,57-11*k,43,16,'Ashlar')
        t(x,0,h+5,68,49,11,'Terra')

def lookout(u,v,z,w,h):
    # Square watchtower above the roofline with a secondary lantern and brass finial.
    at=site(u,v,z)
    for i in range(4):
        p,t=local(at,i*pi/2)
        t(0,w/2-24,h/2,w,48,h,'Terra')
        for x in (-w/2+23,w/2-23):
            t(x,w/2,h*.5,45,28,h,'Ashlar')
        for hh in (h-395,h-317,h-71,h-32,h):
            block(p,0,w/2,hh,w+49,63,23,'Calcine')
        for x in (-w*.28,0,w*.28):
            t(x,w*.5,h-221,77,11,140,'Hide')
            fen=lambda a,b,z:p(x+a,w/2+13+b,z)
            lintel(fen,t,38,'Ashlar',h-151,27,10)
            for s in (-1,1):t(x+s*47,w*.5+9,h-221,17,24,144,'Calcine')
            for k in range(-2,3):t(x+k*14,w/2+10,h-218,5,5,143,'Planks')
        finials(lambda x,y,z,a,b,c,m:t(x,w/2+y,z,a,b,c,m),w,h+6)
        t(0,w*.215,h+128,w*.50,33,256,'Ashlar')
        t(0,w*.25,h+154,72,5,121,'Hide')
        t(0,w*.25,h+251,w*.56,37,24,'Terra')
    head=at+up*(h+254)
    turned(head,[(0,w*.24),(32,w*.225),(69,w*.17),(92,w*.078),(99,12)],'Calcine',24)
    tube(head+up*96,head+up*206,6,'Brass',8,2)
    for j in range(3):bud(head+up*(111+29*j),17-j*4,'Brass')

def facade(p,t,w,h,paint,seed):
    # Stepped stucco repairs over the plinth, fluted drain pipe and wall saddles.
    r=random.Random(seed)
    n=int(w/48)
    for j in range(n):
        x=w*((j+.5)/n-.5)
        height=r.choice([24,25,30,31,51])
        block(p,x,1,height*.5,w/n-.8,9,height,'Ashlar' if j%4 else 'Terra',1.3)
    for s in (-1,1):
        x=s*(w*.5-19)
        for j in range(int(h/44)):
            block(p,x,2,22+j*44,37 if j%2 else 56,16,43.2,'Ashlar')
    x=w*.5-61
    tube(p(x,15,30),p(x,15,h-21),6.2,paint,12)
    tube(p(x,15,30),p(x,32,13),6.5,paint,12)
    for z in range(40,h,147):
        tube(p(x,15,z),p(x,15,z+7),8,'Ink',12)
        t(x,8,z+4,24,14,4,'Ink')
    tube(p(x,15,h-24),p(x,15,h+2),7,paint,12,18)
    for j in range(2):
        cable(p(-w*.5,37,h-83-j*15),p(w*.5,40,h-122-j*9),41+12*j)
    t(x-27,19,h-151,43,30,62,'Slate')
    for j in range(4):t(x-27,36,h-170+j*6,28,3,2,'Ink')
    t(x-27,37,h-138,24,4,16,'Hide')
    for j in range(3):t(x-32+6*j,40,h-137,2,3,8,'Ivory')

def sanctuary(p,t,w,h):
    # Closed carved gateway anchoring the end of the vista.
    r=min(175,w*.29)
    center=292
    for i in range(22):
        x=(i-10.5)*r/11
        high=center+sqrt(r*r-x*x)
        block(p,x,8,high*.5,r/11-.7,17,high,'Planks',1.2)
    for j in range(4):
        lintel(lambda x,y,z:p(x,24+y,z),t,r+23*j,'Terra' if j==2 else 'Ashlar',center,38-j*4,33)
    for s in (-1,1):
        for j in range(7):
            block(p,s*(r+43),20,(j+.5)*center/7,86,54,center/7-.65,'Ashlar',2.8)
        for z in (32,130,229,297,361):
            a=(r-9 if z<297 else sqrt(r*r-(z+8-center)**2))-5
            t(s*(a/2+4),18,z,a,5,10,'Ink')
            for k in range(5):
                x=s*(10+k*(a-15)/4)
                tube(p(x,20,z),p(x,24,z),2,'Brass',8,1)
        t(s*8,18,164,9,7,328,'Planks')
        joinery(p,s*37,24,164,22,'Brass')
        for j in range(22):
            def pt(i):return p(s*37+14*cos(tau*i/22),32,154+14*sin(tau*i/22))
            tube(pt(j),pt(j+1),2.4,'Brass',6)
        block(p,s*(r+55),18,center-7,133,83,21,'Calcine')
        lantern(p,s*(r+104),337)
    for j in range(33):
        a=(j+.5)*pi/33
        joinery(p,(r+56)*cos(a),43,center+(r+56)*sin(a),16,'Lime')
    for z,d in [(h-85,17),(h-24,25),(h-6,37)]:
        block(p,0,d/2,z,w,d,13,'Ashlar')
    n=int(w/43)
    for j in range(n):block(p,w*((j+.5)/n-.5),10,h-48,19,34,35,'Terra')
    finials(t,w,h)

def dish(p,t,x,z,a):
    # A shallow spun reflector with a tripod feed on a wall-mounted elbow.
    origin=p(x,-49,z+94)
    unit=Q(up,a)@V((.77,0,.638))
    lateral=unit.cross(up).normalized()
    vertical=lateral.cross(unit)
    def point(r,b):
        return origin+(lateral*cos(b)+vertical*sin(b))*r+unit*(r*r/230)
    tube(p(x,-49,z-42),origin,4,'Slate',9)
    for j in range(22):
        a,b=tau*j/22,tau*(j+1)/22
        for k in range(3):
            r=1+19*k
            pts=[point(t,u) for t,u in ((r,a),(r+19,a),(r+19,b),(r,b))]
            prism(pts,[q-unit*2.5 for q in pts],'Calcine')
        tube(point(58,a),point(58,b),1.7,'Slate',6)
        if j in (1,10,17):tube(point(53,a),origin+unit*66,1.2,'Slate',6)
    tube(origin+unit*57,origin+unit*69,6,'Hide',8)

def condenser(p,t,x,z):
    block(p,x,20,z,92,49,65,'Calcine')
    tube(p(x-13,45,z),p(x-13,49,z),26,'Hide',24)
    for j in range(6):
        radius=5+4*j
        for k in range(12):
            def at(i):return p(x-13+radius*cos(i*pi/6),50,z+radius*sin(i*pi/6))
            tube(at(k),at(k+1),.76,'Slate',5)
    for s in (-1,1):
        t(x+29*s,23,z-36,5,55,6,'Slate')
        beam(p(x+29*s,0,z-69),p(x+29*s,41,z-38),5,5,'Slate')
    for j in range(9):t(x+29,46,z-22+j*4,17,5,1.6,'Stone')
    cable(p(x-44,25,z-16),p(x-113,4,z+38),62)

def medina():
    # Southwest pit, fountain court, outer Long and the return at the A ramp.
    for u,v,z,a,w,h in [(902,694,-32,-pi/2,975,952),
                          (210,402,220,-pi/2,675,730),(661,527,215,0,726,1030),(592,984,435,-pi/2,730,675),
                          (949,662,-32,pi,715,1042)]:
        p,t=local(site(u,v,z),a)
        sanctuary(p,t,w,h)
    # Height-specific fronts avoid sinking the upper windows into the roofs.
    for i,(u,v,z,a,w,h) in enumerate([
            (846,416,215,0,1820,905),(917,411,215,pi,1240,785),
            (705,135,495,pi/2,1410,615),(854,57,495,pi/2,1940,671),
            (48,267,220,0,1388,830),(548,557,345,pi,1610,900),
            (784,714,215,-pi/2,1020,759),(68,712,220,0,1390,880),
            (949,534,215,pi,1020,795),(203,96,220,pi/2,1020,780),(956,249,215,pi/2,615,780),
            (661,548,215,0,1390,865),(932,97,495,pi,1000,698),
            (670,368,495,pi,1370,705),(506,984,435,-pi/2,1760,675)]):
        p,t=local(site(u,v,z),a)
        facade(p,t,w,h,'Verdigris' if i%3==1 else 'Slate',u+v)
    for i,(u,v,z,a) in enumerate([
            (846,351,792,0),(846,438,766,0),(917,399,770,pi),
            (747,135,927,pi/2),(48,266,762,0),(548,508,913,pi),
            (661,584,719,0),(949,521,746,pi),(810,714,773,-pi/2),
            (670,354,928,pi),(201,96,741,pi/2),(932,122,954,pi),
            (320,861,767,pi),(967,288,759,pi),(949,249,760,pi/2)]):
        p,t=local(site(u,v,z),a)
        oriel(p,t,0,0,242 if i%3 else 292,'Verdigris' if i%2 else 'Planks')
    for i,(u,v,z,w,h) in enumerate([(875,20,840,415,1490),(924,746,630,435,1780),
                 (24,354,835,429,1250),(628,457,910,390,1340),(368,760,980,391,1140)]):
        lookout(u,v,z,w,h)


def street_map(rows):
    # Two texels per survey unit. R encodes the local walking surface, G the
    # clearance to fixed walls and cover. B and A carry two scales of erosion.
    import struct
    n=2048
    spacing=13.5/2
    axis=(np.arange(n,dtype=np.float32)+.5-n/2)*spacing
    nearest=np.full((n,n),1e4,np.float32)
    height=np.zeros_like(nearest)
    edge=np.full_like(nearest,350)
    for k,solid,x,y,z,l,b,h,i,j,t,r,*_ in rows:
        floor=k in ('FortFloor','FortSteps','FortBank')
        if not floor and k not in ('FortWall','FortSupport','FortRail','FortCrate','FortKeyCrate'):continue
        rotation=Q((r,i,j,t)).to_matrix()
        extent=.5*sqrt(l*l+b*b)+(120 if floor else 350)
        x0,x1=axis.searchsorted([x-extent,x+extent])
        y0,y1=axis.searchsorted([y-extent,y+extent])
        region=np.s_[y0:y1,x0:x1]
        X,Y=axis[None,x0:x1]-x,axis[y0:y1,None]-y
        # Project the top plane on the road normal before rotating to the slab.
        z0=z+(.5*h-rotation[0][2]*X-rotation[1][2]*Y)/rotation[2][2]
        def offset(i):
            return abs(X*rotation[0][i]+Y*rotation[1][i]+(z0-z)*rotation[2][i])
        d=np.hypot(np.maximum(0,offset(0)-.5*l),np.maximum(0,offset(1)-.5*b))
        if floor:
            chosen=d<nearest[region]
            height[region][chosen]=z0[chosen]
            nearest[region][chosen]=d[chosen]
        else:
            np.minimum(d,edge[region],out=edge[region])
    # Tileable fractal stain and finer vertical run-off, using a fixed seed.
    rng=np.random.default_rng(2937)
    def field(sx,sy):
        g=rng.standard_normal((sy,sx),dtype=np.float32)
        def uv(scale):
            a=np.arange(n,dtype=np.float32)*(scale/n)
            i=a.astype(np.int32)
            f=a-i
            return i,(i+1)%scale,(f*f*(3-2*f)).astype(np.float32)
        i,j,u=uv(sx)
        a,b,v=uv(sy)
        row=g[:,i]*(1-u)+g[:,j]*u
        return row[a]*(1-v[:,None])+row[b]*v[:,None]
    wear=sum(field(2**i,2**i)*.108*.85**(i-3) for i in range(3,11))+.5
    runs=sum(field(2**i,2**(i-4))*.086 for i in range(5,11))+.5
    rgba=np.stack((wear,edge/350,(height+100)/650,runs),axis=-1)
    header=struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,n,n,32,40)
    (out/'T_Riad_Street.tga').write_bytes(header+np.rint(255*np.clip(rgba,0,1)).astype('B').tobytes())

def gutters():
    # Narrow, broken joints and chipped curbing follow the actual incline.
    r=random.Random('street margin')
    for u,v,z,a,n,rise in [(932,136,495,pi,16,-280),(932,58,495,pi,13,0),
            (949,495,215,pi,11,0),(778,57,495,pi/2,4,0),
            (833,558,215,-pi/2,20,0),
            (48,348,220,0,4,0),(155,96,220,pi/2,2,0),
            (712,490,215,pi/2,20,0),
            (661,633,215,0,21,0)]:
        p,t=local(site(u,v,z),a)
        def ground(x,y,h):return p(x,y,h+x*rise/(n*81))
        for j in range(n):
            x=j*81+40.5
            block(ground,x,43,.2,80,86,4.9,'Pavers' if j%3 else 'Ashlar',1.35)
            block(ground,x,96,.7,79.5,19,6.4,'Ashlar' if j%5 else 'Terra',2.)
            if j%9==5:
                block(ground,x,122,.15,60,28,1.5,'Hide',.6)
                for k in range(-4,5):block(ground,x+6*k,122,1,3,28,1.3,'Slate',.4)
            for k in range(r.choice((1,2,7,14))):
                size=r.uniform(1.1,6.6)
                dx=x+r.uniform(-39,39)
                dy=109+r.expovariate(.022)
                f=ground(dx,dy,0)
                rim=[ground(dx+size*cos(b),dy+.61*size*sin(b),-.3) for b in (0,1.4,2.7,4,5.4)]
                prism(rim,[f+(pt-f)*r.uniform(.44,.86)+up*r.uniform(1,3.5) for pt in rim],r.choice(('Terra','Ashlar','Stone')))
