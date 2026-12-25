"""Hand-built market props. Centimetre profiles, local X along the curb.
Loaded into the Blender scene with the same primitives as the architecture."""

def loft(rings,m,closed=False):
    n=len(rings[0])
    fs=[]
    for i in range(len(rings) if closed else len(rings)-1):
        a,b=i*n,(i+1)%len(rings)*n
        for j in range(n):
            k=(j+1)%n
            fs.append((a+j,a+k,b+k,b+j))
    if not closed:
        fs.extend([tuple(reversed(range(n))),tuple(range(a+n,a+2*n))])
    poly([v for ring in rings for v in ring],fs,m)

def rail(points,r,m,n=6):
    for a,b in zip(points,points[1:]):tube(a,b,r,m,n)

def rim(p,x,y,z,r,w,d,m,start=0,span=tau,steps=36):
    closed=span==tau
    rings=[]
    for j in range(steps+int(not closed)):
        t=start+span*j/steps
        rings.append([p(x+(r+w*cos(a))*cos(t),y+d*sin(a),z+(r+w*cos(a))*sin(t))
                      for a in [k*tau/10 for k in range(10)]])
    loft(rings,m,closed)

def scooter(o,yaw,paint='Enamel'):
    p,t=local(o,yaw)
    def shell(profile,m):
        # Stations along the body, each with its own height and beam.
        rings=[]
        for x,z,r,h in profile:
            rings.append([p(x,r*cos(a),z+h*sin(a)) for a in [i*tau/24 for i in range(24)]])
        loft(rings,m)
    for x in (-61,61):
        rim(p,x,0,23,18,5,5.6,'Ink')
        for s in (-1,1):
            rim(p,x,s*4.8,23,17,1.85,.9,'Ivory')
            rim(p,x,s*4.2,23,14,1.35,1.25,'Titanium')
            for i in range(9):
                a=i*tau/9
                tube(p(x+4*cos(a),s*3.7,23+4*sin(a)),
                     p(x+14*cos(a+.35),s*3,23+14*sin(a+.35)),1.15,'Titanium',6)
        tube(p(x,-8,23),p(x,8,23),5.7,'Titanium',20)
        tube(p(x,-9,23),p(x,9,23),3.1,'Brass',8)
    # Curved mudguard with rolled edge. The fork runs behind the leg shield.
    rim(p,61,0,23,25,2.7,9.8,paint,-.07,pi+.3,30)
    for side in (-1,1):
        rim(p,61,side*9,23,24,.9,.9,'Bone',0,pi,24)
        tube(p(61,side*7,23),p(49,side*7,58),2.8,'Titanium',10)
        tube(p(55,side*7,40),p(45,side*7,70),3.6,paint,12)
        tube(p(-44,side*7,26),p(-61,side*7,23),3.9,'Slate',10)
        # Kickstand.
        tube(p(-19,side*6,24),p(-26,side*16,1.1),1.6,'Ink',8)
    shell([(-87,49,3,3),(-84,49,11,9),(-72,50,17,15),(-48,49,20,20),
           (-31,47,20,22),(-19,44,17,19),(-8,37,15,14),(2,27,13,6)],paint)
    shell([(-77,68,6,2),(-73,69,15,5),(-58,70,19,6),(-39,69,18,6),
           (-30,67,17,6),(-19,67,15,6),(-13,67,11,5),(-11,66,4,2)],'Hide')
    for k in range(8):
        x=-67+6*k
        t(x,0,75-(k/7)*2.7,1,18,1.2,'Hide')
    for s in (-1,1):
        rail([p(x,s*y,z) for x,y,z in [(-78,4,67),(-72,15,67),(-59,19,68),
              (-39,18,67),(-24,16,65),(-13,11,65)]],.75,'Lime')
        # Pressed engine cowl and recessed ventilation slots.
        rings=[]
        for y,scale in [(9,.99),(16,1),(21,.92),(24,.74),(25,.17)]:
            rings.append([p(-52+scale*31*cos(a),s*y,43+scale*(15*sin(a)+3*cos(a)))
                          for a in [k*tau/24 for k in range(24)]])
        loft(rings,paint)
        for i in range(5):
            beam(p(-68+i*4.5,s*24.5,39),p(-64+i*4.5,s*24.5,48),1.1,1.8,'Ink')
        rail([p(x,s*y,z) for x,y,z in [(-79,17,46),(-68,22,53),(-52,22,56),
              (-34,22,55),(-25,19,52)]],.72,'Titanium')
        tube(p(-39,s*24,45),p(-39,s*26,45),3,'Brass',14)
        tube(p(-39,s*26,45),p(-39,s*26.5,45),1.9,'Ivory',12)
        tube(p(-83,s*16,20),p(-38,s*16,22),4,'Titanium',14,3)
        tube(p(-87,s*16,20),p(-83,s*16,20),2,'Ink',10)
        rail([p(x,16*s,z) for x,z in [(-16,27),(0,23),(23,24),(32,33)]],1.15,'Titanium')
    t(6,0,24,49,32,4,paint)
    for k in range(-2,3):t(10,k*5,26.4,31,1.8,1,'Ink')
    # Swept monocoque leg shield. A bead follows the entire outside edge.
    shield=[(22,24,14),(29,28,17),(37,39,20),(43,59,24),(44,79,23),(43,89,20),(41,93,15)]
    def edge(x,z,w,k):return p(x-8*k*k,w*k,z)
    for (x,z,w),(xx,zz,ww) in zip(shield,shield[1:]):
        for k in range(-8,8):
            ring=[edge(x,z,w,k/8),edge(x,z,w,(k+1)/8),
                  edge(xx,zz,ww,(k+1)/8),edge(xx,zz,ww,k/8)]
            prism(ring,[q+p(-2,0,0)-o for q in ring],paint)
    for s in (-1,1):
        rail([edge(*row,s) for row in shield],1,'Ivory')
    rail([edge(*shield[-1],k/8) for k in range(-8,9)],1,'Ivory')
    tube(p(46,0,44),p(37,0,101),5,'Titanium',16)
    tube(p(45,0,52),p(45,0,85),6,paint,14,4)
    for i in range(4):t(50.5,0,60+4*i,1.6,7,1.4,'Ivory')
    shell([(27,101,5,4),(34,102,11,9),(43,102,11,10),(50,102,9,9)],paint)
    tube(p(50,0,102),p(53,0,102),9,'Titanium',24)
    tube(p(53,0,102),p(54,0,102),7.8,'Windows',24,6.5)
    tube(p(32,0,106),p(30,0,110),4.4,'Glass',16)
    for s in (-1,1):
        tube(p(37,s*6,102),p(31,s*24,102),3.3,paint,10,2)
        tube(p(31,s*24,102),p(26,s*36,102),2.6,'Ink',12)
        tube(p(33,s*22,102),p(32,s*35,100),.85,'Bone',7)
        rail([p(33,s*21,103),p(38,s*24,115),p(38,s*34,122)],1,'Titanium')
        tube(p(36,s*36,123),p(39,s*36,123),6.1,'Titanium',18,5.5)
        tube(p(35,s*36,123),p(36,s*36,123),5.3,'Glass',18)
        tube(p(-69,s*14,56),p(-75,s*14,80),1.3,'Titanium',8)
        tube(p(-76,s*14,80),p(-90,s*14,80),1.3,'Titanium',8)
    for i in range(4):tube(p(-75-i*5,-14,80),p(-75-i*5,14,80),1,'Bone',8)
    t(-86,0,52,4,14,6,'Madder')
    t(-84,0,41,2,17,10,'Ivory')


def basket(o,r,fruit,seed):
    R=random.Random(seed)
    turned(o,[(0,.68*r),(3,.78*r),(14,r),(17,r),(17,r-2),(13,r-2)],'Oxide',16)
    for i in range(5):
        h=2+i*3.5
        arc(o+up*h,r*(.73+.27*i/4),2,2.4,'Lime' if i%2 else 'Brass',n=20)
    for j in range(14):
        a=j*tau/14
        tube(o+radial(a)*r*.72,o+radial(a)*r*1.02+up*17,1,'Lime',5)
    if not fruit:return
    for j,(span,height,n) in enumerate([(r*.69,17,10),(r*.36,24,5),(0,31,1)]):
        for k in range(n):
            a=tau*k/n+j
            q=o+radial(a)*span+up*(height+R.uniform(-1,1))
            turned(q,[(-5,3),(-3,5.3),(1,5.9),(5,4),(6,1.9)],fruit,8)
            if k%3==0:leaf(q+up*6,q+up*9+radial(a)*9,2.9,'Leaf')

def parasol(p,h,r,shade):
    # Alternating sewn gores over curved ribs, each ending in a scallop.
    tube(p(0,0,76),p(0,0,h),3,'Planks',14)
    turned(p(0,0,h),[(-7,8),(2,7),(6,3),(10,4),(16,1.5)],'Brass',12)
    for i in range(12):
        a=i*tau/12
        def cloth(u,t,drop=0):
            angle=a+u*tau/12
            radius=r*t*(1+.027*sin(pi*u)*t)
            return p(radius*cos(angle),radius*sin(angle),
                     h-r*(.54*t-.16*t*t)-6*t*sin(pi*u)-drop)
        c=('Sienna' if shade=='Madder' else 'Slate') if i%2==0 else 'Flax'
        for j in range(6):
            u=j/6
            b=(j+1)/6
            for t,v in ((.05,.32),(.32,.64),(.64,1)):
                patch=[cloth(u,t),cloth(b,t),cloth(b,v),cloth(u,v)]
                prism(patch,[q-up*1.6 for q in patch],c)
            def hem(w):return cloth(w,1,11+9*sin(pi*w))
            patch=[cloth(u,1),cloth(b,1),hem(b),hem(u)]
            prism(patch,[q+radial(a+.25)*1.3 for q in patch],c)
            tube(hem(u),hem(b),1,'Marigold',5)
        rail([cloth(0,t)-up*2 for t in (.03,.32,.64,1)],1.6,'Planks')
        tube(p(0,0,h-63),cloth(0,.64)-up*2,1.1,'Brass',6)
        end=cloth(0,1,11)
        tube(end,end-up*8,1,'Brass',6,2)
        tube(end-up*8,end-up*14,2,'Marigold',8,4)

def fruit_cart(o,yaw,shade='Madder',live=False):
    p,t=local(o,yaw)
    # The handcart rests on two iron-shod wheels and a pair of folding legs.
    tube(p(-25,-65,40),p(-25,65,40),5,'Ink',12)
    for side in (-1,1):
        y=side*56
        rim(p,-25,y,40,36,3.6,4.3,'Planks')
        rim(p,-25,y,40,39,1.35,4,'Ink')
        rim(p,-25,y+side*4,40,36,1.4,.95,'Brass')
        for j in range(14):
            a=j*tau/14
            tube(p(-25,y,40),p(-25+35*cos(a),y,40+35*sin(a)),2.4,'Lime',7,1.6)
        tube(p(-25,y-8,40),p(-25,y+8,40),9,'Planks',14)
        tube(p(-25,y+side*8,40),p(-25,y+side*10,40),6,'Brass',10)
        beam(p(-49,side*33,73),p(-25,side*33,40),9,11,'Ink')
        beam(p(3,side*33,73),p(-25,side*33,40),9,11,'Ink')
        beam(p(58,side*34,73),p(68,side*34,3),8,9,'Planks')
        t(68,side*34,3,14,12,6,'Ink')
        beam(p(-80,side*33,69),p(130,side*33,76),9,10,'Planks')
        tube(p(129,side*33,76),p(163,side*33,81),4.1,'Planks',12,3)
        for x in (-90,-62,0,62,90):
            t(x,48*side,87,6,6,32,'Planks')
            tube(p(x,side*50,93),p(x,side*52,93),1.7,'Brass',8)
        for k in range(2):
            t(0,side*44,82+k*11,185,5,10,'Verdigris')
            t(90*side,0,82+k*11,5,86,10,'Verdigris')
        t(0,side*45,100,192,9,4,'Planks')
    for j in range(9):t((j-4)*20,0,75,19.7,92,5,'Planks')
    t(0,0,84,176,83,13,'Planks')
    for k,fruit in enumerate(['Tangerine','Citrus','Madder','Marigold','Madder','Tangerine','Citrus','Tangerine']):
        at=p(((k%4)-1.5)*43,21 if k<4 else -21,91)
        if live:load_basket(at,yaw,fruit_types[fruit_colors.index(fruit)])
        else:basket(at,20,fruit,k)
    parasol(p,298,114,shade)

def tea_service(p,t,part=None):
    if part!='Kettle':
        # Hammered brass tea kettle, round tray and six narrow painted glasses.
        tube(p(0,0,0),p(0,0,6),27,'Planks',24,30)
        for k in range(8):
            a=k*pi/4
            x,y=27*cos(a),27*sin(a)
            beam(p(x,y,4),p(.78*x,.78*y,27),5,5,'Planks')
            beam(p(.78*x,.78*y,27),p(x,y,48),5,5,'Planks')
        tube(p(0,0,45),p(0,0,49),30,'Planks',32,32)
        tube(p(0,0,49),p(0,0,51),36,'Brass',32,39)
        arc(p(0,0,52),38,2,3,'Brass',n=32)
    if part=='Table':return
    turned(p(0,0,51),[(0,9),(3,10),(7,14),(14,14),(20,9),(23,7),
           (27,10),(30,8),(33,3),(36,2),(39,3),(41,1)],'Brass',20)
    for z,r in ((57,13.3),(63,14),(67,12.6),(78,10)):
        arc(p(0,0,z),r,.9,1,'Bone',n=28)
    rail([p(10+11*sin(j*pi/12),0,65+7*cos(j*pi/12)) for j in range(13)],1.6,'Hide')
    for j in range(20):
        a=tau*j/20
        o=p(14*cos(a),14*sin(a),60)
        bud(o,1,'Verdigris')
    for i in range(8):
        def spout(q):return p(-10-q*16,0,60+20*q+2*sin(q*tau))
        tube(spout(i/8),spout((i+1)/8),4-i*.32,'Brass',9,4-(i+1)*.32)
    if part=='Kettle':return
    for j in range(6):
        a=(j+.5)*tau/6
        o=p(29*cos(a),29*sin(a),51)
        turned(o,[(0,3),(6,3.8),(11,5),(11,4),(8,3)],'Glass' if j%2 else 'Madder',10)
        arc(o+up*8,4.7,1,2,'Brass',n=12)

def tea_corner(o,yaw,seat=None):
    p,t=local(o,yaw)
    if seat is None:tea_service(p,t)
    for side in ((seat,) if seat else (-1,1)):
        base=p(72*side,0,0)
        turned(base,[(0,23),(6,28),(29,30),(36,26),(40,17),(41,5)],
               'Madder' if side==1 else 'Verdigris',20)
        for z,r in [(9,28),(28,30),(36,26)]:
            arc(base+up*z,r,1.6,2,'Lime',n=20)
        for k in range(12):
            a=k*tau/12
            def stitch(r,z,w=0):return base+radial(a+w)*r+up*z
            rail([stitch(3,42),stitch(17,40.4),stitch(26,36),stitch(30,29),
                  stitch(29,18),stitch(28,8)],.6,'Lime')
            for d in (-1,1):
                rail([stitch(29,12),stitch(30,19,d*.14),stitch(30,26)],.71,'Ivory')
        turned(base+up*40,[(0,3),(3,2)],'Brass',10)


def prop_studio():
    # Spare editable copies in a second scene. Only assembled streets ship.
    stage=scene('02 • Market props')
    for name,build,at in [('Step-through scooter',scooter,(-226,0,0)),
                          ('Citrus handcart',fruit_cart,(60,0,0)),
                          ('Tea tray and poufs',tea_corner,(349,0,0))]:
        build(V((0,0,0)),pi)
        ob=mesh(name,fbx=False)
        ob.location=at
    camera(stage,(0,782,320),(34,0,95))
    stage.camera.data.lens=30
    stage.world.color=(.74,.84,1)
    stage.render.engine='CYCLES'
    stage.cycles.samples=16
