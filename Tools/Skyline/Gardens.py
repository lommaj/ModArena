"""Street gardens for Dust II. Loaded by Scenes.py with the Riad primitives.
All axes here are in Unreal centimetres after site(). Keep the planting at
wall returns and in the air above the play space. No gameplay collision."""
botany=random.Random('DustII • gardens')
up=V((0,0,1))

def glazes():
    color('Enamel',(.56,.046,.024),.31,.265)
    color('Lagoon',(.026,.235,.21),.29,.28)
    color('Hide',(.079,.038,.021),.02,.59)
    for name,rgb in [('Sage',(.215,.41,.268)),('Citrus',(.34,.48,.065)),
                     ('Clay',(.58,.184,.083)),('Petal',(.96,.105,.28)),
                     ('Tangerine',(.985,.225,.012)),('Cobalt',(.021,.08,.255))]:
        color(name,rgb,0,.36 if name=='Cobalt' else .68)

def radial(a):
    return V((cos(a),sin(a),0))

def turned(o,profile,mat,n=24):
    # Cross section from the foot, over the lip and down the inside.
    pts=[o+up*z+r*radial(i*tau/n) for z,r in profile for i in range(n)]
    fs=[tuple(reversed(range(n))),tuple(range(len(pts)-n,len(pts)))]
    for i in range(len(profile)-1):
        for j in range(n):
            a,b=i*n+j,i*n+(j+1)%n
            fs.append((a,b,b+n,a+n))
    poly(pts,fs,mat)

def bud(o,r,m):
    # Split ridges catch light from both sides on the base material.
    poly([o-up*r,o+up*r]+[o+radial(i*pi/2)*r for i in range(4)],
        [(k,2+i,2+(i+1)%4) for k in (0,1) for i in range(4)],m)

def leaf(a,b,w,m,twist=0):
    d=b-a
    side=Q(d.normalized(),twist)@V((-d.y,d.x,0)).normalized()
    crest=V(d).cross(side).normalized()
    mid=a+d*.48+crest*w*.36
    poly([a,b,mid-side*w,mid+side*w,mid+crest*w*.48,mid-crest*w*.32],
         [(j,k,i) for j in (0,1) for k in (2,3) for i in (4,5)],m)

def urn(o,h,m):
    turned(o,[(h*z,h*r) for z,r in [(0,.245),(.06,.25),(.12,.236),(.32,.348),
        (.54,.408),(.66,.401),(.78,.345),(.88,.282),(.935,.29),(.96,.323),
        (1,.32),(1,.27),(.92,.25),(.74,.279)]],m)
    for z,r,w,c in [(.08,.254,.034,'Oxide'),(.526,.41,.039,'Ivory'),(.612,.41,.024,'Ivory'),
                    (.80,.343,.037,'Verdigris'),(.956,.328,.028,'Ivory')]:
        tube(o+up*z*h,o+up*(z+w)*h,r*h,c,24)
    tube(o+up*h*.773,o+up*h*.924,.255*h,'Ink',16)
    return o+up*h*.91

def aloe(o,h):
    # A spiral rosette, each blade with a keel and a recurved outer tip.
    for i in range(29):
        a=i*2.39996
        t=(i+.1)/29
        along,side=radial(a),radial(a+pi/2)
        length=h*botany.uniform(.79,1.13)
        rings=[]
        for v,w in ((0,.043),(.3,.1),(.66,.075),(.88,.034)):
            c=o+length*(along*((.16+.79*t)*v)+up*(v*(1.2-.15*t)-v*v*.98*t))
            rings.extend([c+length*w*q for q in (-side,up*.25,side,-up*.44)])
        tip=o+length*(along*(.16+.79*t)+up*(1.2-1.13*t))
        fs=[(0,1,2,3)]
        for k in range(3):
            for j in range(4):
                p,q=k*4+j,k*4+(j+1)%4
                fs.append((p,q,q+4,p+4))
        fs.extend((12+j,12+(j+1)%4,16) for j in range(4))
        poly(rings+[tip],fs,botany.choice(['Sage','Sage','Verdigris','Leaf']))

def marigolds(o):
    for j in range(18):
        a=j*2.4
        end=o+radial(a)*botany.uniform(14,39)+up*botany.uniform(26,55)
        tube(o,end,1,'Leaf',5,.65)
        for k in range(5):
            b=o.lerp(end,.2+k*.13)
            leaf(b,b+radial(a+k*2.4)*19+up*7,5,'Pine' if k%2 else 'Leaf')
        for k in range(6):
            leaf(end,end+radial(k*pi/3)*9+up*4,3.7,'Marigold')
        bud(end+up*3,3,'Tangerine')

def lemon(o):
    # Crooked trunk, forked scaffold branches and loose clumps of leaves.
    R=botany
    knee=o+V((6,-4,67))
    fork=o+V((-1,8,109))
    tube(o,knee,6,'Planks',10,4.5)
    tube(knee,fork,5,'Planks',9,4)
    for j in range(9):
        a=j*2.4
        start=knee.lerp(fork,j/9)
        elbow=start+radial(a)*R.uniform(20,43)+up*R.uniform(16,45)
        tube(start,elbow,3.4,'Planks',7,2)
        for side in (-1,1):
            end=elbow+radial(a+.65*side)*R.uniform(18,42)+up*R.uniform(12,48)
            tube(elbow,end,2,'Planks',6,1)
            for k in range(4):
                sprout=end+radial(a+1.57*k)*R.uniform(14,31)+up*R.uniform(-18,29)
                tube(end,sprout,1.2,'Olive',5,.6)
                for n in range(9):
                    b=end.lerp(sprout,.15+.1*n)
                    e=b+radial(n*2.4+a)*R.uniform(14,27)+up*R.uniform(-14,17)
                    leaf(b,e,R.uniform(4,8),R.choice(['Leaf','Pine','Leaf','Citrus','Olive']),R.uniform(-1,1))
            if R.random()<.84:
                turned(end-up*8,[(-5,2),(-3,4.8),(0,5.6),(4,4),(5,2)],'Tangerine',8)

def palm(u,v,base,h):
    R=botany
    foot=site(u,v,base)
    a=R.random()*tau
    def trunk(t):return foot+radial(a)*(76*t*t+31*sin(t*pi))+up*h*t
    for j in range(32):
        r=24-9*j/32+9*(j/32)**7
        tube(trunk(j/32),trunk((j+1)/32),r,'Planks',9,r+3.5)
    for j in range(22):
        a0=j*2.4
        axis,tan=radial(a0),radial(a0+pi/2)
        t=(j+.5)/22
        root=trunk(1)-up*56*t
        length=R.uniform(320,420)
        def stem(q):
            return root+length*(axis*q*(.39+.62*sin(2.6*t))+up*q*(1.46-1.46*t-.84*q))
        for k in range(6):
            tube(stem(k/6),stem((k+1)/6),6-k*.8,'Olive',5,5.2-k*.8)
        for k in range(18):
            q=(k+2)/20
            for s in (-1,1):
                span=R.uniform(58,90)*(.4+.6*sin(q*pi))
                b=stem(q)
                e=b+tan*s*span+axis*R.uniform(36,73)-up*(span*t*.64+q*36)
                leaf(b,e,8+6*sin(q*pi),R.choice(['Pine','Leaf','Olive'] if t>.6 else ['Leaf','Olive','Citrus']),s*.47)


def cascade(p,x,y,z,length,flowers=True):
    # Vines originate in a hidden trough behind the parapet and spill over it.
    R=botany
    for j in range(12):
        dx=x+(j-5.5)*18+R.uniform(-8,8)
        dz=R.uniform(.26,1)*length
        lean=R.uniform(-53,53)
        prev=p(dx,y-16,z-6)
        for k in range(10):
            t=k/9
            curr=p(dx+lean*t+9*sin(j+k),y+18+24*sin(t*pi)+R.uniform(-6,6),z+19-t*dz)
            tube(prev,curr,1.55,'Pine',5,1.15)
            for n in range(5):
                a=2.4*n+j+k
                origin=prev.lerp(curr,.2*n)
                tip=origin+radial(a)*R.uniform(19,38)+up*R.uniform(-21,16)
                leaf(origin,tip,R.uniform(7,13),R.choice(['Leaf','Pine','Pine','Olive']),R.uniform(-1,1))
                if flowers and n==1 and R.random()<.55:
                    for d in range(4):
                        end=tip+radial(d*1.57+n)*R.uniform(11,20)+up*R.uniform(-11,9)
                        leaf(tip,end,8,'Petal' if d==2 else 'Bougainvillea',d*.71)
                    bud(tip,4,'Ivory')
            prev=curr

def lantern(p,x,h):
    # Wall bracket and a pierced, hexagonal brass lantern.
    beam(p(x,0,h),p(x,71,h),5,6,'Ink')
    beam(p(x,1,h-38),p(x,53,h),4,4,'Ink')
    o=p(x,62,h)
    turned(o,[(-99,2),(-86,7),(-76,19),(-71,19),(-68,13),(-35,13),
              (-32,21),(-29,20),(-16,6),(-9,3),(0,3)],'Brass',6)
    tube(o-up*70,o-up*33,16,'Windows',6)
    for i in range(6):
        a=o+radial(i*tau/6)*16
        tube(a-up*73,a-up*31,1.8,'Ink',5)
    for z in (-62,-41):
        tube(o+up*z,o+up*(z+3),16.8,'Brass',6)

def shade(p,t,width,h,cloth):
    # Seamed cloth, battened to the plaster, tensioned along the front.
    t(0,16,h,width+19,24,19,'Planks')
    t(0,169,h-85,width+16,9,9,'Brass')
    for sign in (-1,1):
        x=(width/2-9)*sign
        beam(p(x,0,h-168),p(x,169,h-85),8,8,'Ink')
        beam(p(x,0,h),p(x,169,h-85),6,8,'Ink')
    n=round(width/37)
    w=width/n
    for i in range(n):
        x=(i-n*.5)*w
        m='Flax' if i%2 else cloth
        def section(u):
            return [p(u,16+f*164,h+7-f*85-19*sin(f*pi)) for f in (0,.25,.5,.75,1)]
        a,b=section(x),section(x+w)
        for j in range(4):
            pts=[a[j],a[j+1],b[j+1],b[j]]
            prism(pts,[v-up*3 for v in pts],m)
        def fringe(y):
            return [p(x,y,h-78),p(x+w,y,h-78)]+[
                p(x+w*(1+cos(j*pi/8))*.5,y,h-96-16*sin(j*pi/8)) for j in range(9)]
        prism(fringe(180),fringe(183),m)
    for sign in (-1,1):lantern(p,(width*.5+28)*sign,h-17)

def fountain():
    # The B court has a tiled wall fountain with a sunburst inlaid in the arch.
    p,t=local(site(48,237,220),0)
    t(0,7,101,258,16,202,'Calcine')
    t(0,17,113,222,9,176,'Cobalt')
    for u in range(-6,7):
        for j in range(8):
            a=u*16
            b=j*16+71
            c='Sage' if (u+j)%2 else 'Verdigris'
            tile=[p(a+8*cos(i*pi/2),22,b+8*sin(i*pi/2)) for i in range(4)]
            prism(tile,[q+V((0,3,0)) for q in tile],c)
    for sign in (-1,1):
        t(123*sign,20,101,25,38,202,'Ashlar')
        t(123*sign,24,194,38,46,18,'Ivory')
        t(123*sign,24,43,38,46,86,'Terra')
        lantern(p,161*sign,292)
    def center(a,b,h):return p(a,22+b,h)
    lintel(center,t,109,'Calcine',202,39,23)
    for j in range(32):
        def fan(y):
            return [p(r*cos(a),y,202+r*sin(a)) for r,a in
                [(4,j*pi/32),(109,j*pi/32),(109,(j+1)*pi/32),(4,(j+1)*pi/32)]]
        prism(fan(4),fan(22),'Verdigris' if j%2 else 'Cobalt')
    for i in range(24):
        a=i*pi/12
        def point(r,d=0):return p(r*cos(a+d),27,196+r*sin(a+d))
        wedge=[point(10),point(43,-pi/24),point(79 if i%2 else 60),point(43,pi/24)]
        prism(wedge,[q+V((0,3,0)) for q in wedge],'Ivory' if i%2 else 'Marigold')
    for x in (-61,0,61):
        tube(p(x,23,116),p(x,31,116),17,'Brass',12,10)
        tube(p(x,28,116),p(x,54,116),4,'Brass',10)
        tube(p(x,54,116),p(x,54,109),4,'Brass',10)
        tube(p(x,54,109),p(x,54,54),1.15,'Glass',6)
        arc(p(x,54,55),10,.7,.7,'Bone',n=16)
    t(0,34,26,216,63,52,'Terra')
    t(0,43,53,217,52,3,'Glass')
    t(0,69,44,220,11,33,'Cobalt')
    t(0,69,61,226,18,6,'Calcine')
    for sign in (-1,1):t(108*sign,39,61,10,54,6,'Calcine')

def gardens():
    fountain()
    for u,v,z,yaw,width,h,m in [
            (703,135,495,pi/2,491,396,'Verdigris'),
            (846,381,215,0,388,398,'Verdigris'),
            (787,714,215,-pi/2,448,409,'Cobalt'),
            (548,554,345,pi,395,392,'Madder'),
            (206,96,220,pi/2,408,413,'Verdigris'),
            (68,714,220,0,468,401,'Madder'),
            (482,984,435,-pi/2,501,418,'Verdigris')]:
        p,t=local(site(u,v,z),yaw)
        shade(p,t,width,h,m)

    for u,v,z,a in [(740,141,495,pi/2),(542,554,345,pi),(224,102,220,pi/2),
                     (852,384,215,0),(74,714,220,0)]:
        p,t=local(site(u,v,z),a)
        table=stock('Table',p(0,0,26),a)
        stock('Kettle',p(0,0,69),a,table)
        for k in range(6):
            b=(k+.5)*tau/6
            stock('Cup',p(29*cos(b),29*sin(b),57),a,table)
        stock('RedSeat',p(72,0,20),a)
        stock('TealSeat',p(-72,0,20),a)

def planting():
    # The highest density leaves are clustered and culled by Nanite.
    trellises()
    # Plant groupings at dead-end corners and against masonry only.
    for u,v,z,yaw,tree in [
            (624,135,495,pi/2,True),(679,135,495,pi/2,False),
            (754,135,495,pi/2,True),(792,57,495,pi/2,False),
            (837,57,495,pi/2,False),(896,57,495,pi/2,True),
            (776,72,495,0,True),(967,311,215,pi,True),
            (932,80,495,pi,True),(932,127,495,pi,False),
            (967,336,215,pi,False),(846,357,215,0,False),
            (917,463,215,pi,True),(917,398,215,pi,False),
            (949,555,215,pi,False),(949,673,-32,pi,True),
            (797,600,215,pi/2,False),(719,600,215,pi/2,True),
            (661,516,215,0,False),(548,598,345,pi,False),
            (646,895,435,pi,True),(420,877,435,0,False),
            (68,668,220,0,True),(258,738,220,pi,False),
            (48,220,220,0,False),(48,257,220,0,True),
            (172,96,220,pi/2,True),(246,118,220,pi,False),
            (73,24,302,pi/2,False),(48,330,220,0,False),
            (435,149,-50,pi/2,False),(540,295,-50,-pi/2,False)]:
        p,t=local(site(u,v,z),yaw)
        stock('Tree' if tree else 'Cactus',p(0,42,37 if tree else 35),yaw)
        stock('Flowers',p(58,44,22),yaw)
        if (u+v)%4!=2:stock('Jug',p(-54,35,29),yaw)
        for j in range(8):
            x=botany.choice([-1,1])*botany.uniform(64,137)
            base=p(x,botany.uniform(8,26),0)
            for k in range(13):
                d=radial(k*2.4)*botany.uniform(5,26)
                leaf(base,base+d+up*botany.uniform(11,41),botany.uniform(1.2,3.5),
                     botany.choice(['Olive','Leaf','Citrus','Pine']))
    # Slivers of greenery at the sun slots. Nothing crosses the firing line.
    for u,v,yaw in [(736,505,pi/2),(769,548,-pi/2),(803,505,pi/2),
                    (157,473,pi/2),(255,530,-pi/2)]:
        p,t=local(site(u,v,820 if u>700 else 774),yaw)
        if u<300:
            # The tunnel openings have a higher wall behind them.
            t(0,15,-14,222,49,30,'Terra')
        cascade(p,0,17 if u<300 else 0,0,190,False)
    for u,v,z,yaw in [(657,135,495,pi/2),(661,572,215,0),(786,490,215,pi/2),
            (794,558,215,-pi/2),(846,426,215,0),(967,294,215,pi),
            (613,181,495,0),(48,321,220,0),(148,435,220,pi),
            (258,655,220,pi),(437,609,345,0),(670,429,345,pi)]:
        p,t=local(site(u,v,z),yaw)
        lantern(p,0,311)

def window_garden(p,t,x,balcony):
    depth=131 if balcony else 43
    t(x,depth,426,225,58,36,'Clay')
    t(x,depth,443,233,63,8,'Ivory')
    for s in (-1,1):
        beam(p(x+s*80,3,348),p(x+s*80,depth+17,412),9,9,'Ink')
    cascade(p,x,depth+27,451,botany.uniform(128,252))


def arbor(p,t,width,z):
    # Cantilevered cedar pergola with ceramic end caps and trailing vines.
    t(0,13,z,width+25,27,26,'Planks')
    t(0,139,z,width+37,19,21,'Planks')
    t(0,151,z,width+44,6,8,'Verdigris')
    for sign in (-1,1):
        x=sign*(width*.5-36)
        t(x,10,z-61,20,19,122,'Planks')
        beam(p(x,18,z-106),p(x,139,z),14,14,'Planks')
        t(x,21,z-105,32,32,14,'Ivory')
    for i in range(17):
        x=width*(i/16-.5)
        t(x,88,z+16,13,179,15,'Planks')
        t(x,176,z+16,15,8,17,'Verdigris')
        t(x,180,z+16,8,5,9,'Ivory')
    for sign in (-1,1):
        t(sign*width*.29,135,z+43,225,57,39,'Clay')
        cascade(p,sign*width*.29,168,z+61,182 if sign==1 else 123)

def trellises():
    for u,v,z,a,w in [(48,237,615,0,475),(776,94,920,0,541),
            (967,327,611,pi,594),(661,522,630,0,532),
            (258,651,617,pi,544),(420,871,846,0,573)]:
        p,t=local(site(u,v,z),a)
        arbor(p,t,w,0)
