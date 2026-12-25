"""Street fronts and the vaulted souk. Shared with Market.py."""
exec(Path(__file__).with_name('Wool.py').read_text(encoding='utf-8'),globals())

def sack(colorant):
    # A folded burlap rim around a pointed mound of turmeric or sumac.
    rings=[]
    for z,r in [(-31,18),(-24,24),(-10,25),(-2,23),(8,25),(21,20),(25,21),(27,24),(32,23),(29,18)]:
        rings.append([radial(a)*(r+1.8*sin(5*a+z*.062)+.9*cos(11*a))+
                      up*(z+1.75*sin(a*3+z*.15)) for a in [k*tau/32 for k in range(32)]])
    loft(rings,'Flax')
    turned(up*27,[(0,19),(4,18),(14,4),(15,2)],colorant,19)
    for i in range(29):
        r=4+i*.45
        bud(radial(i*2.4)*r+up*(44-r*.7),1.12,colorant)

def hamper():
    turned(V((0,0,0)),[(-27,18),(-18,21),(19,25),(25,25),(25,22),(20,22),(-21,17)],'Planks',20)
    for i in range(18):
        arc(up*(-26+i*3),19+6*(i/17)**.65,2.6,2.1,'Lime' if i%5 else 'Oxide',n=20)
    for j in range(18):
        a=j*tau/18
        tube(radial(a)*20-up*25,radial(a)*26+up*25,1.25,'Lime',5)
    for s in (-1,1):arc(V((0,23*s,23)),9,2.8,3,'Planks',0,pi,14,'Y')

def cable(a,b,sag,bulbs=False):
    def path(k):return a.lerp(b,k/24)-up*sag*sin(k*pi/24)
    for j in range(24):
        tube(path(j),path(j+1),1.6,'Ink',6)
        if bulbs and j%2:
            o=path(j)
            tube(o,o-up*10,2.7,'Ink',6)
            turned(o, [(-22,2),(-20,5),(-16,6),(-10,3)],'Windows',8)

def shade_sail(a,b,c,d):
    for j in range(14):
        def pos(t,v):
            return a.lerp(b,t).lerp(c.lerp(d,t),v)-up*(85*sin(t*pi)+29*sin(v*pi)+9*sin(t*22+v))
        for k in range(6):
            quad=[pos(t/14,v/6) for t,v in ((j,k),(j+1,k),(j+1,k+1),(j,k+1))]
            prism(quad,[q+up*1.4 for q in quad],'Sienna' if j in (1,12) else 'Flax')
            if j in (0,2,5,8,11,13):tube(quad[0]-up,quad[3]-up,1.4,'Packing',6)
            if k in (0,5):tube(quad[0 if k==0 else 3],quad[1 if k==0 else 2],2.2,'Flax',7)
    for o in (a,b,c,d):
        tube(o-up*54,o+up*17,4,'Ink',8)
        tube(o-up*12,o+up*3,7,'Packing',10)

def bazaar():
    # Transverse timbers, light grilles, exposed utilities and pendants.
    for u in (737,771,805):
        p,t=local(site(u,526,758),0)
        for i in range(-10,11):
            t(i*27,0,0,3,254,5,'Ink')
        for i in range(-4,5):
            t(0,i*27,1,592,3,5,'Ink')
        for s in (-1,1):
            t(0,s*126,-59,951,19,22,'Planks')
            t(s*288,0,-12,17,256,28,'Planks')
        for shift in (-9,0,12):
            cable(p(374,-126,-161+shift),p(374,333,-161+shift),47+shift)
    for u in (723,758,792,823):
        for s in (-1,1):
            p,t=local(site(u,490 if s==1 else 558,215),s*pi/2)
            t(0,112,362,19,233,23,'Planks')
            beam(p(0,5,254),p(0,154,359),12,14,'Planks')
            pendant(p(0,197,350),u+(1 if s>0 else 0))
            if (u==758 and s>0) or (u==792 and s<0):
                hanging(p,0,98,349,87)
    # Recessed market niches sit against the walls away from the door swings.
    for u,v,z,a in [(777,490,215,pi/2),(768,558,215,-pi/2),
                     (241,473,220,pi/2),(233,530,220,-pi/2),
                     (846,412,215,0),(815,600,215,pi/2),
                     (440,984,435,-pi/2),(68,644,220,0),
                     (915,57,495,pi/2),(320,884,220,pi)]:
        p,t=local(site(u,v,z),a)
        t(0,8,255,328,21,19,'Planks')
        for s in (-1,1):
            t(150*s,13,124,18,30,249,'Planks')
            beam(p(150*s,18,181),p(150*s,90,252),11,11,'Planks')
            t(150*s,44,253,16,127,15,'Planks')
        tube(p(-152,82,246),p(152,82,246),3,'Brass',9)
        drape(p,-62,82,246,124,149+8*(v%4),(u+v)%4)
        drape(p,68,82,246,103,124+(u%3)*4,(u+v+1)%4,gathered=True)
        for i,key in enumerate(['Hamper','Sumac','Spice','Roll','Roll','Jug']):
            x=[-122,-68,-16,26,54,111][i]
            h=[27,31,31,60,60,29][i]
            stock(key,p(x,49 if i%2 else 57,h),a)
        for j in range(12):
            a0=j*2.4
            o=p(sin(a0)*134,79+j*5,.7)
            bud(o,1.2+j*.2,'Stone')
    for u,v,z,a in [(846,420,215,0),(917,427,215,pi),(661,590,215,0),
                     (705,135,495,pi/2),(48,284,220,0),(204,96,220,pi/2)]:
        p,t=local(site(u,v,z),a)
        for k in range(3):cable(p(-408,58,398+12*k),p(412,58,419+9*k),51+8*k)
        # Electrical box and splayed feeds.
        t(330,29,301,40,26,60,'Slate')
        for k in (-1,1):tube(p(330+9*k,31,310),p(330+9*k,52,398),3,'Ink',8)
    for i,v in enumerate((367,428,442,456)):
        cable(site(846,v,851-i*24),site(917,v+17,789+i*25),118,i%2==0)
    shade_sail(site(846,391,819),site(917,388,844),site(846,421,772),site(917,413,864))
    shade_sail(site(661,499,841),site(700,498,800),site(661,536,747),site(700,505,871))
    for v in (144,163):
        cable(site(613,v,1102),site(932,v-27,1190),241,True)


    # Laid edge stones and small chips at the perimeter, flush with the route.
    for u,v,z,a,n in [(704,135,495,pi/2,16),
                       (845,57,495,pi/2,14),(48,283,220,0,15),(780,600,215,pi/2,13),
                       (68,693,220,0,18),(490,984,435,-pi/2,17)]:
        p,t=local(site(u,v,z),a)
        r=random.Random(u*1000+v)
        for j in range(n):
            x=(j-(n-1)*.5)*82
            t(x,65,.7,81,130,2,'Calcine')
            t(x,139,1.7,81,18,4.2,'Ashlar')
            for k in range(3):
                q=p(x+r.uniform(-40,40),r.uniform(152,192),.15)
                scale=r.uniform(1.4,4.9)
                base=[q+radial(i*tau/5)*r.uniform(.7,1.3)*scale for i in range(5)]
                prism(base,[q+(point-q)*.67+up*r.uniform(1,2.6) for point in base],r.choice(['Ashlar','Stone','Terra']))
    # Stone tracery around the exterior arches, with a recessed rhythm of
    # alternating diamonds and radial blocks.
    for u,v,z,a in [(701,538,215,pi),(845,526,215,0)]:
        p,t=local(site(u,v,z+367),a)
        for j in range(25):
            def node(f,r):return p(r*cos(f*pi/25),18,r*sin(f*pi/25))
            for s in (0,1):
                beam(node(j+s,361),node(j+.5,388),10,8,'Terra')
                beam(node(j+s,361),node(j+.5,341),9,8,'Ivory')
        for s in (-1,1):
            t(381*s,9,-161,44,24,381,'Ashlar')
            for h in (-322,-118,-55,0):
                t(381*s,12,h,66,32,14,'Terra')

