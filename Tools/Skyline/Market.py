"""Movable street goods. The layout and Blender instances share one list.
Asset origins are rotation centres. Position, yaw and parent index are exported
in Unreal centimetres before Blender's handedness conversion."""
exec(Path(__file__).with_name('Kiln.py').read_text(encoding='utf-8'),globals())
goods=[]
fruit_types=['Orange','LimeFruit','Apple','Lemon']
fruit_colors=['Tangerine','Citrus','Madder','Marigold']

def stock(key,o,yaw=0,parent=-1):
    if key=='Roll':
        # Turn the loose ends to different angles. Preserve each standing footprint.
        yaw+=1.75*sin(o.x*.16+o.y*.13)
    goods.append((key,o,yaw,parent))
    return len(goods)-1

def load_basket(o,yaw,key):
    parent=stock('Basket',o+up*10,yaw)
    for j,(span,h,n) in enumerate([(13,19,8),(7,28,4),(0,37,1)]):
        for k in range(n):
            a=tau*k/n+yaw+j*.81
            stock(key,o+radial(a)*span+up*h,a,parent)

def fruit_box(o,yaw,key):
    # A shallow stack, slightly offset so the individual stalks catch light.
    p,t=local(o,yaw)
    parent=stock('Produce',p(0,0,15),yaw)
    for j in range(3):
        for i in range(5):
            stock(key,p((i-2)*12,(j-1)*12,30+2*sin(i+j)),yaw+i+j,parent)
    for i in range(4):
        stock(key,p((i-1.5)*12,5,39+sin(i)),yaw+i,parent)

def market_stands():
    # Curbside clusters. Keep both planting circles and all door throats free.
    for j,(u,v,z,a) in enumerate([
            (487,984,435,-pi/2),(782,714,215,-pi/2),(853,57,495,pi/2),
            (696,135,495,pi/2),(846,433,215,0),(917,416,215,pi),
            (48,277,220,0),(203,96,220,pi/2),(68,690,220,0),
            (258,702,220,pi),(665,490,215,pi/2),(780,600,215,pi/2),
            (949,657,-32,pi),(572,470,345,-pi/2),(646,936,435,pi),
            (967,265,215,pi),(932,103,495,pi),(320,850,220,pi)]):
        p,t=local(site(u,v,z),a)
        fruit_box(p(-52,53,0),a-.12,fruit_types[j%4])
        fruit_box(p(24,48,0),a+.05,fruit_types[(j+2)%4])
        load_basket(p(88,50,0),a,fruit_types[(j+1)%4])
        stock('Bottle',p(64,80,15),a)
        stock('Tin',p(83,83,12),a)
        if j%2==0:stock('Flowers',p(-114,47,22),a)
        else:stock('Jug',p(-112,51,29),a)
    # A second market row on the spawn terraces and the two wider squares.
    for u,v,z,a in [(505,984,435,-pi/2),(879,57,495,pi/2),
                     (48,344,220,0),(917,378,215,pi),(68,764,220,0),
                     (420,788,435,0),(258,775,220,pi),(684,490,215,pi/2)]:
        p,t=local(site(u,v,z),a)
        stock('Cactus',p(-40,41,35),a)
        stock('Bottle',p(-8,66,15),a)
        stock('Bottle',p(10,66,15),a)
        stock('Jug',p(32,44,29),a)
        load_basket(p(80,43,0),a,'Orange')

def produce_model(o):
    p,t=local(o,0)
    for j in range(5):t(0,(j-2)*8,-13,66,7.8,3,'Planks')
    for s in (-1,1):
        for d in (-1,1):
            t(30*s,18*d,0,5,5,30,'Lime')
            for h in (-7,4,12):
                tube(p(30*s,21*d,h),p(30*s,23*d,h),1,'Ink',6)
        for z in (-9,1,11):
            t(0,21*s,z,67,3,8,'Planks')
            t(32*s,0,z,3,42,8,'Planks')
        t(0,23*s,1,21,1,10,'Ivory')
        tube(p(0,23*s,1),p(0,24*s,1),4,'Tangerine',10)
        beam(p(0,25*s,3),p(5,25*s,5),1,2,'Leaf')

def individual_fruit(o,c):
    turned(o,[(-6,2),(-5,4),(-2,5.7),(1,6),(4,5),(5.75,2.8),(5.2,.9)],c,10)
    tube(o+up*5,o+up*7,.57,'Olive',5)
    leaf(o+up*6,o+up*7+radial(.87)*7,2.1,'Leaf')

def split_fruit(o,c):
    turned(o,[(-4,2),(-2,4.9),(0,5.8),(2,6)],c,12)
    tube(o+up*2,o+up*2.45,5.55,'Ivory',12)
    for j in range(7):
        a=j*tau/7
        wedge=[o+radial(b)*r+up*2.48 for b,r in ((a,.6),(a+.08,4.95),(a+.76,4.95))]
        prism(wedge,[v+up*.45 for v in wedge],c)

def market_assets():
    market_stands()
    kiln()
    zero=V((0,0,0))
    assets={}
    def save(key):
        ob=mesh('SM_SC_Loose'+key)
        assets[key]=ob.data
        bpy.data.objects.remove(ob,do_unlink=True)
    for key,c in zip(fruit_types,fruit_colors):
        individual_fruit(zero,'Peel')
        save(key)
        split_fruit(zero,c)
        save(key+'Half')
    basket(-up*10,20,None,0)
    save('Basket')
    produce_model(zero)
    save('Produce')
    for key,h in pot_heights.items():
        at=glazed_vessel(key,h)
        first,prior=len(verts),len(faces)
        if key=='Cactus':aloe(at,87)
        if key=='Flowers':marigolds(at)
        if key=='Tree':lemon(at)
        # Recover this exact planting after its ceramic shell breaks.
        foliage=[v-at for v in verts[first:]]
        fs=[tuple(i-first for i in f) for f in faces[prior:]]
        mats=cols[prior:]
        save(key)
        if key!='Jug':
            verts.extend(foliage)
            faces.extend(fs)
            cols.extend(mats)
            turned(zero,[(-16,6),(-9,10),(0,12)],'Planks',11)
            save(key+'Roots')
        for band in range(3):save(sherd(key,band,h))
    turned(zero,[(-2.5,1),(-1.6,2.1),(1.5,2.8),(2.5,1)],'Planks',6)
    save('Soil')
    turned(zero,[(-15,4),(-13,5),(4,5),(8,2),(14,1.8),(15,2.4)],'Glass',12)
    tube(-up*9,up*1,5.1,'Ivory',12)
    tube(up*14,up*16,2.3,'Brass',10)
    save('Bottle')
    turned(zero,[(-12,9),(-11,10),(11,10),(12,9)],'Titanium',16)
    tube(-up*8,up*9,10.2,'Madder',16)
    for h in (-8,6):arc(up*h,10.4,1,2,'Ivory',n=16)
    save('Tin')
    tea_service(*local(-up*26,0),part='Table')
    save('Table')
    tea_service(*local(-up*69,0),part='Kettle')
    save('Kettle')
    turned(zero,[(-6,3),(0,3.8),(5,5),(5,4),(2,3)],'Glass',10)
    arc(up*2,4.7,1,2,'Brass',n=12)
    save('Cup')
    for side in (-1,1):
        tea_corner(V((-72*side,0,-20)),0,side)
        save('RedSeat' if side>0 else 'TealSeat')
    sack('Marigold')
    save('Spice')
    sack('Madder')
    save('Sumac')
    hamper()
    save('Hamper')
    rolled_rug()
    save('Roll')
    # Keep unplaced halves in the object library for inspection.
    lines=['// Generated by Tools/Skyline/Market.py. World cm, yaw in degrees, support index.']
    for key,pos,angle,parent in goods:
        obj=link(key,assets[key])
        obj.location=mirror(pos)
        obj.rotation_euler.z=-angle
        lines.append('    {E::%s,%.3f,%.3f,%.3f,%.3f,%d},'%(key,*pos,degrees(angle),parent))
    for data in assets.values():data.use_fake_user=True
    (out/'MarketLayout.inl').write_text('\n'.join(lines)+'\n')

