"""Architectural skins for the uploaded overhead. Uses the Blender primitives
and the live Unreal surface exchange supplied by Scenes.py."""
def site(u,v,z):
    return V(((512-v)*13.5,(u-512)*13.5,z))

exec(Path(__file__).with_name('Loom.py').read_text(encoding='utf-8'),globals())

def prepare_stone():
    glazes()
    traffic=woven_surfaces()
    profiles=json.loads(Path(__file__).with_name('Relief.json').read_text())
    # Blender scene units are centimetres, matching the cooked surface scales.
    for m,(_,_,tint) in scan_info.items():
        color(m,tuple(.49*v for v in tint),0,.85)
        palette.pop(m)
        nodes=bpy.data.materials[m].node_tree
        def shader(key,x,y):
            n=nodes.nodes.new('ShaderNode'+key)
            n.location=(x,y)
            return n
        def channel(suffix,y):
            tex=shader('TexImage',-1230,y)
            tex.image=bpy.data.images.load(str(out/'Surfaces'/('T_Riad_'+m+'_'+suffix+'.jpg')))
            if suffix!='Diffuse':tex.image.colorspace_settings.name='Non-Color'
            return tex.outputs[0]
        depth,_,strength=profiles[m]
        link_pin=nodes.links.new
        inputs=nodes.nodes.get('Principled BSDF').inputs
        tint_node=shader('VectorMath',-601,440)
        tint_node.operation='MULTIPLY'
        tint_node.inputs[1].default_value=tint
        link_pin(channel('Diffuse',540),tint_node.inputs[0])
        base=tint_node.outputs[0]
        if m in ('Pavers','Cobbles'):base=wheel_marks(nodes,shader,base,traffic)
        link_pin(base,inputs['Base Color'])
        arm=shader('SeparateColor',-660,150)
        link_pin(channel('arm',160),arm.inputs[0])
        link_pin(arm.outputs[1],inputs['Roughness'])
        convert=shader('VectorMath',-860,-175)
        convert.operation='MULTIPLY_ADD'
        convert.inputs[1].default_value=(1,-1,1)
        convert.inputs[2].default_value=(0,1,0)
        link_pin(channel('nor_dx',-216),convert.inputs[0])
        normal=shader('NormalMap',-615,-161)
        normal.inputs['Strength'].default_value=strength
        link_pin(convert.outputs[0],normal.inputs['Color'])
        bump=shader('Bump',-358,-165)
        bump.inputs['Distance'].default_value=depth
        bump.inputs['Strength'].default_value=.16
        link_pin(normal.outputs[0],bump.inputs['Normal'])
        link_pin(channel('Displacement',-611),bump.inputs['Height'])
        link_pin(bump.outputs[0],inputs['Normal'])
    for key,rgb in [('Verdigris',(.034,.196,.18)),('Madder',(.48,.068,.036)),
                    ('Olive',(.19,.24,.086)),('Marigold',(.94,.49,.067)),
                    ('Bougainvillea',(.68,.028,.095)),('Leaf',(.14,.27,.059)),
                    ('Ivory',(.92,.80,.58)),('Ink',(.027,.025,.022))]:
        color(key,rgb,.045,.77)

def local(at,yaw):
    rot=Q((0,0,1),yaw)
    def p(a,b,z):return V(at)+rot@V((a,b,z))
    def t(a,b,z,w,d,h,m):box(p(a,b,z),(w,d,h),m,yaw)
    return p,t

def casing(x,y,z,w,d,h,angle,key,gate):
    # Horizontal slats recessed inside corner stiles on the landmark crate.
    # Each panel stays within the collision face except the iron hardware.
    p,t=local((x,y,z),angle)
    t(0,0,0,w-6,d-6,h-5,'Planks')
    for i in range(4):
        a,b=(w,d) if i%2==0 else (d,w)
        if gate and a<b:continue
        p,t=local((x,y,z),angle+i*pi/2)
        f=b/2
        m='Planks'
        if gate:
            for j in range(10):
                t(a*((j+.5)/10-.5),f-1,0,a/10-1.1,2,h-2,'Planks')
            # Project the two endpoints onto the door pair's opening axis.
            # Viewed from the reverse side the local X axis is reversed too.
            axis=V((0,1,0)) if abs(cos(angle))>.9 else V((-1,0,0))
            u,v=512+y/13.5,512-x/13.5
            if abs(cos(angle))>.9:mid=site(461,400,0)
            elif u<400:mid=site(253,260,0)
            else:mid=site(706,538,0) if u<775 else site(840,526,0)
            edge=min((-1,1),key=lambda side:abs((p(side*a/2,0,0)-mid).dot(axis)))
            pull=edge*(a/2-min(42,a*.22))
            t(pull,f+1,-24,30,4,38,'Ink')
            tube(p(pull,f+1,-18),p(pull,f+13,-18),5,'Brass',12)
            for j in range(22):
                def ring(k):return p(pull+13*cos(k*tau/22),f+12,-31+13*sin(k*tau/22))
                tube(ring(j),ring(j+1),2.3,'Brass',8)
        else:
            for j in range(7):
                t(0,f-1,h*((j+.5)/7-.5),a-4,2,h/7-1.8,m)
        for side in (-1,1):
            t((a/2-8)*side,f+1,0,14,6,h,'Planks' if key else 'Stone')
            for q in ((.39,.18) if gate else (.445,)):
                t(0,f+3,h*q*side,a,6,11 if gate else 17,'Ink' if gate else 'Planks')
                for v in (-.44,-.305,.305,.44):
                    tube(p(a*v,f+5,h*q*side),p(a*v,f+7,h*q*side),2.5,'Brass',8)
    if not gate:
        box((x,y,z+h/2-2),(w,d,4),'Planks',angle)
        for j in (-1,1):
            p,t=local((x,y,z),angle)
            t(0,j*d*.365,h/2-1,w,8,4,'Planks')

def lintel(p,t,r,m,center,depth,steps=24):
    # Crown of individual dressed stones with real, splayed intrados.
    for j in range(steps):
        a,b=(j+.013)*pi/steps,(j+.987)*pi/steps
        def course(v):
            return [p(R*cos(theta),v,center+R*sin(theta)) for R,theta in
                ((r,a),(r+23,a),(r+23,b),(r,b))]
        prism(course(-depth/2),course(depth/2),m if j%3 else 'Terra')

def portal(x,y,z,w,d,h,yaw):
    p,t=local((x,y,z-h/2),yaw+pi/2)
    for sgn in (-1,1):
        v=sgn*w/2
        tympanum(p,t,v,sgn)
        for r,m in [(280,'Ivory'),(307,'Ashlar'),(334,'Terra')]:
            pp=lambda u,off,z:p(u,v+sgn*10+off,z)
            lintel(pp,t,r,m,5,27,33)
        for sign in (-1,1):
            for j in range(9):
                t(sign*316,v+sgn*7,-346+j*41,71,32,40,'Ashlar')
            for j in range(3):
                t(sign*316,v+sgn*12,-17-j*11,93-j*8,51-j*6,10,'Terra')
        t(0,v+sgn*9,358,794,42,19,'Ashlar')
    # The barrel lining narrows into a real curved soffit.
    for j in range(28):
        def course(depth):
            def edge(n):
                a=432*(n/14-1)
                return p(a,depth,sqrt(755**2-a*a)-755)
            return [edge(j),edge(j+1),p(432*((j+1)/14-1),depth,3),p(432*(j/14-1),depth,3)]
        prism(course(-w/2-5),course(w/2+5),'Ashlar' if j%3 else 'Terra')


def street():
    # Conventional mesh carries the continuously visible street shell, including
    # the precise doors and steps, even at the lowest Nanite budget.
    for k,solid,x,y,z,l,b,h,i,j,t,r,red,green,blue,e in rows:
        if not solid or k=='FortSupport':continue
        assert k.startswith('Fort'),k
        rot=Q((r,i,j,t))
        yaw=rot.to_euler().z
        top=z+h/2
        if k=='FortCart':
            fruit_cart(V((x,y,z-86)),yaw,'Madder' if z<400 else 'Verdigris',True)
            continue
        if k=='FortScooter':
            scooter(V((x,y,z))+rot@V((48,0,-48)),yaw,'Enamel' if z>400 else 'Lagoon')
            continue
        if k=='FortShield':continue
        if k in ('FortGate','FortCrate','FortKeyCrate'):
            if k=='FortCrate':freight(x,y,z,l,b,h,yaw)
            else:casing(x,y,z,l,b,h,yaw,k=='FortKeyCrate',k=='FortGate')
            continue
        if k in ('FortSteps','FortBank'):
            start=V((x,y,z))+rot@V((-l/2,0,20))
            end=V((x,y,z))+rot@V((l/2,0,20))
            start,end=sorted((start,end),key=lambda p:p.z)
            d=end-start
            d.z=0
            length=d.length
            a=atan2(d.y,d.x)
            p,slab=local(start,a)
            if k=='FortSteps':
                count=ceil((end.z-start.z)/14.5)
                for n in range(count):
                    ht=(end.z-start.z)*(n+.5)/count
                    slab(length*(n+.5)/count,0,(ht-65)/2,length/count+.3,b,ht+65,'Ashlar')
                    slab(length*(n+.5)/count,0,ht,length/count+1,b,3,'Pavers')
            else:
                box((x,y,z),(l,b,h),'Cobbles',q=rot)
                # Raised stone curbs and the wedge under the road.
                for sign in (-1,1):
                    box(V((x,y,z))+rot@V((0,sign*(b/2-13),21)),(l,26,3),'Ashlar',q=rot)
            def side(dy):
                return [p(0,dy,-244-start.z),p(length,dy,-244-start.z),
                    p(length,dy,end.z-start.z-19),p(0,dy,-19)]
            prism(side(-b/2+.2),side(b/2-.2),'Ashlar')
            continue
        if k=='FortFloor':
            surface='Cobbles' if top<100 or x<-4200 else 'Pavers' if top<300 else 'Calcine'
            if top==495:surface='Pavers'
            box((x,y,z-5),(l,b,h-10),'Ashlar')
            box((x,y,top-5),(l,b,10),surface)
            continue
        if k=='FortArch':
            box((x,y,z),(l,b,h),'Ashlar',yaw)
            portal(x,y,z,l,b,h,yaw)
            continue
        if k=='FortVault':
            box((x,y,z),(l,b,h),'Ashlar')
            continue
        if k=='FortRail':
            box((x,y,z-5),(l,b,h-10),'Ashlar')
            box((x,y,top-10),(l+5,b+5,7),'Verdigris')
            box((x,y,top-4),(l+10,b+10,8),'Calcine')
            continue
        # Limewashed walls above a rugged, recessed band of coursed stone.
        paint=rng.choice(['Terra','Calcine','Calcine','Ashlar','Ashlar'])
        if top<640:paint='Ashlar'
        if x>2100 and y>2100:paint='Calcine'
        if k=='FortWall' and 393<512-x/13.5<478 and y>4000:paint='Calcine'
        if k=='FortWall' and y<-5850:paint='Calcine'
        if abs(x)<1420 and 2000<y<4850:paint='Ashlar'
        # At A the tower continues inside the north curtain. Trim just its
        # buried return to avoid coincident faces on the sunlit street.
        if k=='FortWall' and abs(y-site(768.5,91,0).y)<.1 and abs(l-88*13.5)<.1:
            x+=.5
            l-=1
        if k=='FortWall':
            u,v=512+y/13.5,512-x/13.5
            # Two caps buried inside the same Long corner, plus the overlapping
            # outer court returns. Remove coincident visible faces only.
            if (u,v) in ((840,492),(840,477.5)):continue
            # The high wall backing short already runs to the same face at
            # u=661 from v=470 to 641, fully enveloping both shorter returns.
            if (u,v) in ((648.5,555),(653.5,558.5)):continue
        if paint=='Calcine' or (paint=='Terra' and top>=970):paint='Limewash'
        box((x,y,z),(l,b,h),paint)
        for dz,pad,thick,m in [(-52,12,15,'Ashlar'),(-29,7,33,'Terra'),(-14,21,8,'Stone'),(-5,31,11,'Calcine')]:
            box((x,y,top+dz),(l+pad,b+pad,thick),m)
        if top>730:
            box((x,y,42),(l+5,b+5,146),'Ashlar')
    barrel()
    gutters()
    for u in (106,154,207,255):
        p,t=local(site(u,502.5,220),0)
        lintel(p,t,371,'Ashlar',82,47)
    for v in (557,589):
        p,t=local(site(178,v,220),pi/2)
        lintel(p,t,208,'Ashlar',142,53)
    for u in (524,578,629,665):
        p,t=local(site(u,247,-50),0)
        for side in (-1,1):
            for j in range(10):
                a=j*pi/20
                b=(j+1)*pi/20
                beam(p(side*(641-203*sin(a)),0,210+203*(1-cos(a))),
                     p(side*(641-203*sin(b)),0,210+203*(1-cos(b))),64,36,'Ashlar')
            t(side*620,0,98,57,71,210,'Ashlar')
        t(0,0,418,970,72,41,'Terra')
    # Splayed stone cheeks at the bridge corners and road throat.
    for k,solid,x,y,cz,l,b,h,i,j,t,*_ in rows:
        if k!='FortSupport' or abs(t)>.01:continue
        z,high,r=cz-h/2,cz+h/2,l/1.848
        base=V((x,y,z))
        def q(a):return base+V((0,0,a-z))
        tube(q(z-40),q(high),r,'Ashlar',24)
        for a,b,m in ((high-92,high-73,'Calcine'),(high-72,high-18,'Terra'),(high-16,high,'Ivory')):
            tube(q(a),q(b),r+8,m,24,r+13)
        tube(q(high),q(high+38),r+12,'Ashlar',24,r-22)


    # Painted directions on the actual walls. These are small relief strokes,
    # so the A/B marks survive a low texture-streaming budget.
    for u,v,z,angle,letter,arrow in [
            (805,558,359,pi/2,'A',-1),(967,277,406,pi,'A',-1),
            (651,135,643,-pi/2,'A',1),(614,338,623,0,'A',-1),
            (575,295,129,pi/2,'A',-1),(706,301,129,pi/2,'A',1),
            (182,96,394,-pi/2,'B',0),(232,473,371,-pi/2,'B',1),
            (423,349,120,0,'B',-1),(437,504,312,0,'B',1)]:
        p,t=local(site(u,v,z),-angle)
        m='Madder' if letter=='A' else 'Verdigris'
        def stroke(a,b,c,d):beam(p(a,4,b),p(c,4,d),10,14,m)
        if letter=='A':
            stroke(-43,-46,-3,49);stroke(-4,48,43,-46);stroke(-32,-12,25,-9)
        else:
            stroke(-32,-48,-32,48)
            for k in [-24,24]:
                stroke(-35,k+23,18,k+23);stroke(18,k+23,36,k+6)
                stroke(36,k+6,36,k-12);stroke(36,k-12,17,k-23);stroke(17,k-23,-36,k-23)
        if arrow:
            stroke(66*arrow,1,146*arrow,5)
            for sign in (-1,1):stroke(146*arrow,5,119*arrow,sign*24)

    gardens()
    bazaar()
    promenade()
    arcade()
    workshops()
    street_map(rows)

def shutter(p,t,u,z,kind,c):
    # Recess shadow, inset upper lights, turned balustrade, rough fabric.
    t(u,6,z,146,21,218,'Ink')
    t(u,19,z,118,10,188,'Hide' if kind%4 else 'Slate')
    for sign in (-1,1):
        t(u+sign*69,21,z,13,25,219,'Calcine')
    t(u,29,z,7,8,194,'Planks')
    for h in (-42,45):t(u,28,z+h,119,8,6,'Planks')
    t(u,30,z-108,177,55,14,'Ashlar')
    if kind%3==0:
        for sign in (-1,1):
            t(u+sign*101,17,z,44,18,202,c)
            for j in range(-6,7):t(u+sign*101,27,z+j*14,42,5,6,'Ink')
        t(u,24,z+119,186,53,19,'Terra')
    elif kind%3==1:
        t(u,18,z+120,214,45,18,'Calcine')
        for i in range(9):
            x=u+(i-4)*22
            beam(p(x,13,z+121),p(x,99,z+85),22,7,'Ivory' if i%3==0 else c)
    else:
        t(u,65,z-105,304,151,14,'Ashlar')
        t(u,132,z-50,303,13,10,'Planks')
        for j in range(-8,9):
            x=u+j*18
            tube(p(x,132,z-99),p(x,132,z-51),4,'Ink',6)
        for a in (-1,1):
            t(u+142*a,72,z-52,9,119,10,'Planks')
            beam(p(u+108*a,12,z-178),p(u+108*a,107,z-110),17,23,'Planks')
        if kind%2==0:
            drape(p,u,136,z-49,115,132,(kind//3+int(z))%4,True)

def house(u,v,z,angle,width,height,count,index):
    p,t=local(site(u,v,z),-angle)
    plaster=['Limewash','Terra','Limewash','Rosewash','Limewash','Indigo'][index%6]
    m=['Verdigris','Planks','Slate','Verdigris'][index%4]
    t(0,-331,height/2,width,660,height,plaster)
    # Heavy raised returns frame an uneven parapet silhouette.
    for x in (-width/2+18,width/2-18):
        t(x,1,height*.5,37,24,height+29,'Ashlar')
    for h in range(195,int(height-90),319):
        for j in range(count):
            pos=width*((j+.5)/count-.5)
            variant=j+index+int(h/319)
            if variant%7==0:
                oriel(p,t,pos,h,min(221,width/count-43),'Planks' if j%2 else 'Verdigris')
            elif variant%5!=0:
                shutter(p,t,pos,h,variant,m)
            else:
                t(pos,7,h,109,9,146,'Hide')
                for n in range(-3,4):t(pos+n*14,18,h,10,15,139,m)
                block(p,pos,22,h-75,146,54,14,'Ashlar')
        t(0,6,h-135,width+6,36,22,'Calcine')
    t(0,-321,height,width+51,729,35,'Ashlar')
    t(0,-5,height+62,width+18,35,96,plaster)
    t(0,-5,height+119,width+25,46,18,'Calcine')
    if index%3!=2:
        dish(p,t,width*.29,height+116,index*1.71)
    if count>=3:
        condenser(p,t,width*(1/count-.5),326)
    # Rooftop header tanks, laundry wires and antenna arrays
    if index%2:
        a=width*.21
        tube(p(a,-195,height+23),p(a,-195,height+201),92,'Slate',18)
        for r in (40,85,190):
            tube(p(a,-195,height+r),p(a,-195,height+r+8),96,'Titanium',18)
    tube(p(-116,-87,height),p(-116,-87,height+352),3,'Ink',7)
    for j in range(4):
        tube(p(-205,-87,height+335-j*19),p(-34,-87,height+335-j*19),2,'Ink',6)

exec(Path(__file__).with_name('Gardens.py').read_text(encoding='utf-8'),globals())
exec(Path(__file__).with_name('Souk.py').read_text(encoding='utf-8'),globals())

exec(Path(__file__).with_name('Market.py').read_text(encoding='utf-8'),globals())

exec(Path(__file__).with_name('Arcade.py').read_text(encoding='utf-8'),globals())
exec(Path(__file__).with_name('Bazaar.py').read_text(encoding='utf-8'),globals())

exec(Path(__file__).with_name('Medina.py').read_text(encoding='utf-8'),globals())

exec(Path(__file__).with_name('Workshops.py').read_text(encoding='utf-8'),globals())

def skyline():
    medina()
    planting()
    # Frontages keyed to sightlines rather than an enclosing decorative ring.
    for i,args in enumerate([
        (661,124,968,-pi/2,1180,882,4),(740,124,1040,-pi/2,921,1284,3),
        (817,50,1030,-pi/2,1150,743,4),(903,51,1032,-pi/2,1070,1127,4),
        (938,125,962,pi,1550,841,5),(940,205,981,pi,1110,1154,4),
        (974,307,910,pi,1365,773,5),(927,413,931,pi,1131,1155,4),
        (953,580,937,pi,1290,976,4),(844,394,1068,0,1800,808,6),
        (717,312,992,pi/2,995,670,3),(800,312,972,pi/2,969,977,3),
        (671,360,1133,pi,846,921,3),(550,526,1160,pi,1290,1116,4),
        (607,335,1030,0,870,990,3),(613,185,1053,0,864,890,3),
        (211,90,944,-pi/2,1256,681,4),(52,110,880,0,1685,1075,6),
        (42,275,960,0,1394,884,4),(137,593,990,-pi/2,926,718,3),
        (60,705,980,0,2114,1155,6),(258,711,1138,pi,2180,880,7),
        (590,1002,988,pi/2,1490,991,4),(480,1000,1052,pi/2,1367,691,4),
        (359,1000,954,pi/2,1440,1130,5),(385,548,989,0,1570,700,5),
        (730,482,978,-pi/2,1302,971,4),(813,482,1040,-pi/2,952,610,3),
        (603,635,1139,-pi/2,1042,1240,3),(765,729,924,pi/2,1430,874,4),
        (840,720,930,pi/2,712,1290,2),(140,998,972,pi/2,2640,861,7)]):
        house(*args,i)
    for u,v,z,h in [(767,132,619,1041),(418,318,542,998),(946,363,372,1272),
                     (381,670,436,1230),(107,590,590,1220),(927,453,560,1017),
                     (183,86,645,862),(613,118,746,1175),(713,579,685,817),
                     (51,211,822,657),(913,52,689,878),(762,718,761,763),
                     (654,499,720,721),(925,397,647,894),(225,90,743,908)]:
        palm(u,v,z,h)
    for u,v,z,r in [(530,776,1422,565),(549,179,1148,428),(314,364,1020,348),
                     (337,732,1230,416),(637,554,1228,408),(960,428,1730,493)]:
        x,y,_=site(u,v,z)
        tube((x,y,z-64),(x,y,z+247),r,'Ashlar',16)
        for a in range(16):
            c=a*pi/8+pi/16
            p,t=local((x,y,z),c-pi/2)
            t(0,r*.983,134,r*.147,16,145,'Ink')
            for sgn in (-1,1):t(r*.10*sgn,r*.984,134,14,27,205,'Calcine')
        # One continuous copper shell without stacked coplanar caps.
        crown=V((x,y,z+244))
        profile=[(r*sin(j*pi/20),r*cos(j*pi/20)) for j in range(10)]
        turned(crown,profile+[(r,10)],'Verdigris',40)
        tube(crown+up*r,crown+up*(r+117),11,'Brass',10,3)
        arc(crown,r,13,24,'Brass')
    for a,b in [((939,286,1130),(760,310,1280)),((942,420,1140),(839,331,1260)),
                ((671,391,1420),(605,325,1340)),((760,131,1650),(930,213,1230)),
                ((633,304,1350),(931,159,1600)),((609,467,1330),(366,438,1060)),
                ((655,525,1070),(933,578,1290)),((951,640,1270),(731,724,1290))]:
        for d in range(3):
            def line(k):
                return site(*a).lerp(site(*b),k/18)+V((d*27,d*18,-(138+31*d)*sin(k*pi/18)))
            for j in range(18):tube(line(j),line(j+1),2.4,'Ink',6)


    # Distant fractured ridges step down into the pass behind A.
    for band in range(2):
        count=490
        rings=[]
        for level in range(10):
            row=[]
            for j in range(count):
                a=tau*j/count
                relief=sin(a*5+band)+.65*sin(a*11+2)+.48*sin(17*a)+.24*sin(41*a+1)
                ridge=2360+1140*band+465*relief+134*rng.random()+127*sin(31*a+.6*level)+77*sin(59*a+level)
                radius=11900+4300*band+level*550+166*rng.random()+576*sin(7*a+band)
                point=V((radius*cos(a),radius*sin(a),-750+(ridge+750)*min(1,level/8)))
                row.append(point)
            rings.append(row)
        for k in range(9):
            for j in range(count):
                a,b=rings[k],rings[k+1]
                n=(j+1)%count
                loop=[a[j],a[n],b[n],b[j]]
                # Interior-facing mountain faces, capped below the horizon.
                prism(loop,[v-V((0,0,65)) for v in loop],'Terra' if not band else 'Limewash')

    # Deep set, arched openings on the first storey. Segmented architraves
    # and flowered loggias break up large uninterrupted stone runs.
    for i,(u,v,z,angle,count) in enumerate([
        (685,135,495,-pi/2,2),(742,135,495,-pi/2,2),(835,57,495,-pi/2,4),
        (932,108,495,pi,4),(932,214,271,pi,1),(967,310,215,pi,2),
        (917,420,215,pi,3),(846,394,215,0,4),(949,538,215,pi,2),
        (949,652,-32,pi,3),(745,600,215,-pi/2,2),(782,714,215,pi/2,2),
        (670,355,495,pi,2),(548,546,345,pi,3),
        (598,470,345,pi/2,2),(613,167,495,0,1),(437,536,330,0,2),
        (511,199,-50,-pi/2,1),(543,295,-50,pi/2,2),(445,149,-50,-pi/2,2),
        (420,777,435,0,2),(591,776,435,0,1),(482,984,435,pi/2,4),
        (646,925,435,pi,3),
        (206,96,220,-pi/2,2),(57,123,302,0,3),(48,293,220,0,3),
        (246,114,220,pi,1),(246,203,220,pi,1),(258,704,220,pi,4),
        (68,710,220,0,4),(320,861,220,pi,2),(672,490,215,-pi/2,1)]):
        p,t=local(site(u,v,z),-angle)
        for j in range(count):
            x=(j-(count-1)*.5)*382
            wide=(i+j)%3==1
            m='Verdigris' if (i+j)%4==0 else 'Planks'
            bottom=15 if wide else 107
            radius=104 if wide else 76
            mid=224
            t(x,6,(mid+bottom)/2,2*radius,15,mid-bottom,'Ink')
            for a in range(12):
                u0=radius*((a+.5)/6-1)
                high=mid+sqrt(radius**2-u0**2)
                t(x+u0,16,(bottom+high)/2,radius/6-1.2,9,high-bottom,m if wide else 'Hide')
            pp=lambda a,b,h:p(x+a,b+22,h)
            lintel(pp,t,radius,'Calcine',mid,28,15)
            for sgn in (-1,1):
                t(x+sgn*(radius+11),20,(mid+bottom)/2,21,24,mid-bottom,'Ashlar')
                t(x+sgn*(radius+11),23,217,36,32,12,'Terra')
            if wide:
                for ht in (46,180,244):
                    t(x,23,ht,radius*1.92,5,8,'Ink')
                    for n in (-1,1):tube(p(x+n*71,26,ht),p(x+n*71,29,ht),3,'Brass',6)
            else:
                t(x,24,bottom,219,54,19,'Calcine')
                for ht in (140,182,224):
                    t(x,24,ht,2*radius,5,5,'Ink')
                for n in range(-3,4):
                    t(x+n*19,24,187,5,5,159,'Ink')
            # Heavy corbels hold the alternating shutters and projecting sills.
            if j%2:
                shutter(p,t,x,534,j*3+2,'Verdigris')
            if (i+j)%4==0:
                window_garden(p,t,x,j%2)
