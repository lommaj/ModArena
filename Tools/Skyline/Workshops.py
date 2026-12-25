"""Street furniture built against surveyed cover, carrying real market stock."""
def canvas(p,w,d,h,phase):
    # Tarp draped over one end, short on the front, with scalloped gravity folds.
    def at(i,j):
        u=i/28
        v=j/12
        drop=(.23+.04*sin(tau*v+phase)+.016*sin(17*v))*h
        t=max(0,(j-12)/5)
        k=.7*sin(37*u+2*sin(11*v))+1.35*sin(17*u-v)
        x=(u-.5)*(w-8)+5*sin(5*v+phase)
        y=d*(-.33+.83*min(v,1))
        y+=5*sin(9*u+phase)*max(0,1-v)+t*(7+2*k)+4*min(v,1)
        z=h/2+4.4+k*.64+.7*sin(6*v+3*u)-t*(drop+6.3*sin(12*u+phase)+3*sin(32*u))
        return p(x,y,z)
    for j in range(17):
        for i in range(28):
            f=[at(i,j),at(i+1,j),at(i+1,j+1),at(i,j+1)]
            dr=(p(0,-1,0)-p(0,0,0)) if j>=12 else -up
            prism(f,[a+dr*1.3 for a in f],'Flax')
            if j==16:tube(f[3],f[2],1.3,'Lime',5)
            if i in (2,25):tube(f[0]+up*.64,f[3]+up*.64,.97,'Sienna',5)

def freight(x,y,z,w,d,h,yaw):
    u,v=round(512+y/13.5),round(512-x/13.5)
    variant=(u+3*v+int(h))%4
    marine=(u,v) in [(703,207),(763,611),(108,61)]
    covered=(u,v) in [(724,207),(746,207),(763,629),(143,228),(939,515),(810,690),(921,338)]
    p,t=local((x,y,z),yaw)
    timber='BluePine' if marine else 'Packing'
    block(p,0,0,4,w-11,d-11,h-15,'Planks',2.)
    for k in (-1,0,1):
        block(p,k*w*.39,0,6-h/2,23,d,12,'Packing',.8)
    for sign in (-1,1):
        block(p,0,sign*(d/2-7),7-h/2,w-6,14,9,'Packing',1)
    for i in range(4):
        a,b=(w,d) if i%2==0 else (d,w)
        p,t=local((x,y,z),yaw+i*pi/2)
        f=b/2
        for side in (-1,1):
            # Posts fit between the header and foot rail. At a crate corner
            # the end rail butts into the other face behind the iron straps.
            block(p,side*(a/2-7),f-4,5,13,11,h-38.4,timber,1.2)
            block(p,0,f-4,5+side*(h/2-12),a-(19.4 if i%2 else 0),11,14,timber,1.2)
            for level in [-1,1]:
                high=5+level*(h/2-16)
                block(p,side*(a/2-16),f+3,high,31,4,17,'Slate' if marine else 'Stone',1.)
                for off in (7,22):
                    tube(p(side*(a/2-off),f+5,high),p(side*(a/2-off),f+7,high),1.75,'Ink',7)
        if marine:
            # Ribbed blue painted *timber* with two hinged leaves. Same
            # shoot-through behaviour as the other shipping cases.
            n=2*round((a-26)/31)
            step=(a-26)/n
            for k in range(n):
                q=(k+.5-n*.5)*step
                t(q,f-3,5,step-.6,6,h-37,timber)
                block(p,q+step*.35,f,5,step*.27,6,h-38,timber,1.)
            if i%2==0:
                t(0,f+2,5,4,5,h-37,'Ink')
                for sign in [-1,1]:
                    u0=sign*a*.159
                    tube(p(u0,f+6,22-h*.5),p(u0,f+6,h*.5-10),2.15,'Titanium',9)
                    for hh in (-.25,.24):
                        block(p,u0,f+6,hh*h+5,12,8,6,'Stone',.9)
                        t(sign*(a/2-17),f+5,hh*h,26,5,7,'Slate')
                    t(u0-sign*13,f+9,-h*.12,29,6,4,'Titanium')
        else:
            n=max(4,round((h-38)/15))
            step=(h-38)/n
            for k in range(n):
                high=5+(k+.5-n*.5)*step
                block(p,0,f-3,high,a-26,6,step-.8,timber,1.2)
            for sign in (-1,1):
                for k in range(5):
                    zz=5+(k-2)*(h-49)/4
                    tube(p(sign*(a/2-7),f+1,zz),p(sign*(a/2-7),f+3,zz),1.45,'Ink',7)
            if variant!=1:
                run=1 if (i+variant)%2 else -1
                beam(p(-a*.44,f+3,5-run*(h/2-19)),p(a*.44,f+3,5+run*(h/2-19)),6,14,'Packing')
                if variant==3:
                    beam(p(-a*.44,f+8,5+run*(h/2-19)),p(a*.44,f+8,5-run*(h/2-19)),5,11,'Planks')
            if variant<3:
                for s in (-1,1):t(s*a*.307,f+7,5,5,2,h-10,'Stone' if variant else 'Planks')
    p,t=local((x,y,z),yaw)
    for k in range(10):t(w*((k+.5)/10-.5),0,h/2-2,w/10-.9,d-6,4,timber)
    for s in (-1,1):t(0,d*.325*s,h/2+1,w-6,5,2,'Stone')
    if covered:canvas(p,w,d,h,v*.12)

def shelving(p,t,x,length,height,levels):
    for s in (-1,1):
        block(p,x+s*(length/2-5),29,height/2,10,42,height,'Planks',.95)
    for j in range(9):
        t(x+length*((j+.5)/9-.5),3,height/2,length/9-.9,5,height,'Planks')
    for h in levels:
        block(p,x,32,h-3,length,55,6,'Packing',.9)
        t(x,57,h-8,length,5,7,'Planks')
        for s in (-1,1):
            tube(p(x+s*(length/2-5),57,h-8),p(x+s*(length/2-5),61,h-8),1.9,'Ink',6)

def bundle(p,t,x,y,z,w,salt):
    # Staggered folded blankets with a rolled selvage and loose threads.
    for i in range(4):
        q=z+5+i*9
        m=['Kilim','Sienna','Flax','Kilim'][(i+salt)%4]
        shift=3*sin(i*2.59+salt)
        block(p,x+shift,y,q,w-abs(shift),37,9,m,3.)
        tube(p(x+shift-w/2,y+16,q),p(x+shift+w/2,y+16,q),4.25,m,10)
        for j in range(11):
            a=x+(j-5)*(w-8)/11+shift
            tube(p(a,y+20,q),p(a+1,y+21,q-5-2*sin(j)),.45,'Lime',4)

def hanging(p,x,y,z,h):
    for j in range(3):
        tube(p(x,y,z),p(x+20*cos(j*tau/3),y+20*sin(j*tau/3),z-h),1.1,'Lime',5)
    o=p(x,y,z-h-23)
    turned(o,[(0,14),(5,15),(23,21),(24,18),(8,14)],'Packing',16)
    for j in range(7):arc(o+up*(3+j*3.4),14.9+j,2.3,2.8,'Lime' if j!=4 else 'Oxide',n=18)

def recess(u,v,angle,style):
    # Stall backs are off the route. All loose pottery and produce uses the
    # same impact handlers as the market carts. z is the surveyed shop floor.
    p,t=local(site(u,v,215),angle)
    shelves=[14,87,159,230]
    shelving(p,t,-49,170,235,shelves)
    for j,h in enumerate(shelves[:-1]):
        if (j+style)%3==0:
            bundle(p,t,-79,35,h,72,style+j)
            stock('Jug',p(1,31,h+29),angle)
        elif (j+style)%3==1:
            for k in range(3):stock('Jug',p(-103+53*k,32,h+29),angle)
        else:
            stock('Hamper',p(-97,30,h+27),angle)
            for k in range(3):stock('Bottle',p(-46+21*k,30,h+15),angle)
    for j in range(3):
        stock('Roll',p(56+27*j,26+6*(j%2),60),angle)
    for j,key in enumerate(['Sumac','Spice','Hamper','Jug']):
        stock(key,p(-103+j*55,97,[31,31,27,29][j]),angle)
    t(0,45,268,298,19,18,'Planks')
    hanging(p,76,47,262,58)
    hanging(p,125,47,262,33)

def stall(u,v,z,angle,style,width=305):
    p,t=local(site(u,v,z),angle)
    shade(p,t,width+22,321+style*7,'Sienna' if style%2 else 'Slate')
    # Slatted backboard and folding trestle with progressively smaller stock.
    for j in range(15):
        t((j-7)*width/15,10,119,width/15-.8,9,235,'Planks')
    for s in (-1,1):
        post=width*.5*s
        block(p,post,20,138,14,24,276,'Packing')
        beam(p(post,20,194),p(post,114,265),10,8,'Packing')
        for yy in (34,95):
            x=s*(width/2-29)
            t(x,yy,40,10,11,80,'Planks')
            beam(p(x,yy,15),p(x-s*64,yy,71),8,9,'Packing')
    t(0,93,51,width-23,7,13,'Packing')
    for j in range(5):block(p,0,30+j*17,82,width,16.9,7,'Packing',1)
    t(0,102,76,width,8,15,'Planks')
    t(0,36,180,width,38,6,'Packing')
    for i in range(4):
        x=(i-1.5)*70
        fruit_box(p(x,68,85.5),angle+.033*sin(i+style),fruit_types[(style+i)%4])
    bundle(p,t,-89,32,183,63,style)
    for j,key in enumerate(['Jug','Hamper','Jug']):
        stock(key,p(-19+54*j,34,183+(27 if j==1 else 29)),angle)
    for j,key in enumerate(['Spice','Hamper','Sumac']):
        stock(key,p(-81+54*j,136,27 if j==1 else 31),angle)
    load_basket(p(93,137,0),angle,'Apple' if style%2 else 'Orange')
    hanging(p,-width*.38,110,273,46)

def market_edges():
    # Exposed west drain on the ramp. Keep the hand-cut surface at or below
    # the original curb reveal. Only debris protrudes onto the walking line.
    rand=random.Random('washed edges')
    def grit(p,x,y,z,size):
        a=rand.uniform(0,tau)
        def pt(i):
            b=i*tau/6+a
            r=size*rand.uniform(.67,1.21)
            return p(x+cos(b)*r,y+sin(b)*r*.74,z-.4)
        foot=[pt(i) for i in range(6)]
        o=p(x,y,z)
        prism(foot,[o+(q-o)*.65+up*rand.uniform(.25,.55)*size for q in foot],
              rand.choice(['Ashlar','Terra','Packing','Stone']))
    def ramp(x,y,h):
        return site(846+y/13.5,136+x/13.5,495-280*x/1296+h)
    x=0
    while x<1295:
        n=min(rand.uniform(52,115),1296-x)
        if n>6:
            block(ramp,x+n*.5,39,1,n-2,27,rand.uniform(4,8),'Ashlar',2.2)
            if rand.random()<.63:block(ramp,x+n*.5,86,.1,n-3,54,3.5,'Pavers',1.1)
        for j in range(rand.randint(4,19)):
            grit(ramp,x+rand.uniform(0,n),rand.uniform(52,183),1,rand.uniform(1.6,8.8))
        x+=n
    for u,v,z,a,length in [(846,446,215,0,1330),(917,382,215,pi,1440),
            (846,136,495,0,1050),(687,135,495,pi/2,911),(57,150,302,0,1152),
            (48,342,220,0,1543),(675,490,215,pi/2,315),
            (827,558,215,-pi/2,1400),
            (717,490,215,pi/2,1340),(832,714,215,-pi/2,960)]:
        p,t=local(site(u,v,z),a)
        for i in range(int(length/190)):
            x=rand.uniform(0,length)
            y=rand.uniform(112,202)
            for j in range(rand.randint(9,19)):
                grit(p,x+rand.gauss(0,28),y+rand.gauss(0,14),1,rand.uniform(1.9,7.9))
            for j in range(4):
                x0=x+rand.uniform(-90,90)
                y0=y+rand.uniform(-40,40)
                leaf(p(x0,y0,2.5),p(x0+rand.uniform(5,19),y0+rand.uniform(-12,12),3.8),3,'Olive',.41)

    # Scraps and mortar fragments settle in the lee of cargo. Never decorate
    # the gap between the leaves or the landmark crate's footprint.
    for u,v,z,w in [(703,207,495,270),(724,207,495,270),(746,207,495,216),
                    (763,611,215,243),(763,629,215,243),(143,228,220,256),
                    (108,61,302,297),(810,690,215,257),(921,338,215,243)]:
        p,t=local(site(u,v,z),0)
        for k in range(5):
            a=rand.choice((0,pi/2,pi,3*pi/2))
            for j in range(rand.randint(10,28)):
                x=rand.gauss(w*.39,33)*(-1 if k%2 else 1)
                y=w*.5+rand.expovariate(.025)
                grit(p,x*cos(a)-y*sin(a),x*sin(a)+y*cos(a),.45,rand.uniform(1.8,7.9))
        for j in range(3):
            # Discarded strips of split packing wood.
            o=p(w/2+rand.uniform(9,42),rand.uniform(-w*.47,w*.47),.74)
            box(o,(rand.uniform(16,45),rand.uniform(2,6),1.3),'Packing',rand.uniform(.6,2.3))

def dyer():
    # Both approaches through the leaf gap terminate on the u=919 return.
    # A faded shopfront is inset between the v=498 corner and the v=530 edge.
    p,t=local(site(919,515,215),pi)
    t(0,3,129,263,7,258,'Hide')
    for j in range(16):
        x=(j-7.5)*16
        h=234+sqrt(128**2-x*x)
        block(p,x,10,h/2,15.1,12,h,'BluePine',1.)
    for s in (-1,1):
        for j in range(6):block(p,s*143,16,19.5+39*j,31,37,38.3,'Ashlar')
        block(p,s*143,20,228,54,58,14,'Terra')
        block(p,s*65,22,133,116,8,167,'Verdigris',1.3)
        for j in range(14):
            block(p,s*65,30,58+11.2*j,103,12,7.5,'BluePine',1.7)
        for h in (39,224):
            t(s*62,29,h,116,7,9,'Packing')
            for off in (17,104):tube(p(s*off,32,h),p(s*off,37,h),3,'Brass',8)
        lantern(p,s*166,337)
    lintel(lambda x,d,z:p(x,18+d,z),t,127,'Ashlar',234,32,23)
    joinery(p,0,21,286,32,'Lime')
    t(0,34,12,287,72,23,'Ashlar')
    t(0,36,345,265,47,12,'Planks')
    shade(p,t,302,416,'Sienna')
    for s in (-1,1):
        tube(p(s*99-28,47,252),p(s*99+28,47,252),2.4,'Planks',8)
        for dx in (-26,26):tube(p(s*99+dx,12,252),p(s*99+dx,48,252),2,'Ink',6)
        drape(p,s*99,47,252,47,87,0 if s<0 else 3)

def workshops():
    dyer()
    # North wall under the first skylight is reserved for the landmark crate.
    recess(733,558,-pi/2,0)
    recess(801,490,pi/2,1)
    recess(801,558,-pi/2,2)
    # Spare second bay on both sides of Long and the end of the sightline
    # through the doors. The backs sit flush with the surveyed masonry.
    for args in [(846,350,215,0,1),(917,478,215,pi,2),
                 (949,538,215,pi,3),(932,83,495,pi,4),(48,324,220,0,1),
                 (814,57,495,pi/2,3),(758,714,215,-pi/2,2)]:
        stall(*args)
    # A level stall on a stone footing scribed to the grade of the uphill road.
    z=423
    p,t=local(site(932,177,z),pi)
    for j in range(12):
        x=(j-5.5)*30
        rise=z-495+(177+x/13.5-136)*280/96
        block(p,x,84,-rise/2-4,29.7,172,rise+7,'Ashlar')
        block(p,x,84,-2,29.6,174,5,'Pavers')
    stall(932,177,z,pi,1)
    # A weathered joiner's scaffold rising behind the loading apron.
    for u,v,z,a,w in [(732,600,215,pi/2,520),(73,353,220,-pi/2,427)]:
        p,t=local(site(u,v,z),a)
        for side in (-1,1):
            for depth in (8,87):
                x=side*w*.5
                t(x,depth,338,12,13,676,'Planks')
                for h in (53,270,512,649):
                    t(x,depth,h,15,19,20,'Stone')
            for h in (270,512,649):t(side*w*.5,52,h,14,131,15,'Planks')
        for j,h in enumerate((270,512)):
            beam(p(-w*.5,87,h-220),p(w*.5,87,h-14),9,13,'Packing')
            if j:beam(p(-w*.5,99,h-16),p(w*.5,99,h-220),8,12,'Planks')
            for i in range(5):block(p,0,13+21*i,h+10,w+64,20,7,'Packing',.9)
            t(0,88,h+87,w+40,10,10,'Planks')
    market_edges()
