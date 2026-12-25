"""Nightshift. Non-colliding replacement finishes for two surveyed CTF maps.
All coordinates and thresholds are in Unreal centimetres, before reflection.
"""
import numpy as np

night_scale={'Rainstone':612,'Keel':306,'Ceramica':360,'Brine':835,'Regolith':976,'Talus':1350}
sides=(-1,1)
def night_materials():
    # Independent seamless maps. Pigment / roughness in RGBA and tangent normal.
    n=2048
    seed=np.random.default_rng(570)
    axis=np.arange(n,dtype='f')/n
    def noise(nx,ny=None):
        ny=ny or nx
        g=seed.standard_normal((ny,nx),dtype='f')
        def indices(k):
            v=axis*k
            a=v.astype('i')
            return a,(a+1)%k,v%1
        a,b,t=indices(nx)
        p,q,f=indices(ny)
        r=g[:,a]*(1-t)+g[:,b]*t
        return r[p]*(1-f[:,None])+r[q]*f[:,None]
    for key,pigment,metal in [('Rainstone',(.37,.409,.445),.09),
                              ('Keel',(.286,.351,.425),.57),
                              ('Ceramica',(.78,.761,.70),.26)]:
        road=key=='Rainstone'
        rivet=key=='Keel'
        grain=noise(1024)
        pits=np.maximum(0,noise(750)-1.1)
        cloud=noise(7)+.62*noise(16)+.4*noise(48)+.17*noise(128)
        streak=noise(180,6)+noise(490,15)*.55
        x,y=np.meshgrid(axis*4,axis*(4 if road else 6))
        x=(x+.5*(np.floor(y)%2) if road else x)%1
        y=y%1
        u,v=np.minimum(x,1-x),np.minimum(y,1-y)
        edge=np.minimum(u,v*(1 if road else .67))
        if road:edge+=.002*grain+.003*noise(266)
        seam=np.clip(2-edge*206,0,1)
        bevel=np.clip(1-abs(edge-.012)*143,0,1)
        pin=np.hypot(u-.06,(v-.082)*.67)
        bolt=np.clip((.018-pin)*480,0,1) if not road else 0
        if rivet:
            seam=np.maximum(seam,np.clip(2-abs(v-.23)*332,0,1)*(u>.16))
        worn=np.clip(bevel*.83+.34*noise(470)-.38,0,1)
        wet=np.clip(-.22+1.25*noise(6,11)+.49*cloud+.13*noise(118),0,1) if road else 0
        val=(1+(.092 if road else .046)*cloud+.031*grain-.17*pits
             +.037*streak-.61*seam+.23*bevel-.27*bolt-.22*wet)
        rough=(.55 if road else .36)+.055*cloud+.038*grain+.07*seam-.29*wet
        height=(grain*.075-.24*pits+.085*streak)*(1-.84*wet)-1.7*seam+.29*bevel-.79*bolt
        normal=np.stack([np.roll(height,1,j)-np.roll(height,-1,j) for j in (1,0)]+[np.ones_like(x)],axis=2)
        normal/=np.linalg.norm(normal,axis=2)[:,:,None]
        paint=val[:,:,None]*np.array(pigment,dtype='f')+worn[:,:,None]*.17
        yarn_material(key,textile_map(key,np.dstack((paint,np.clip(rough,.13,.94)))),
                      textile_map(key+'_N',np.dstack((normal*.5+.5,np.ones_like(x)))))
        bpy.data.materials[key].node_tree.nodes.get('Principled BSDF').inputs['Metallic'].default_value=metal
    if any(p.stem=='FacingWorlds' for p in paths):
        # Fractured basalt and lighter oxide deposits. Separate the albedo
        # and relief so the cracks stay legible under grazing light.
        rock=np.random.default_rng(7124)
        def band(k):
            a=np.arange(n,dtype='f')*k/n
            i=a.astype('i')
            j=(i+1)%k
            f=a-i.astype('f')
            f=f*f*(3-2*f)
            g=rock.standard_normal((k,k),dtype='f')
            b=g[:,i]*(1-f)+g[:,j]*f
            return b[i]*(1-f[:,None])+b[j]*f[:,None]
        layer=sum(band(k)*(.58**i) for i,k in enumerate((5,10,20,40,80,160,320)))
        grit=band(640)+.69*band(1210)
        line=np.exp(-np.abs(layer+.015*grit)*31)
        quartz=np.exp(-np.abs(layer-.73)*62)
        chip=np.maximum(0,band(280)+.52*grit-1.29)
        h=6*layer+band(80)*.49+grit*.19-1.03*line-.71*chip
        shade=np.clip(.86+.066*layer+.048*grit+.043*band(23)-.265*line+.121*quartz-.13*chip,.29,1.26)
        normal=np.stack([np.roll(h,1,j)-np.roll(h,-1,j) for j in (1,0)]+[np.ones_like(h)],axis=2)
        normal/=np.linalg.norm(normal,axis=2)[:,:,None]
        yarn_material('Regolith',textile_map('Regolith',np.dstack((shade*.71,shade*.602,shade*.484,.73+.059*layer))),
                      textile_map('Regolith_N',np.dstack((normal*.5+.5,np.ones_like(h)))))
        seams=band(7)+band(21)*.41+band(96)*.148
        strata=np.sin(axis[:,None]*tau*13+seams*1.7)
        split=np.maximum(0,strata-.45)+np.exp(-abs(seams)*13)
        ridge=band(68)*.5+band(183)*.25+grit*.18+seams*4-2.2*split
        rocktone=np.clip(.74+.09*seams+.066*grit+.09*band(74)-.255*split,.12,1.25)
        tangent=np.stack([np.roll(ridge,1,j)-np.roll(ridge,-1,j) for j in (1,0)]+[np.ones_like(ridge)],axis=2)
        tangent/=np.linalg.norm(tangent,axis=2)[:,:,None]
        yarn_material('Talus',textile_map('Talus',np.dstack((rocktone*.56,rocktone*.39,rocktone*.273,.85+.02*grit))),
                      textile_map('Talus_N',np.dstack((tangent*.5+.5,np.ones_like(ridge)))))
    if any(p.stem=='2Fort' for p in paths):
        # Wind-driven ripples at three scales, tileable on the channel plane.
        swash=noise(18,46)+.47*noise(43,132)+.123*noise(92,256)
        coat=np.clip(.85+.13*swash+.105*noise(5),.45,1.4)
        depth=swash*1.45
        normal=np.stack([np.roll(depth,1,j)-np.roll(depth,-1,j) for j in (1,0)]+[np.ones_like(depth)],axis=2)
        normal/=np.linalg.norm(normal,axis=2)[:,:,None]
        yarn_material('Brine',textile_map('Brine',np.dstack((coat*.102,coat*.294,coat*.32,.19+coat*.048))),
                      textile_map('Brine_N',np.dstack((normal*.5+.5,np.ones_like(depth)))))
        bpy.data.materials['Brine'].node_tree.nodes.get('Principled BSDF').inputs['Metallic'].default_value=.32
    for key,col,m,r,e in [
        ('Vermilion',(.58,.061,.026),.33,.38,0),('Lapis',(.014,.21,.49),.36,.29,0),
        ('NeonPink',(1,.033,.28),.1,.2,3.4),('Jade',(.015,.9,.65),.1,.2,2.5),
        ('AmberPaint',(.92,.4,.038),.24,.38,0),('Midnight',(.016,.032,.064),.48,.3,0),
        ('Distance',(.23,.46,.8),.13,.37,.6),('Lantern',(.95,.42,.22),.15,.37,.6),
        ('Soot',(.036,.043,.059),.14,.71,0),('InkGlass',(.026,.067,.116),.49,.16,.27)]:
        color(key,col,m,r,e)

def faction(s):
    return ('Vermilion','Rose','A') if s<0 else ('Lapis','BlueArc','B')

def chamfer(at,d,cut,mat):
    x,y,z=at
    a,b,c=[q/2 for q in d]
    r=min(cut,a*.94,b*.94)
    path=[(-a+r,-b),(a-r,-b),(a,-b+r),(a,b-r),(a-r,b),(-a+r,b),(-a,b-r),(-a,-b+r)]
    prism(*[[(x+i,y+j,z+k) for i,j in path] for k in (-c,c)],mat)

def cord(a,b,sag,radius,m,parts=14):
    def at(u):return V(a).lerp(V(b),u)-V((0,0,sag*4*u*(1-u)))
    for i in range(parts):tube(at(i/parts),at((i+1)/parts),radius,m,7)

def wall(x,y,z,dx,dy):
    # Local right, outward normal and up as seen by an approaching player.
    def p(a,b,c):return V((x+dy*a+dx*b,y-dx*a+dy*b,z+c))
    def block(a,b,c,w,d,h,m):box(p(a,b,c),(w,d,h),m,atan2(-dx,dy))
    return p,block

def sign(p,words,a,b,c,h,m):
    # Tessellate Blender's built-in outline font. Thin caps stand off the fascia.
    f=bpy.data.curves.new('Sign','FONT')
    f.body=words
    f.extrude=.46
    f.align_x='CENTER'
    f.align_y='CENTER'
    f.size=h
    f.resolution_u=4
    o=link('Type',f)
    geom=bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    geom.calc_loop_triangles()
    vs=[p(a+v.co.x,b+v.co.z,c+v.co.y) for v in geom.vertices]
    # Local horizontal and vertical basis has outward cross product.
    poly(vs,[tuple(t.vertices) for t in geom.loop_triangles],m)
    bpy.data.meshes.remove(geom)
    bpy.data.objects.remove(o,do_unlink=True)
    bpy.data.curves.remove(f)

def flywheel(p,a,b,c,r,accent):
    hub=p(a,b,c)
    normal=(p(0,1,0)-p(0,0,0))
    axis='X' if abs(normal.x)>.5 else 'Y'
    tube(hub,hub+normal*3,r,'Midnight',40)
    for rad,w,offset,m in [(1,.073,4,'Titanium'),(.91,.021,5,accent),(.37,.046,5,'Brass')]:
        arc(hub+normal*offset,r*rad,w*r,3,m,axis=axis,n=48)
    for j in range(14):
        t=j*tau/14
        def tip(t,l):return p(a+r*l*cos(t),b+4,c+r*l*sin(t))
        beam(tip(t,.4),tip(t+.31,.84),.116*r,2,'Titanium')
    tube(hub+normal*4,hub+normal*8,r*.28,'Keel',24,r*.22)

def night_casing(x,y,z,w,d,h,sg,index,space=False):
    team,light,letter=faction(sg)
    chamfer((x,y,z),(w,d,h),min(15,w*.08),'Keel')
    top=z+h/2
    for off in [-1,1]:
        chamfer((x,y,z+off*(h*.5-6)),(w+3,d+3,9),10,'Titanium')
    chamfer((x,y,top+1),(w-14,d-14,2),9,team)
    for dx,dy,L,D in [(1,0,d,w),(-1,0,d,w),(0,1,w,d),(0,-1,w,d)]:
        p,t=wall(x+dx*D*.5,y+dy*D*.5,z,dx,dy)
        for signum in sides:
            t(signum*(L/2-20),1,0,9,4,h-20,team)
            for high in sides:
                t(signum*(L/2-20),3.7,high*(h*.5-24),12,3,19,'Soot')
                tube(p(signum*(L/2-20),5,high*(h*.5-24)),p(signum*(L/2-20),6,high*(h*.5-24)),3,'Brass',6)
        if L<86:continue
        count=max(1,round((L-54)/160))
        span=(L-54)/count
        for j in range(count):
            v=(j-(count-1)*.5)*span
            t(v,1,0,span-4,3,h-35,'Midnight')
            t(v,3,4,span-11,2,h-56,team if j==0 else 'Keel')
            t(v,5,h*.5-28,span-18,3,5,light)
            if not space and j%3==1 and h>200 and index%2:
                flywheel(p,v,4,6,min(span*.37,h*.25),'Sunset')
            else:
                t(v,5,-.26*h,span-14,4,.21*h,'Soot')
                for k in range(4):
                    t(v,8,h*(-.34+k*.05),span-19,4,h*.018,'Titanium')
                if j%3==0:
                    sign(p,letter+str(index),v,6,.08*h,min(span*.56,h*.39),'Bone')
                else:
                    for k in range(4):
                        u=v+(k-1.5)*span*.14
                        beam(p(u-5,6,-7),p(u+5,6,26),5,4,'AmberPaint')
        if h>215:
            for high in sides:
                t(0,4,high*(h*.5-16),L-42,4,5,'Brass')

def track(start,end,width,team,light,fort):
    # Recess the main slab so that tread crests follow the walkable plane.
    direction=V(end)-V(start)
    L=direction.length
    step=direction.normalized()
    q=Q((0,1,0),-atan2(step.z,step.x))
    def plate(a,b,c,l,d,h,m):
        box(V(start)+q@V((a,b,c)),(l,d,h),m,q=q)
    thick=46 if fort else 24
    plate(L*.5,0,-thick*.5-2,L,width,thick,'Keel')
    count=round(L/(118 if fort else 86))
    for j in range(count):
        a=(j+.5)*L/count
        span=L/count
        plate(a,0,-1,span-1,width-39,2,'Rainstone' if fort else 'Keel')
        for s in sides:
            b=(width*.5-9)*s
            plate(a,b,-.75,span-1,17,2.5,team)
            plate(a,b,.86,span*.73,4,.86,light if j%3==1 else 'Bone')
            plate(a,b-s*28,.53,span-2,5,.95,'AmberPaint' if fort else 'Titanium')
            for k in range(4):
                plate(a+8*(k-1.5),b-s*48,.54,3,20,1,'Soot')
            plate(a,s*(width/2+2),-thick*.56,span-2,7,thick*.75,'Midnight')
            plate(a,s*(width/2+6),-thick*.56,span*.63,3,5,light)
            if j%2==0:
                plate(a,b-s*76,.45,span*.33,3,.88,'Bone')

def tidal_city():
    # Towers behind the seawall. Each block has a service side, a stepped roof
    # and its own apartment lighting circuits. City units never enter play.
    g=random.Random(395)
    for side in sides:
        for j in range(-8,9):
            x,y=j*948+g.randrange(-84,84),side*g.randrange(3650,4800)
            w,d=g.randrange(625,884),g.randrange(722,1250)
            h=g.randrange(14,43)*118
            c=g.choice(['Vault','Windows','Jade','NeonPink','Orchid'])
            chamfer((x,y,h*.5),(w,d,h),83,g.choice(['Midnight','Slate','Basalt']))
            chamfer((x,y,h+112),(w*.77,d*.8,228),66,'Keel')
            if j%3:
                tube((x,y,h+215),(x,y,h+705),16,'Titanium',7,6)
                tube((x,y,h+699),(x,y,h+730),12,'Rose',8)
            p,t=wall(x,y-side*d/2,0,0,-side)
            for z in range(749,h-68,118):
                t(0,2,z,w-133,12,64,'InkGlass')
                for i in range(-3,4):
                    if g.random()<.54:t(i*(w-166)/7,11,z,(w-166)/8,9,g.uniform(27,49),g.choice(['Lantern','Distance','Glass','Vault']))
                if (z-749)%708==0:t(0,5,z+48,w-98,34,13,'Titanium')
            for k in sides:
                t(k*(w*.5-97),9,h*.55,15,31,h*.84,c if j%3==1 else 'Keel')
            # Setbacks on flank walls catch the sun from the bridge.
            for k in sides:
                across,bay=wall(x+k*w*.5,y,0,k,0)
                for z in range(807,h-124,236):
                    bay(0,4,z,d-191,19,63,'InkGlass')
                    for row in range(-2,3):
                        if (row+j+z)%3==0:bay(row*(d-204)/5,17,z,79,10,32,'Distance')
                    bay(0,7,z-57,d-169,46,18,'Keel')
                bay(-d*.34,19,h*.54,34,57,h*.88,'Titanium')
            # Outboard utility spines visible between the apartment blocks.
            for k in range(3):
                tube((x+w*.5+12,y-115+k*110,0),(x+w*.5+12,y-115+k*110,h*.85),39,'Keel',10)
            if j%2:
                t(0,18,h-356,w*.54,72,456,'Soot')
                t(0,57,h-356,w*.5,8,436,'InkGlass')
                for k in (-1,0,1):
                    beam(p(k*72-64,67,h-470),p(k*72+64,67,h-242),32,14,c)
        # The skyline at each flag end rises around a working pump house.
        team,light,letter=faction(side)
        for j in range(-4,5):
            h=g.randint(15,34)*135
            y=982*j
            x=side*(6850+g.randint(0,942))
            chamfer((x,y,h/2),(1090,854,h),133,'Basalt')
            for z in range(510,h,143):
                chamfer((x,y,z),(1116,892,42),123,'InkGlass')
                for k in range(-3,4):
                    if g.random()<.6:
                        box((x-side*565,y+k*85,z),(14,68,28),g.choice(['Distance','Lantern','InkGlass']))
            for k in sides:box((x-side*542,y+k*298,h*.65),(36,24,h*.7),light if j%3==0 else 'Titanium')

def locks(rows):
    """Build against the live collision, including ramps and the channel bed.
    The review clip at 1:47 establishes the unobstructed cross-channel axis.
    """
    tidal_city()
    for kind,solid,x,y,z,w,d,h,i,j,t,r,*_ in rows:
        if not solid:continue
        if abs(x)>5600 or abs(y)>1660 or z>1800:continue
        if w==60 and d==569.5:continue  # ramp filler is enclosed by side walls
        m='Rainstone'
        if abs(y)==1636:m='Keel'
        elif z<0:m='Keel'
        elif h==42:m='Keel'
        elif h in (44,54):m='Ceramica' if z<400 else 'Keel'
        elif z==383:m='Keel'
        elif z in (432,176,153):m='Titanium'
        elif z==627 and not y:m='Keel'
        box((x,y,z),(w,d,h),m,q=Q((r,i,j,t)))
    # Opaque shallow water with a normal field and a continuous ripple crest.
    # All four mouths share the channel edge's exact 20 cm sample pitch.
    def water(lo,hi,left,right):
        lo,hi=sorted((lo,hi))
        left,right=sorted((left,right))
        n=ceil((hi-lo)/26)
        k=ceil((right-left)/20)
        assert n>0 and k>0
        vs=[]
        for i in range(n+1):
            x=lo+(hi-lo)*i/n
            for j in range(k+1):
                y=left+(right-left)*j/k
                z=27+1.3*sin(.042*x+.025*y)+.85*cos(.078*y-.024*x)+.52*sin(.098*x+.14*y)
                vs.append((x,y,z))
        poly(vs,[(v,v+1,v+k+2,v+k+1) for v in range(n*(k+1)) if v%(k+1)!=k],'Brine')
    water(-1540,1540,-1620,1620)
    for s in sides:
        team,light,letter=faction(s)
        for k in sides:
            water(1540*s,2500*s,600*k,1160*k)
            # Change from wetted bed to dry access ring just inside the culvert.
            box((s*2495,k*880,14),(11,560,28),'Soot')
        # Projecting emblem pier separates the two doorways. Low horizontal
        # firing slit on the upper floor, no sign obscures its opening.
        p,t=wall(s*2120,0,0,-s,0)
        t(0,5,627,1178,12,346,'Rainstone')
        for a in sides:
            for j in range(4):
                t(a*(252+j*93),15,620,78,15,300,'Keel')
                t(a*(252+j*93),25,622,10,7,221,'Titanium')
            t(a*584,20,627,24,46,340,team)
            t(a*591,46,631,6,9,268,light)
            t(a*617,12,1050,113,32,239,team)
            t(a*612,31,1050,66,8,202,'Keel')
            t(a*612,38,1050,8,9,154,'Windows')
            t(a*1386,8,847,447,21,787,'Rainstone')
            for j in range(3):
                t(a*(1216+j*157),28,844,74,29,766,'Keel')
                t(a*(1216+j*157),48,863,10,12,683,team)
            t(a*1183,26,634,23,65,360,'Titanium')
            t(a*880,8,811,542,28,38,team)
            t(a*880,27,808,451,11,7,'Windows')
            for y in (650,1110):
                beam(p(a*y,4,449),p(a*y,275,363),9,4,'AmberPaint')
        t(0,18,627,406,31,323,'Midnight')
        for rad,m,b in [(149,'Brass',38),(139,light,41),(118,'Titanium',43)]:
            arc(p(0,b,629),rad,7,8,m,axis='X',n=72)
        sign(p,letter,0,53,626,242,light)
        t(0,24,882,2312,56,78,'Keel')
        t(0,50,924,2320,67,12,'Ceramica')
        t(0,18,1231,1370,125,117,'Keel')
        t(0,71,1257,1375,47,21,team)
        t(0,82,1185,1340,12,8,'Titanium')
        for j in range(-6,7):
            t(j*105,82,1220,86,13,31,'Basalt')
            if j%4==0:t(j*105,91,1220,55,5,6,light)
        # The side balconies are open to the sky on both sides of the visor.
        for k in sides:
            p,t=wall(s*2270,k*678,1068,0,k)
            t(0,4,0,218,10,131,'AmberPaint')
            sign(p,'CAPTURE',0,11,21,46,'Midnight')
            sign(p,'POINT',0,11,-29,43,'Midnight')
            box((s*2212,k*576,863),(14,1150,28),'Titanium')
        # Paired hydraulic ducts on the roof tie the facade into the city.
        for k in sides:
            for j in range(3):
                x=s*(3180+j*590)
                y=k*1240
                h=1630+j*103
                tube((x,y,1309),(x,y,h),206,'Keel',36)
                tube((x,y,h),(x,y,h+81),211,team,36,114)
                for z in (1354,h-102,h-35):
                    arc((x,y,z),209,23,21,'Titanium' if z!=h-102 else light)
                if j==1:
                    tube((x,y,h),(x,y,h+530),12,'Titanium',10,7)
                    tube((x,y,h+530),(x,y,h+553),9,'Rose',10)
            for j in range(3):
                cord((s*3730,k*1240,2110+j*37),(s*2465,k*2960,1260+j*62),139,4,'Soot')
        # Two grated inflows below each apron, separated by a solid pier.
        p,t=wall(s*1540,0,0,-s,0)
        for a in [0,-1386,1386]:
            width=1188 if a==0 else 444
            t(a,5,174,width,12,274,'Midnight')
            for j in range(10):t(a,16,57+j*25,width-16,16,13,'Titanium')
            for k in sides:t(a+k*(width/2-41),28,173,32,28,282,team)
        for k in sides:
            t(880*k,4,333,572,32,37,'Keel')
            t(880*k,23,330,383,12,8,'Jade')
            for a in (624,1143):
                tube(p(k*a,19,9),p(k*a,19,313),16,'Brass',12)
        # Recessed relay, visible behind the slit. The live game supplies flags.
        for x,z,r in ((2520,850,130),(5060,0,103)):
            tube((s*x,0,z+.3),(s*x,0,z+2),r,'Midnight',48)
            for j in range(12):
                arc((s*x,0,z+2.5),r-9,10,3,light,j*tau/12+.024,(j+1)*tau/12-.024,8)
            for a in (-1,1):
                box((s*x,a*(r+24),z+1),(r*1.4,12,1.8),team)
        for k in sides:
            # Low guide lighting stays on the walls, off the walkable plane.
            for y in (736,1024):
                box((s*2750,k*y,449),(916,7,1.8),team)
            for x in (2330,2770,3190):
                box((s*x,k*878,799),(47,303,12),'Midnight')
                box((s*x,k*878,791),(31,266,6),'Windows')
            for x in (3130,4090,4730,5190):
                box((s*x,k*858,1255),(73,412,19),'Basalt')
                for du in sides:box((s*x+du*16,k*858,1242),(7,368,8),'Halo')
            for j in range(9):
                x=1564+j*109
                box((s*x,k*880,309),(18,557,13),'Titanium')
                if j%3==0:box((s*x,k*880,298),(11,249,6),'Jade')
            # Service lines in the lower passage.
            for y in (634,1122):
                tube((s*1549,k*y,274),(s*2540,k*y,274),12,'Brass',10)
                for j in range(5):
                    x=s*(1590+j*197)
                    tube((x,k*y,274),(x+21,k*y,274),15,'Titanium',10)
            # Curved light wells over the vault and warning rails on the ramps.
            for x in (4510,4890,5340):
                box((s*x,k*693,404),(32,811,23),'Keel')
                box((s*x,k*693,390),(16,587,7),'Halo')
            for y in (578,1074):
                beam((s*3400,k*y,450),(s*4360,k*y,2),8,3,'AmberPaint')
            for y in (1198,1574):
                beam((s*3400,k*y,450),(s*4360,k*y,852),8,3,team)
            for x in (3470,3680,3890,4100,4310):
                for y in (540,1110):
                    box((s*x,k*y,347),(16,7,660),'Titanium')
            # Illuminated ramp edges and down arrows at the branch.
            for y in (589,1063):
                beam((s*3400,k*y,451),(s*4360,k*y,3),6,3,'Windows')
            for j in range(3):
                x=3210+j*66
                for a in sides:
                    beam((s*x,k*825+a*76,449.6),(s*(x+36),k*825,449.6),11,2,'AmberPaint')
            for j in range(5):
                x=3490+j*188
                z=448-(x-3400)*448/960
                for y in (548,1102):
                    box((s*x,k*y,z+93),(94,14,45),'Basalt')
                    box((s*x,k*(y+(8 if y==548 else -8)),z+93),(78,5,13),'Halo')
            # The solid lintel closes the service void above the lower vault.
            p,t=wall(s*4360,k*825,596,-s,0)
            t(0,3,0,462,10,120,team)
            t(0,10,0,442,7,107,'Midnight')
            sign(p,'VAULT',0,16,0,80,'Halo')
            for a in sides:
                for j in sides:beam(p(a*178,17,-27),p(a*178+j*22,17,19),8,9,'AmberPaint')
            # Exposed end of the wedge below the ramp. Mark the actual dry
            # turn toward the centre lane from either side of the culvert.
            p,t=wall(s*3400,k*825,198,-s,0)
            t(0,-15,0,570,30,396,'Rainstone')
            t(0,4,0,510,12,138,'Keel')
            for j in range(3):
                u=s*k*(j-1)*117
                for a in sides:beam(p(u-s*k*22,14,0),p(u+s*k*22,14,a*43),10,14,'Windows')
            box((s*2890,k*902,395),(99,253,17),'Keel')
            box((s*2890,k*902,384),(33,226,7),'Windows')
            # Vault wall machinery and recessed maintenance bands.
            p,t=wall(s*5520,k*796,196,-s,0)
            t(0,6,0,575,18,348,team)
            t(0,17,0,547,11,327,'Midnight')
            flywheel(p,0,23,0,146,light)
            for a in sides:
                for j in range(9):
                    t(a*210,23,29*j-116,90,12,17,'Titanium')
            for z in (28,83,298):
                box((s*4940,k*1251,z),(1150,22,18),team if z==83 else 'Brass')
            for j in range(10):
                box((s*(4460+j*101),k*482,1),(83,12,1.7),team)
            for a in sides:
                arc((s*5060,0,1.5),230,9,2,team,k*pi/2+a*.52-.36,k*pi/2+a*.52+.36,14)
            # Upper landing labels and team-colour wall bands.
            for x,dx,y,z,label,w in [(2470,-s,0,603,'VAULT',388),
                    (2880,s,0,602,'EXIT',407),(3550,-s,0,1033,'',698),
                    (3700,s,0,1033,'CAPTURE',1086),
                    (5520,-s,0,205,'VAULT  '+letter,814),
                    (5520,-s,0,1060,'DEPLOY  '+letter,1150),
                    (4400,-s,729*k,1040,'',636),
                    (4510,s,729*k,1040,'EXIT',634)]:
                if not y and k==1:continue
                p,t=wall(s*x,y,z,dx,0)
                t(0,4,0,w,11,136,team)
                t(0,11,0,w-17,7,117,'Midnight')
                if label:sign(p,label,0,17,0,min(117,w*1.29/len(label)),'Halo')
                else:
                    for j in range(-2,3):t(j*113,17,0,89,8,66,'Keel')
            # Tall side walls, recessed cargo ribs and waterline drain holes.
            p,t=wall(s*2700,1612*k,0,0,-k)
            for j in range(16):
                u=(172*j-2614)*s*(-k)
                t(u,6,830,169,21,831,'Keel')
                t(u,24,853,123,18,623,'Basalt')
                for h in (592,1126):t(u,37,h,9,13,14,'Soot')
                t(u+76,28,718,18,36,1051,'Titanium')
                t(u,6,254,162,12,264,'Rainstone')
                if j%3==0:
                    t(u,17,177,111,28,90,'Midnight')
                    for i in range(4):t(u,36,142+i*21,108,13,9,'Titanium')
            t(-s*(-k)*1350,38,437,2670,40,43,'Brass')
            t(-s*(-k)*1350,45,1248,2670,36,46,'Ceramica')
            for z in (100,571,1030):
                box((s*4120,k*1608,z),(2645,13,32),team)
            for j in range(16):
                box((s*(2860+j*169),k*1600,1112),(19,26,245),'Titanium')
        for j in range(15):
            x=s*(48+j*99)
            for k in sides:
                box((x,k*298,407),(97,31,5),'Ceramica')
                box((x,k*311,384),(96,8,37),'Keel')
                if j%4==0:box((x,k*316,384),(77,4,8),'Windows')
                box((x,k*270,361),(92,5,1.8),'Brass')
                box((x,k*302,327),(93,27,42),'Titanium')
            if j%3==0:box((x,0,300),(15,599,11),'Keel')
        for k in sides:
            x,y=s*1474,k*293
            tube((x,y,447),(x,y,476),59,'Ceramica',12,42)
            arc((x,y,447),59,6,7,light,n=24)
            for j in range(3):
                box((x,y,83+j*92),(97,81,19),'Titanium')

def meridian(survey):
    """The two cap rocks and split approaches are the live runner hulls."""
    g=random.Random(929)
    ledges={}
    for kind,solid,x,y,z,w,d,h,*_ in survey:
        if not solid:continue
        if kind.startswith('Shelf'):
            ledges.setdefault(kind,[]).append((x,y,z))
        else:
            assert kind=='SM_Panel',kind
            if (z>3050 and h==150) or w in (250,2070,117):continue
            material='Rainstone' if h in (52,40,80) else 'Keel' if h<120 else 'Regolith'
            box((x,y,z),(w,d,h),material)
    assert len(ledges)==11
    for loop in ledges.values():
        # Each rock starts exactly at the traversable edge. Fault strata
        # and spalled faces taper inwards below the edge of the collision.
        centre=sum((V(v) for v in loop),V((0,0,0)))/len(loop)
        big=len(loop)>4
        depth=1690 if big else 472
        rings=[]
        for j,(frac,taper) in enumerate(((0,1),(.1,.985),(.21,.96),(.42,.84),(.66,.65),(.81,.42),(1,.16))):
            row=[]
            for a,b in zip(loop,loop[1:]+loop[:1]):
                steps=ceil((V(a)-V(b)).length/168)
                for i in range(steps):
                    v=V(a).lerp(V(b),i/steps)
                    if j:
                        v.x=centre.x+(v.x-centre.x)*taper+g.uniform(-1,1)*min(frac*125,42)
                        v.y=centre.y+(v.y-centre.y)*taper+g.uniform(-1,1)*min(frac*125,42)
                        v.z-=frac*depth*g.uniform(.958,1.037)
                    row.append(tuple(v))
            rings.append(row)
        n=len(row)
        fs=[tuple(range(n))]
        for j in range(len(rings)-1):
            for i in range(n):
                a,b=j*n+i,j*n+(i+1)%n
                fs.extend([(a,b,b+n),(a,b+n,a+n)])
        fs.append(tuple(range(6*n,7*n)))
        poly([v for row in rings for v in row],fs,'Regolith')
        cols[-len(fs)+1:]=['Talus']*(len(fs)-1)
    # Rough boulders breaking out of the undersides and surrounding scree.
    def crag(at,r,mat):
        x,y,z=at
        n=9
        pts=[]
        for i in range(6):
            a=-1.42+i*.56
            for j in range(n):
                b=j*tau/n+.21*i
                t=r*g.uniform(.74,1.15)
                pts.append((x+t*cos(a)*cos(b),y+t*cos(a)*sin(b),z+t*sin(a)*1.36))
        fs=[tuple(range(n)),tuple(range(5*n,6*n))]
        for i in range(5):
            for j in range(n):
                a=i*n+j
                b=i*n+(j+1)%n
                fs.extend(((a,b,b+n),(a,b+n,a+n)))
        poly(pts,fs,mat)
    for s in sides:
        team,light,letter=faction(s)
        for j in range(72):
            a=j*2.4
            r=g.uniform(.4,1)
            crag((s*4490+1060*r*cos(a),1180*r*sin(a),-g.uniform(564,1080)),g.uniform(142,361),
                 g.choice(['Regolith','Talus','Talus','Talus']))
        # Octagonal inlaid threshold, kept flush with the combat floor.
        for x,w,d in ((3370,630,985),(4110,842,1970),(5084,1092,1980)):
            chamfer((s*x,0,1),(w,d,2.8),76,'Rainstone')
        for k in sides:
            beam((s*3240,k*370,3),(s*4540,k*370,3),7,1.7,'Brass')
            for x in (3680,3900,4120,4340):
                box((s*x,k*391,3),(155,5,1.6),team)
        # Deep alabaster gateway. Taper each leg from a broad footing into
        # a rib flanking the sniper slot, then into the three light wells.
        def wing(k,z,bottom,outer,x):
            return [(s*(x+u),k*y,z) for u,y in ((0,bottom+26),(19,bottom),(168,bottom),
                    (188,bottom+24),(188,outer-18),(166,outer),(23,outer),(0,outer-31))]
        for k in sides:
            levels=[(1,461,1129,3286),(1181,395,910,3380),(1660,394,839,3418),(2356,340,721,3510)]
            for j,(lo,hi) in enumerate(zip(levels,levels[1:])):
                prism(wing(k,*lo),wing(k,*hi),'Ceramica')
                for offset,width,m in ((46,9,'Brass'),(69,5,team),(158,9,'Keel')):
                    def pt(level):
                        z,b,o,x=level
                        return (s*(x-4),k*(o-offset),z)
                    beam(pt(lo),pt(hi),width,10,m)
            for j in range(7):
                z=98+147*j
                x=s*(3286+z*.0795-6)
                beam((x,k*(563-j*7),z),(x,k*(759-j*14),z+66),10,10,'Brass')
            beam((s*3300,460*k,38),(s*3391,394*k,1159),17,19,light)
            # Copper ribbed side pilasters, setback courses and beveled bonds.
            for j in range(5):
                z=310+j*584
                half=1210-119*j
                x=4730+18*j
                w=2260-210*j
                chamfer((s*x,k*half,z),(w,179,573),51,'Regolith')
                chamfer((s*x,k*(half+11),z+252),(w+58,198,65),65,'Keel')
                box((s*x,k*(half+114),z+245),(w-90,15,16),'Brass')
                for i in (-1,0,1):
                    box((s*(x+i*w*.29),k*(half+88),z),(47,33,447),'Stone')
            for i in range(3):
                beam((s*(4220+i*413),k*1350,38),(s*(4443+i*310),k*828,2874),70,83,'Brass')
            # Flag court arches and embossed sunbursts.
            for j in range(3):
                p,t=wall(s*(3600+j*396),k*(460 if j==0 else 1000),603,0,-k)
                t(0,3,0,279,11,768,'Keel')
                t(0,12,0,250,13,742,'Regolith')
                flywheel(p,0,20,92,109,light)
                for a in sides:t(a*113,21,-137,8,9,349,'Brass')
            # Ringed torches in the temple.
            for x in (4300,5080,5500):
                y=930*k
                box((s*x,y,670),(102,157,101),'Keel')
                tube((s*x,y,722),(s*x,y,888),49,light,12,9)
                for z in (728,783):arc((s*x,y,z),53,12,13,'Brass',n=24)
        # Inset panel spans the entry, leaving a single horizontal sniper slot.
        for z,h,x,w in ((1235,147,3362,982),(1723,100,3408,826),(2020,520,3431,824)):
            box((s*x,0,z),(67,w,h),'Ceramica')
        for z in (1180,1301,1682):box((s*3339,0,z),(92,850,15),'Brass')
        for k in sides:
            # Deep cheek blocks create a recess at the sniper slit.
            box((s*3402,k*420,1481),(117,135,365),'Ceramica')
            box((s*3339,k*369,1488),(22,13,355),'Brass')
            beam((s*3254,k*1080,12),(s*3450,k*538,2781),104,95,'Ceramica')
            beam((s*3205,k*1080,12),(s*3401,k*538,2781),22,25,'Brass')
            for j in range(3):
                x=3580+j*328
                beam((s*x,k*1320,24),(s*(x+268),k*785,2940),144,183,'Regolith')
                beam((s*x,k*1392,24),(s*(x+268),k*884,2940),25,27,'Keel')
        for k in range(-1,2):
            y=k*236
            box((s*3379,y,2027),(51,161,505),'Midnight')
            for a in sides:
                box((s*3347,y+a*74,2032),(27,13,532),'Brass')
                box((s*3334,y+a*56,2020),(13,7,474),team)
            for j in range(12):
                box((s*3346,y,1793+j*41),(24,126,17),'Keel')
            box((s*3325,y,1806),(40,135,28),light)
        for k in sides:
            # Framed shoulder beams pick up the team colour all the way to the cap.
            beam((s*3409,k*485,1680),(s*3530,k*506,2910),79,86,'Keel')
            beam((s*3362,k*485,1680),(s*3483,k*506,2910),19,13,light)
            for j in range(14):
                box((s*(3421+j*6),k*649,1774+j*76),(42,174,37),'Brass' if j%5==1 else 'Keel')
        for j,(z,w,d) in enumerate(((2340,2110,1820),(2430,2060,1710),(2730,2010,1650),(2950,2050,1610))):
            chamfer((s*4460,0,z),(w,d,79),132,'Keel' if j!=1 else 'Ceramica')
            chamfer((s*4460,0,z-38),(w-46,d-46,17),129,'Brass')
            if j!=1:
                for k in range(-7,8):
                    box((s*(4451-w/2),k*92,z),(22,68,15),light if k%3==0 else 'Titanium')
        # Break up the rear wall with layered basalt relief and a sunken gate.
        for j in range(11):
            z=132+j*242
            box((s*(5817-j*24),0,z),(91,1742-39*j,223),'Regolith')
            for k in sides:
                box((s*(5874-j*24),k*(708-17*j),z),(72,97,244),'Keel')
            box((s*(5903-j*24),0,z),(43,121,238),'Brass')
        # Stepped upper sanctuary behind the playable parapet.
        for j in range(4):
            chamfer((s*5090,0,3077+150*j),(832-118*j,1230-166*j,147),89,'Regolith')
            chamfer((s*5090,0,3145+150*j),(859-118*j,1262-166*j,31),85,'Keel')
            box((s*(4672+j*59),0,3082+j*150),(29,930-j*155,15),light)
        for k in sides:
            x,y=s*3750,k*686
            for z,r,m in ((3090,116,'Keel'),(3142,93,'Brass'),(3177,64,'Titanium')):
                tube((x,y,z),(x,y,z+54),r,m,12,r*.8)
            tube((x,y,3220),(x,y,3610),43,light,10,6)
            for r in (57,83):arc((x,y,3429),r,8,7,light,n=32,axis='X')
            for a in sides:beam((x,y+a*63,3178),(x,y+a*45,3521),17,19,'Brass')
            # Ribbed brass return-passage piers.
            for j in range(7):
                box((s*4538,k*(39+36*j),496),(31,19,948),'Keel')
            for z in (102,947):box((s*4650,k*289,z),(257,17,41),'Brass')
            for i in range(4):
                box((s*5621,k*(316+i*177),556),(51,56,1022),'Keel')
                box((s*5589,k*(316+i*177),577),(21,18,793),team)
            # One arch per playable teleporter. Luminous core sits in the aperture.
            cy=k*851
            gate=light if k<0 else 'Jade'
            for j in sides:
                box((s*5050,cy+j*109,109),(62,29,218),'Keel')
                box((s*5016,cy+j*107,111),(12,8,208),gate)
            for x,r,w,m in [(5050,111,29,'Ceramica'),(5014,111,7,gate),(5026,88,6,'Brass')]:
                arc((s*x,cy,211),r,w,14,m,0,pi,40,'X')
            for j in range(7):
                arc((s*5050,cy,31+j*25),83-j*4,3,4,gate,j*.66,j*.66+4,24)
            p,t=wall(s*5016,cy,376,-s,0)
            t(0,0,0,212,16,78,'Keel')
            sign(p,'NEST' if k<0 else 'CROWN',0,12,0,49,'Halo')
            z=1240 if k<0 else 2990
            arc((s*4350,0,z+2),84,8,3,gate)
        # Star seal on the central pillar and an independent flag dais.
        p,t=wall(s*4510,0,420,-s,0)
        flywheel(p,0,0,0,216,team)
        t(0,3,357,388,16,105,'Keel')
        sign(p,'AURORA' if s<0 else 'UMBRA',0,17,360,74,'Halo')
        tube((s*5320,0,3),(s*5320,0,11),176,'Keel',32,166)
        for i in range(16):
            a=tau*i/16
            arc((s*5320,0,13),151,12,4,light,a+.027,a+.364,9)
        arc((s*5320,0,14),118,6,4,'Brass')
        for x in (3990,5330):
            arc((s*x,0,1155),350,41,35,'Brass')
            arc((s*x,0,1134),326,12,12,'Windows')
        # Sawn stone around the upper sniper opening.
        for k in sides:
            for j in range(4):
                box((s*(3630+j*252),k*490,1474),(113,34,359),'Keel')
                box((s*(3630+j*252),k*470,1474),(19,11,275),'Brass')

def night_build(key,survey):
    if key=='2Fort':locks(survey)
    else:meridian(survey)

def night_scene(s,key):
    fort=key=='2Fort'
    camera(s,*(((-1050,50,517),(2130,0,655)) if fort else ((-450,-1410,1277),(3940,0,1400))))
    s.camera.data.lens=20.35
    s.render.engine='CYCLES'
    s.cycles.samples=40
    sun=next(o for o in s.objects if o.type=='LIGHT' and o.data.type=='SUN')
    sun.rotation_euler=V((.51,-.56,-.71)).to_track_quat('-Z','Y').to_euler()
    sun.data.energy=3.4
    sun.data.color=(.58,.75,1)
    sun.data.angle=.033
    if fort:
        s.world.use_nodes=True
        nt=s.world.node_tree
        coord=nt.nodes.new('ShaderNodeTexCoord')
        sep=nt.nodes.new('ShaderNodeSeparateXYZ')
        ramp=nt.nodes.new('ShaderNodeValToRGB')
        ramp.color_ramp.elements[0].color=(.386,.293,.432,1)
        ramp.color_ramp.elements[1].position=.63
        ramp.color_ramp.elements[1].color=(.015,.04,.108,1)
        ramp.color_ramp.elements.new(.31).color=(.087,.164,.36,1)
        nt.links.new(coord.outputs['Generated'],sep.inputs[0])
        nt.links.new(sep.outputs[2],ramp.inputs[0])
        nt.links.new(ramp.outputs[0],nt.nodes.get('Background').inputs['Color'])
        s.view_settings.exposure=.55
    else:
        s.world.node_tree.nodes.get('Background').inputs['Strength'].default_value=1.28
        s.view_settings.exposure=.38
    for o in s.objects:
        if o.type=='LIGHT' and o.data.type=='POINT':
            o.data.energy=min(o.data.energy*32,6000000) if fort else min(o.data.energy*30,7800000)
    for side in sides:
        for k in sides:
            lamp=link('Service lights',bpy.data.lights.new('Pool','POINT'))
            lamp.location=mirror((side*2240,k*890,669) if fort else (side*3670,k*360,443))
            lamp.data.energy=740000 if fort else 330000
            lamp.data.shadow_soft_size=62
            lamp.data.color=(1,.31,.147) if side<0 else (.093,.64,1)

