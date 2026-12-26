"""Vortex rear assembly in the shared receiver coordinate system (centimetres)."""

from math import atan2, cos, hypot, pi, sin, tau

import HeroWeapons157 as forge


Z = -.81


def _fastener(b, x, y, z, r):
    side = 1 if y > 0 else -1
    b.cyl(x, y, z, .086, r, 0, 'Recess', axis='Y', n=10, bevel=0)
    b.cyl(x, y + .053*side, z, .091, .79*r, 0, 'Steel', axis='Y', n=10, bevel=.022)
    b.cyl(x, y + .103*side, z, .026, .398*r, 0, 'Black', axis='Y', n=6, bevel=0)


def _receiver(b):
    # Rounded rear cap, woven sleeve, central service joint and forward casing.
    b.cyl(-1.17, 0, Z, 19.4, 3.29, 0, 'Recess', n=44, bevel=.075)
    for x, length, radius, mat, bevel in [
            (-10.37,.84,3.61,'Char',.10), (-9.906,.152,3.56,'Steel',.032),
            (-6.20,7.24,3.48,'Carbon',.08), (-2.35,.52,3.57,'Char',.065),
            (-2.016,.165,3.546,'Steel',.028), (-1.13,1.54,3.459,'Steel',.065),
            (-.15,.382,3.57,'Char',.035), (.43,.692,3.601,'Steel',.059),
            (.89,.21,3.457,'Recess',.032), (1.85,1.74,3.428,'Carbon',.062),
            (5.32,5.205,3.449,'Char',.082), (8.18,.617,3.456,'Steel',.066)]:
        b.cyl(x, 0, Z, length, radius, 0, mat, n=36, bevel=bevel)

    # Twin rubbing strips support the battery carrier and protect the lens below.
    for s in (-1, 1):
        b.box(-6.62, s*2.75, 1.61, 6.47, 1.45, 1.19, 'Steel', .103)
        b.box(-6.63, s*2.67, -2.98, 6.34, .75, .76, 'Char', .084,
              rot=(-s*.62, 0, 0))
        for x in (-9.53, -3.78):
            _fastener(b, x, s*3.476, 1.62, .218)
        _fastener(b, -10.34, s*3.602, Z, .223)
        _fastener(b, .43, s*3.59, Z, .165)

    # Underslung tray steps down to the grip interface.
    b.prism_xz([(-9.99,-3.39),(4.93,-3.39),(4.93,-4.37),(4.29,-4.625),
                (-3.31,-4.812),(-4.31,-4.96),(-9.28,-4.62)],
               -1.66, 1.66, 'Char', .124)
    for s in (-1,1):
        b.box(-.78, s*1.573, -4.191, 5.18, .359, .78, 'Steel', .061, 1)
        for x in (-3.04, 1.48):
            _fastener(b, x, s*1.76, -4.18, .162)

    # A closed flush service hatch on the unseen side of the receiver.
    b.arc_band(5.31, 0, Z, 4.59, 3.33, 3.56, 148, 210, 'Steel', n=9, bevel=.067)
    b.arc_band(5.31, 0, Z, 4.27, 3.49, 3.628, 150, 208, 'Char', n=9, bevel=.038)
    for x in (3.566,7.055):
        _fastener(b, x, -3.61, Z, .194)


def _strap(b, x):
    # Both edges run continuously around the cell, the status tube and the tray.
    # Each tuple defines a corner on the inside of the metal retaining strap.
    half = [(1.99,5.327), (2.22,5.247), (2.42,5.02), (3.52,2.27),
            (3.65,1.96), (4.279,.069), (4.35,-.35), (4.35,-1.103),
            (4.245,-1.538), (2.028,-4.604), (1.769,-4.837), (1.47,-4.906)]
    outline = half + [(-y,z) for y,z in reversed(half)]
    bm = forge.bmesh.new()
    loops = []
    for delta, offset in [(-.402,0), (-.402,.205), (.402,.205), (.402,0)]:
        ring = []
        for i,(y,z) in enumerate(outline):
            prev, nxt = outline[i-1], outline[(i+1)%len(outline)]
            dy,dz = nxt[0]-prev[0],nxt[1]-prev[1]
            k = offset / hypot(dy,dz)
            ring.append(bm.verts.new((x+delta,y-k*dz,z+k*dy)))
        loops.append(ring)
    for i,ring in enumerate(loops):
        a = loops[i-1]
        for j in range(len(ring)):
            bm.faces.new([a[j-1],a[j],ring[j],ring[j-1]])
    b.add_bm(bm, 'Char', .052, 2, angle_min=.84)
    # Clamping saddle at the tube.
    for side in (-1,1):
        b.box(x, side*4.369, -.737, .88, .409, 1.053, 'Char', .084, 1)
        _fastener(b, x, side*4.571, -.762, .21)


def _battery(b):
    b.box(-6.61, 0, 1.934, 6.37, 5.379, .846, 'Char', .142)
    b.box(-6.61, 0, 2.953, 6.12, 4.79, 1.68, 'Recess', .18)
    b.box(-6.61, 0, 3.937, 6.09, 4.776, .374, 'Steel', .083, 1)
    b.box(-6.61, 0, 4.282, 5.98, 4.635, .457, 'Black', .071, 1)
    b.box(-6.61, 0, 4.827, 5.983, 4.603, .869, 'Char', .139)
    b.box(-6.59, 0, 5.219, 5.57, 3.224, .232, 'Steel', .072, 1)
    b.box(-6.59, 0, 5.31, 5.312, 2.781, .085, 'Recess', .031, 1)
    for s in (-1,1):
        b.box(-6.58, s*2.392, 2.94, 2.13, .185, .927, 'Char', .079, 1)
        b.box(-6.58, s*2.478, 2.94, 1.97, .077, .659, 'Black', .029, 1)
        b.box(-6.58, s*2.522, 2.94, 1.892, .056, .087, 'Ion', .021, 1)

    # Charge indicator between collars, retained beneath the two straps.
    for x, length, r, mat in [(-6.619,4.958,.508,'Char'), (-9.167,.32,.456,'Steel'),
                              (-9.401,.167,.38,'Brass'),(-4.286,.681,.522,'Steel'),
                              (-3.944,.187,.433,'Recess'), (-3.813,.22,.32,'Brass'),
                              (-7.641,.151,.537,'Steel'), (-5.622,.151,.537,'Steel')]:
        b.cyl(x, 3.815, -.732, length, r, 0, mat, n=16, bevel=.044)
    b.box(-6.625, 4.215, -.732, 2.07, .312, .685, 'Recess', .082)
    for z in (-.969,-.495):
        b.box(-6.624, 4.37, z, 1.824, .048, .057, 'Ion', .015, 1)
    for i in range(8):
        b.box(-7.402+i*.22, 4.366, -.732, .098, .065, .196, 'Ion', .022, 1)
    # A solid rail takes up the same depth behind the far-side clamps.
    b.box(-6.619, -3.729, -.732, 4.759, 1.199, 1.002, 'Char', .156, 2)
    for x in (-8.239,-5.008):
        _strap(b,x)


def _pad(b):
    def section(w, top, heel, r):
        pts = []
        for i,(y,z) in enumerate(((w-r,top-r),(-w+r,top-r),
                                  (-w+r,heel+r),(w-r,heel+r))):
            for j in range(6):
                a = (i+j/5)*pi/2
                pts.append((y+r*cos(a),z+r*sin(a)))
        return pts

    # The shoulder pad rolls over the heel of a narrower, rigid inner plate.
    outer = section(3.14,3.16,-10.96,1.68)
    b.loft_x([(-12.405,section(2.81,2.84,-10.64,1.51)),(-12.171,outer),
              (-11.793,outer)], 'Black', .099, 2)
    b.loft_x([(-11.845,section(3.032,3.018,-10.856,1.58)),
              (-11.582,section(3.032,3.018,-10.856,1.58))], 'Recess', .041)
    b.loft_x([(-11.646,outer),(-11.181,outer),
              (-10.867,section(2.846,2.893,-10.708,1.456))], 'Char', .088, 2)
    for i in range(15):
        width = 4.8 - max(0,abs(i-7)-5)*.514
        b.box(-12.381,0,-9.684+.82*i,.342,width,.505,'Black',.114,1)

    # Inboard web, flanking cheeks and hinge eyes.
    b.prism_xz([(-11.019,-3.273),(-8.615,-3.721),(-9.841,-5.43),
                (-10.01,-8.115),(-9.431,-8.84),(-9.804,-9.705),(-11.023,-9.838)],
               -1.74,1.74,'Recess',.139)
    for s in (-1,1):
        b.prism_xz([(-11.013,-2.635),(-9.47,-3.098),(-10.247,-5.467),
                    (-10.152,-7.896),(-9.421,-8.54),(-9.409,-9.435),
                    (-9.783,-9.905),(-11.118,-9.905)],
                   s*1.31,s*2.27,'Char',.109)
        b.prism_xz([(-4.875,-4.298),(-4.268,-5.863),(-3.706,-6.311),
                    (-3.226,-6.278),(-2.455,-5.394),(-2.422,-4.285)],
                   s*.94,s*1.635,'Char',.094)
        _fastener(b,-9.967,s*2.271,-9.113,.373)
        _fastener(b,-3.621,s*1.638,-5.572,.353)

    for x,z in ((-9.967,-9.113),(-3.621,-5.572)):
        b.cyl(x,0,z,3.247,.463,0,'Steel',axis='Y',n=16,bevel=.052)

    # The lower diagonal brace is one assembly, authored in its own frame.
    x0,z0,x1,z1 = -9.967,-9.113,-3.621,-5.572
    angle = atan2(z1-z0,x1-x0)
    start = len(b.v)
    for x, length, radius, mat in [
            (3.61,7.16,.395,'Steel'), (1.648,.161,.511,'Brass'),
            (1.871,.31,.696,'Steel'), (3.294,2.799,.777,'Char'),
            (4.686,.207,.815,'Steel'), (4.863,.155,.678,'Brass'),
            (5.504,1.325,.545,'Black'), (6.254,.251,.621,'Steel')]:
        b.cyl(x,0,0,length,radius,0,mat,n=18,bevel=.057)
    for i in range(4):
        b.cyl(5.014+i*.299,0,0,.176,.681,0,'Recess',n=16,bevel=.046)
    b.box(3.22,.747,0,1.929,.239,.681,'Steel',.09,1)
    b.box(3.22,.867,0,1.773,.124,.523,'Recess',.045,1)
    for i in range(5):
        b.box(2.607+i*.301,.934,0,.209,.052,.223,'Ion',.017,1)
    for i in range(start,len(b.v)):
        x,y,z = b.v[i]
        b.v[i] = (x0+x*cos(angle)-z*sin(angle),y,z0+x*sin(angle)+z*cos(angle))


def _inspection(b):
    # A cylinder saddle seats the flat battery diagnostics panel.
    cx,cz = 5.264,-.581
    b.box(cx,3.035,cz,5.246,1.324,4.154,'Char',.185)
    b.box(cx,3.687,cz,5.017,.249,3.942,'Recess',.086,1)
    b.box(cx,3.807,cz,4.793,.137,3.733,'Board',.042,1)
    for side in (-1,1):
        b.box(cx,3.905,cz+side*1.852,4.833,.269,.102,'Brass',.037,1)
        b.box(cx+side*2.402,3.905,cz,.095,.269,3.784,'Steel',.037,1)
        for edge in (-1,1):
            px,pz = cx+side*2.118,cz+edge*1.589
            b.cyl(px,3.961,pz,.317,.211,0,'Steel',axis='Y',n=12,bevel=.027)
            _fastener(b,px,4.122,pz,.178)

    # Shallow copper traces are solid strips with overlapping ends at each elbow.
    paths = [
        [(3.177,.316),(4.024,.316),(4.52,.812),(5.25,.812)],
        [(3.179,.864),(3.53,.864),(3.946,.448),(4.371,.448)],
        [(3.444,.237),(3.907,-.225),(4.639,-.225)],
        [(3.336,-.706),(4.128,-.706),(4.469,-.365),(5.616,-.365)],
        [(3.591,-1.468),(4.301,-1.468),(4.922,-.847),(5.964,-.847)],
        [(4.162,-2.071),(4.747,-2.071),(5.343,-1.475),(6.25,-1.475)],
        [(4.212,-1.848),(4.621,-1.848),(5.13,-1.339),(5.578,-1.339)],
        [(5.682,-1.961),(6.912,-1.961),(6.912,-.195),(7.526,-.195)],
        [(7.582,-.581),(7.149,-.581),(7.149,-1.621)],
        [(7.327,.64),(6.689,.64),(6.386,.337),(6.386,-.268)],
        [(5.415,.297),(5.868,.297),(6.49,.919),(6.883,.919)]]
    for path in paths:
        for (x,z),(u,w) in zip(path,path[1:]):
            b.box((x+u)/2,3.887,(z+w)/2,hypot(u-x,w-z)+.032,.039,.049,
                  'Brass',0,rot=(0,-atan2(w-z,u-x),0))
    for x,z,w,h in [(6.205,-.69,.789,1.096),(5.158,.389,.637,.521),
                    (3.926,-1.157,.451,.559),(4.408,-.391,.37,.309)]:
        b.box(x,3.933,z,w,.185,h,'Recess',.04,1)
        b.box(x,4.023,z,w*.821,.068,h*.761,'Char',.018,1)
        for i in range(4):
            b.box(x,3.902,z+(i-1.5)*h*.22,w+.192,.079,.047,'Steel',0)
    for x,z in [(3.62,-.151),(4.753,-.736),(4.753,-.926),(5.18,-1.841),
                (5.76,-.062),(5.889,.756),(6.489,-1.683),(6.85,.243)]:
        b.box(x,3.929,z,.356,.108,.116,'Steel',.022,1)
        b.box(x,3.956,z,.208,.123,.127,'Recess',0)
    b.cyl(3.627,3.955,.751,.193,.157,0,'Brass',axis='Y',n=12,bevel=.037)
    b.cyl(3.627,4.054,.751,.089,.106,0,'Hot',axis='Y',n=10,bevel=.022)


def _harness(b):
    vec = forge.Vector

    def cubic(a, p, q, d, steps):
        a,p,q,d = map(vec, (a,p,q,d))
        return [a*(1-t)**3 + p*(3*t*(1-t)**2) + q*(3*t*t*(1-t)) + d*t**3
                for t in (i/steps for i in range(steps+1))]

    def tube(path, radius, material, n):
        bm = forge.bmesh.new()
        u = vec((0,0,1))
        prev = None
        for i,p in enumerate(path):
            t = (path[min(len(path)-1,i+1)]-path[max(0,i-1)]).normalized()
            v = t.cross(u).normalized()
            u = v.cross(t)
            ring = [bm.verts.new(p + radius*(u*cos(tau*k/n)+v*sin(tau*k/n))) for k in range(n)]
            if prev:
                for j in range(n):
                    bm.faces.new((prev[j-1],prev[j],ring[j],ring[j-1]))
            else:
                bm.faces.new(ring)
            prev = ring
        bm.faces.new(list(reversed(prev)))
        b.add_bm(bm,material)

    def braid(path, r, turns):
        # Two opposite helices on a dark woven core. The side vector remains
        # continuous even where the cable turns sharply above the barrel.
        tube(path[::3],r,'Carbon',n=12)
        for direction in (-1,1):
            strand = []
            for i,p in enumerate(path):
                t = (path[min(len(path)-1,i+1)]-path[max(0,i-1)]).normalized()
                u = t.cross(vec((0,0,1))).normalized()
                v = t.cross(u)
                a = direction*tau*turns*i/(len(path)-1)
                strand.append(p+(u*cos(a)+v*sin(a))*r*.987)
            tube(strand,.134*r,'Char' if direction==1 else 'Recess',n=5)

    # Optic umbilical passes over the metal joint and curls around the stock.
    for x,l,r,mat in [(1.102,.52,.451,'Char'),(.819,.164,.393,'Steel'),
                      (.644,.218,.302,'Recess')]:
        b.cyl(x,0,4.03,l,r,0,mat,n=16,bevel=.044)
    crossing = (-.743,3.313,2.147)
    cable = (cubic((.648,0,4.03),(-.391,0,4.03),(-.406,2.041,3.673),crossing,42)[:-1]
             + cubic(crossing,(-1.397,4.707,.48),(-2.209,3.815,-.732),
                     (-3.766,3.815,-.732),54))
    braid(cable,.244,15)
    b.cyl(2.543,3.553,.51,.569,.297,0,'Char',n=16,bevel=.048)
    b.cyl(2.239,3.553,.51,.198,.268,0,'Steel',n=14,bevel=.031)
    branch = cubic((2.211,3.553,.51),(.913,3.632,.51),(.735,4.103,1.951),
                   (-1.042,3.745,1.541),36)
    braid(branch,.158,6)
    b.rod((-.672,3.087,2.411),(-.911,3.655,1.756),.316,'Char',n=14)

    # Two leads into the battery and twin wire pairs at the board's forward edge.
    for i,mat in enumerate(('Red','Black')):
        y = .753+i*1.148
        b.cyl(-3.55,y,4.718,.492,.258,0,'Recess',n=14,bevel=.05)
        b.cyl(-3.268,y,4.718,.398,.187,0,'Red',n=12,bevel=.039)
        bend = (-1.231,y*.65,2.815-i*.111)
        lead = (cubic((-3.131,y,4.718),(-1.859,y,4.718),(-2.604,y,2.501),bend,12)[:-1]
                + cubic(bend,(-.84,y*.57,2.794),(-.255,y*.53,2.973),(.077,y*.54,2.396),6))
        tube(lead,.084,mat,8)
        for side in (-1,1):
            z = -.557+side*(.437+i*.217)
            tube(cubic((7.702,3.536,z),(8.202,3.521,z),
                         (8.391,3.29,z+side*1.417),(8.204,2.097,z+side*1.667),10),
                   .078,mat,n=8)


def build(b):
    _receiver(b)
    _battery(b)
    _pad(b)
    _inspection(b)
    _harness(b)
