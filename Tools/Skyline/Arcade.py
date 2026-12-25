"""Street details in local centimetres, measured from the shop thresholds."""
def promenade():
    # The east walk breaks at the cart and the turn. Keep a flat landing
    # beneath the loose goods. The outer row slopes towards the kerbstones.
    for u,v,a,end in [(846,483,0,309),(917,365,pi,424),(917,444,pi,491)]:
        p,t=local(site(u,v,215),a)
        length=abs(end-v)*13.5
        seed=random.Random(29*v)
        def outer(x,y,h):
            lift=min(1,max(0,min(x,length-x)/92))
            return p(x,y,h+lift*(1.4+min(5.2,max(0,(y-149)*.154))))
        def foot(x,y,h):
            return p(x,y,h)
        for start,finish in ((0,76),(76,145),(145,186)):
            x=0
            while x<length:
                w=seed.uniform(54,93)
                if length-x<w+32:w=length-x
                block(outer,x+w*.5,(start+finish)/2,-2.7,w-1.4,finish-start-1.2,
                      seed.uniform(5.9,6.8),seed.choice(['Calcine','Calcine','Ashlar','Pavers']),1.35)
                x+=w
        x=0
        j=0
        while x<length:
            w=seed.uniform(65,103)
            if length-x<w+46:w=length-x
            c=x+w*.5
            block(outer,c,199,-3,w-1.7,24,seed.uniform(9.3,11.7),'Ashlar' if j%5 else 'Calcine',2.2)
            if j%7==2:
                # A cast iron catch basin with recessed slots and fixing lugs.
                block(foot,c,229,-.78,64,33,2.35,'Ink',1)
                for s in (-1,1):
                    block(foot,c,229+s*14.7,1.4,65,3.7,3.5,'Basalt',.48)
                    block(foot,c+30*s,229,1.4,4.5,26,3.5,'Basalt',.5)
                    for side in (-1,1):
                        bolt=p(c+30*s,229+side*14.5,3)
                        tube(bolt,bolt+up*1.04,1.62,'Oxide',6)
                for k in range(6):
                    bar=c+8.6*(k-2.5)
                    block(foot,bar,229,1.47,3.8,26,3.1,'Basalt',.48)
                    t(bar-.99,229,3.07,.58,25,.18,'Stone')
            else:
                n=round(w/18)
                for k in range(n):
                    block(foot,x+(k+.5)*w/n,226,-1.1,w/n-1,27,seed.uniform(3.2,4.9),
                          seed.choice(['Terra','Calcine','Ashlar','Cobbles']),1.1)
            for k in range(seed.randrange(3,10)):
                y=seed.choice((214,243))+seed.uniform(-3,6)
                o=p(seed.uniform(x,x+w),y,.8)
                bud(o,seed.uniform(1.2,3.6),seed.choice(['Hide','Terra','Stone','Packing']))
            if j%6==4:
                o=p(x+1,209,1.7)
                for k in range(9):
                    leaf(o,o+radial(k*2.4)*seed.uniform(5,13)+up*seed.uniform(5,19),
                         seed.uniform(1.6,3),'Olive' if k%2 else 'Leaf',.65)
            j+=1
            x+=w

def pendant(o,k):
    # Hammered copper shade with a brass crown and pierced skirt. The ribs
    # enclose a short warm glass core. The bracket remains above head height.
    drop=(32,56,39,24,44)[k%5]
    tube(o,o-up*(drop-7),1.3,'Ink',7)
    o=o-up*drop
    arc(o+up*3,6,2,2,'Brass',n=12,axis='X')
    turned(o,[(-23,20),(-20,21),(-14,14),(-12,14),(-6,6),(-3,6),(0,2)],'Brass',8)
    turned(o,[(-76,1),(-70,4),(-68,3),(-64,8),(-60,12),(-56,18),(-53,17)],'Brass',8)
    tube(o-up*54,o-up*22,14,'Windows',8,15)
    for z,r,h,m in [(-55,18,4,'Ink'),(-50,16,3,'Brass'),(-29,16,3,'Brass'),(-23,20,3,'Ink')]:
        tube(o+up*z,o+up*(z+h),r,m,8)
    for j in range(8):
        a=j*tau/8
        axis=radial(a+pi/8)
        tube(o+radial(a)*16-up*53,o+radial(a)*17-up*21,1.53,'Ink',6)
        tube(o+radial(a)*20-up*22,o+radial(a)*6-up*5,1.15,'Hide',5)
        bud(o+axis*15-up*59,2.25,'Ink')
        for z,h in [(-48,6),(-27,-6)]:
            for side in (-1,1):
                tube(o+radial(a+(0 if side==1 else pi/4))*16+up*z,
                     o+axis*15+up*(z+h),1.12,'Brass',5)
        if j%2==0:bud(o+radial(a)*16-up*54,2.7,'Brass')

def arcade():
    # An elevated mashrabiya overlooking the loading yard. Sill and grille
    # describe a closed window. The surveyed wall and crate line stay intact.
    p,t=local(site(790,600,215),pi/2)
    spring=288
    radius=122
    def crown(x):
        return spring+sqrt(max(0,(radius*1.5)**2-(abs(x)+radius*.5)**2))
    def edge(side,j,r,d):
        angle=j*acos(radius*.5/(radius*1.5+r))/16
        return p(side*((radius*1.5+r)*cos(angle)-radius*.5),d,spring+(radius*1.5+r)*sin(angle))
    # A deep shadow reveal, inset boards and interlaced cedar lattice.
    for j in range(20):
        x=(j-9.5)*radius*.1
        h=crown(x)-94
        t(x,3,94+h*.5,radius*.1+.15,7,h+3,'Hide' if j%3==1 else 'Planks')
    for x in (-112,-56,0,56,112):
        t(x,11,(crown(x)+96)/2,8,10,crown(x)-96,'Verdigris')
    for z in (98,118,301,311):
        block(p,0,13,z,246,12,9,'Verdigris',1)
    for s in (-1,1):
        for i in range(-1,26):
            off=20*i
            # Stop each diagonal at the true curved opening.
            lo=max(-118,104-off)
            hi=118
            peak=max(lo,radius*(.5-1.5/sqrt(2)))
            if lo>=hi or peak+off>crown(peak):continue
            if lo+off>crown(lo):
                a,b=lo,peak
                for bit in range(13):
                    mid=(a+b)*.5
                    if mid+off>crown(mid):a=mid
                    else:b=mid
                lo=b
            if hi+off>crown(hi):
                a,b=peak,hi
                for bit in range(13):
                    mid=(a+b)*.5
                    if mid+off<crown(mid):a=mid
                    else:b=mid
                hi=a
            if hi-lo>3:beam(p(lo*s,16+2*s,lo+off),p(hi*s,16+2*s,hi+off),3.1,3.4,'Packing')
        for j in range(16):
            for a,b,m,depth in [(0,11,'Calcine',44),(11,40,'Ashlar' if j%4 else 'Terra',37),
                                (40,46,'Terra',43),(46,69,'Ashlar',30),(69,75,'Calcine',46)]:
                def ring(d):
                    return [edge(s,v,r,d) for r,v in ((a,j+.016),(a,j+.984),(b,j+.984),(b,j+.016))]
                prism(ring(1),ring(depth),m)
            for a,b in ((0,1),(1,0)):
                beam(edge(s,j,48+18*a,34),edge(s,j+.5,48+18*b,34),4,4,'Calcine')
                beam(edge(s,j+.5,48+18*b,34),edge(s,j+1,48+18*a,34),4,4,'Calcine')
        for j in range(6):
            block(p,s*158,20,112+36*j,76,50,35.4,'Ashlar' if j%2 else 'Calcine',1.8)
        for x in (131,180):
            tube(p(s*x,48,111),p(s*x,48,290),9,'Terra',12)
        for z in (96,109,292,306):
            block(p,s*157,23,z,89,66,12,'Calcine')
        for j in range(11):
            block(p,s*216,15,27+51*j,33,36,50.2,'Ashlar')
        block(p,s*216,21,562,57,50,23,'Calcine')
        joinery(p,s*158,10,483,36,'Terra')
        lantern(p,218*s,276)
    for z,d,h,m in [(80,43,11,'Terra'),(92,61,12,'Calcine'),(543,39,12,'Terra'),
                     (578,52,17,'Calcine'),(599,72,17,'Ashlar')]:
        block(p,0,d*.5-2,z,479,d,h,m,2)
    for k in range(-10,11):
        t(k*22,22,558,11,50,23,'Terra')
    for x in (-67,0,67):
        joinery(p,x,24,218,24,'Brass')
    # A weathered parapet with alternating corbels and stepped merlons.
    p,t=local(site(772,600,215),pi/2)
    for j in range(44):
        x=(j-21.5)*37
        block(p,x,15,715,17,38,39,'Ashlar',2)
    for j in range(21):
        x=(j-10)*79
        block(p,x,-15,805,46,51,52,'Ashlar')
        block(p,x,-15,835,33,49,12,'Calcine')
        block(p,x,-15,846,21,45,11,'Terra')
    for z in (686,738):
        block(p,0,16,z,1650,39,14,'Calcine')

    # High clerestory above the double-level road behind A freight.
    p,t=local(site(613,247,750),0)
    for x in (-482,-241,0,241,482):
        for side in (-1,1):
            c=x+side*40
            t(c,4,96,65,10,109,'Hide')
            for k in range(6):
                t(c+(k-2.5)*10,12,96,8,9,108,'Verdigris' if x else 'Planks')
            for j in range(4):
                t(c,18,59+24*j,69,5,4,'Ink')
            for i in range(11):
                def ring(d):
                    return [p(c+r*cos((i+f)*pi/11),d,150+r*sin((i+f)*pi/11))
                            for f,r in ((0,30),(.98,30),(.98,52),(0,52))]
                prism(ring(0),ring(25),'Terra' if i%3 else 'Calcine')
            for j in range(6):
                height=sqrt(32**2-((j-2.5)*10)**2)
                t(c+(j-2.5)*10,11,150+height/2,9,8,height,'Planks')
        for offset in (-84,0,84):
            block(p,x+offset,14,94,15,30,115,'Ashlar')
        block(p,x,19,34,201,44,14,'Calcine')
        joinery(p,x,16,211,21,'Terra')
    for h,d in [(246,32),(297,47),(362,55)]:
        t(0,d*.5-2,h,1292,d,15,'Terra' if h==246 else 'Calcine')
    for j in range(-16,17):
        block(p,j*38,16,272,18,44,35,'Ashlar')
    for j in range(-7,8):
        block(p,j*81,-19,403,47,55,58,'Ashlar')
        block(p,j*81,-19,439,32,49,14,'Calcine')

