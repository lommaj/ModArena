"""Vortex r02 six-place carousel. Blender cm, +X forward, +Y camera side."""
from math import cos, radians, sin, tau


AXIS_Z = -4.8
PITCH = 5.30


def _skin(b, rows, closed=False):
    """Loft oriented cross sections. Each row names the surface going forward."""
    loops = []
    for points, mat in rows:
        start = len(b.v)
        b.v.extend(points)
        loops.append((range(start, len(b.v)), mat))
    for (a, mat), (c, _) in zip(loops, loops[1:] + (loops[:1] if closed else [])):
        for j in range(len(a)):
            b.f.append((a[j-1], a[j], c[j], c[j-1]))
            b.m.append(mat)
    if not closed:
        for ids, mat in (loops[0], loops[-1]):
            # All end contours are convex. Avoid thin ears on circular end caps.
            center = len(b.v)
            b.v.append(tuple(sum(b.v[i][d] for i in ids) / len(ids) for d in range(3)))
            for j in range(len(ids)):
                edge = (ids[j], ids[j-1]) if ids is loops[0][0] else (ids[j-1], ids[j])
                b.f.append((center, *edge))
                b.m.append(mat)


def _turn(b, profile, n, y=0., z=0., bore=False):
    circle = [(cos(tau*i/n), sin(tau*i/n)) for i in range(n)]
    _skin(b, [([(x, y+r*u, z+r*v) for u,v in circle], mat)
              for x,r,mat in profile], closed=bore)


def _ratchet(b, x, y, radius, width, depth, count):
    # A continuous bevel wraps each broad crest and narrow recessed root.
    rows = []
    for dx, offset, mat in ((0, -.045, 'Steel'), (.045, 0, 'Char'),
                            (width-.045, 0, 'Steel'), (width, -.045, 'Char'),
                            (width, -depth-.11, 'Recess'), (0, -depth-.11, 'Char')):
        ring = []
        for i in range(count):
            for phase, cut in ((0, depth), (.11, 0), (.52, 0), (.62, depth)):
                a = tau*(i+phase)/count
                r = radius + offset - (cut if offset > -depth else 0)
                ring.append((x+dx, y+r*cos(a), r*sin(a)))
        rows.append((ring, mat))
    _skin(b, rows, closed=True)


def _hoop(b, x):
    # Rolled edge returns, dark tracking groove, polished outer land.
    _turn(b, [(x-.39, 7.57, 'Steel'), (x-.31, 7.66, 'Steel'),
              (x-.23, 7.66, 'Char'), (x-.20, 7.625, 'Recess'),
              (x-.15, 7.625, 'Steel'), (x-.12, 7.66, 'Steel'),
              (x+.26, 7.66, 'Steel'), (x+.37, 7.56, 'Char'),
              (x+.37, 7.11, 'Steel'), (x+.31, 7.04, 'Char'),
              (x-.32, 7.04, 'Steel'), (x-.39, 7.11, 'Char')], 72, bore=True)


def _socket(b):
    # A pierced wedge with a rolled inner lip. A small seam separates castings.
    outer = []
    for j in range(8):
        a = radians(-29.8 + j*7.45)
        outer.append((7.28*cos(a), 7.28*sin(a)))
    for j in range(4):
        r = 7.28-j*1.02
        outer.append((r*cos(radians(29.8)), r*sin(radians(29.8))))
    for j in range(8):
        a = radians(29.8-j*7.45)
        outer.append((3.20*cos(a), 3.20*sin(a)))
    for j in range(4):
        r = 3.20+j*1.02
        outer.append((r*cos(radians(-29.8)), r*sin(radians(-29.8))))

    rows = [([(x, y, z) for y,z in outer], mat) for x,mat in
            ((16.11, 'Recess'), (16.61, 'Char'))]
    for x,r,mat in ((16.61, 1.65, 'Steel'), (16.65, 1.60, 'Char'),
                    (16.65, 1.53, 'Recess'), (16.55, 1.43, 'Black'),
                    (16.18, 1.43, 'Recess'), (16.11, 1.51, 'Char')):
        angles = [tau*(j-4)/24 for j in range(24)]
        rows.append(([(x, PITCH+r*cos(a), r*sin(a)) for a in angles], mat))
    _skin(b, rows, closed=True)


def _lamp(b):
    # Recessed pill lens facing radially out. The undercut sits in the casing.
    rows = []
    for y, r, mat in ((1.29, .318, 'Char'), (1.455, .318, 'Steel'),
                      (1.492, .285, 'Char'), (1.492, .261, 'Recess'),
                      (1.451, .224, 'Black'), (1.451, .191, 'Ion'),
                      (1.493, .167, 'Ion')):
        ring = []
        for side in (1, -1):
            for j in range(7):
                a = (j-3)*tau/12
                ring.append((13.74-side*(.811+r*cos(a)), PITCH+y, side*r*sin(a)))
        rows.append((ring, mat))
    _skin(b, rows)


def _fin(b, angle):
    u,v = cos(angle), sin(angle)
    rows = []
    for w,inset,mat in ((-.067, .034, 'Steel'), (-.033, 0, 'Char'),
                        (.033, 0, 'Steel'), (.067, .034, 'Char')):
        shape = [(9.94+inset, .84+inset), (11.79-inset, .84+inset),
                 (11.69-inset, 1.23-inset), (11.01-inset, 1.89-inset),
                 (9.81+inset, 1.89-inset)]
        rows.append(([(x, PITCH+u*r-v*w, v*r+u*w) for x,r in shape], mat))
    _skin(b, rows)


def _capsule(b):
    # One continuous shell from the seated tail to the spun nose. Each pair of
    # hot bands is separated by the pierced face plate, visible from both sides.
    _turn(b, [
        (9.48, .99, 'Char'), (9.84, .99, 'Steel'), (9.92, .936, 'Char'),
        (10.13, .936, 'Recess'), (10.18, .90, 'Steel'), (11.64, .90, 'Char'),
        (11.82, 1.13, 'Steel'), (11.87, 1.247, 'Steel'), (12.02, 1.247, 'Char'),
        (12.07, 1.102, 'Recess'), (12.56, 1.102, 'Char'), (12.6, 1.32, 'Steel'),
        (12.68, 1.386, 'Steel'), (12.8, 1.386, 'Recess'), (12.84, 1.35, 'Black'),
        (12.90, 1.35, 'Char'), (12.96, 1.414, 'Steel'), (15.23, 1.414, 'Steel'),
        (15.36, 1.36, 'Char'), (15.41, 1.31, 'Brass'), (15.49, 1.31, 'Red'),
        (15.67, 1.31, 'Hot'), (15.70, 1.346, 'Hot'), (15.80, 1.346, 'Brass'),
        (15.84, 1.31, 'Red'), (16.68, 1.31, 'Brass'), (16.72, 1.341, 'Hot'),
        (16.84, 1.341, 'Hot'), (16.87, 1.292, 'Red'), (17.10, 1.292, 'Red'),
        (17.23, 1.187, 'Recess'), (17.26, 1.124, 'Steel'), (17.35, 1.124, 'Steel'),
        (17.74, .974, 'Steel'), (18.20, .692, 'Steel'), (18.41, .51, 'Char'),
        (18.41, .448, 'Recess'), (18.45, .405, 'Steel'), (18.51, .405, 'Steel'),
        (18.55, .358, 'Char')], 24, PITCH)
    _ratchet(b, 12.036, PITCH, 1.284, .535, .147, 12)
    for i in range(6):
        _fin(b, tau*i/6)
    _lamp(b)
    for x in (13.012, 15.046):
        _stud(b, x, PITCH+1.414, .121)


def _stud(b, x, y, r):
    rows = []
    for h,scale,mat in ((-.086, 1., 'Char'), (.015, 1., 'Steel'),
                        (.067, .78, 'Steel'), (.067, .49, 'Black'),
                        (.031, .40, 'Recess')):
        ring = [(x-r*scale*cos(tau*j/10), y+h, r*scale*sin(tau*j/10)) for j in range(10)]
        rows.append((ring, mat))
    _skin(b, rows)


def _brace(b):
    # Each rail runs between adjacent capsules. Its bosses overlap the hoops.
    y, z = 7.165*cos(tau/12), 7.165*sin(tau/12)
    _turn(b, [(9.59, .307, 'Char'), (9.89, .307, 'Steel'), (9.96, .26, 'Black'),
              (10.01, .26, 'Steel'), (10.065, .205, 'Steel'), (15.70, .205, 'Steel'),
              (15.76, .26, 'Black'), (15.83, .26, 'Steel'), (15.89, .307, 'Char'),
              (16.26, .307, 'Char')], 12, y, z)
    _turn(b, [(16.49, .243, 'Char'), (16.76, .243, 'Steel'),
              (16.824, .185, 'Steel'), (16.824, .113, 'Black'),
              (16.77, .093, 'Recess')], 12, y, z)
    for x in (9.44, 16.36):
        _stud(b, x+.077, 7.66, .157)


def build(b):
    """Append the complete moving assembly to a HeroWeapons GeoBuilder."""
    start = len(b.v)
    _turn(b, [(8.75, 1.82, 'Steel'), (8.83, 1.95, 'Steel'), (9.02, 1.95, 'Char'),
              (9.02, 3.24, 'Char'), (9.14, 3.51, 'Char'), (9.81, 3.51, 'Recess'),
              (9.97, 3.3, 'Carbon'), (15.78, 3.3, 'Recess'), (15.93, 3.51, 'Char'),
              (16.72, 3.51, 'Char'), (16.78, 3.19, 'Recess'), (17.08, 3.19, 'Char'),
              (17.18, 3.12, 'Char'), (17.18, 2.85, 'Steel'), (17.24, 2.8, 'Steel'),
              (17.24, 2.71, 'Black'), (17.15, 2.61, 'Recess'), (17.15, 2.18, 'Steel'),
              (17.29, 2.06, 'Char'), (17.71, 2.06, 'Steel'), (17.81, 1.96, 'Steel'),
              (17.81, 1.65, 'Black'), (18.45, 1.65, 'Steel'), (18.60, 1.52, 'Char')], 48)
    _ratchet(b, 16.68, 0., 3.46, .365, .205, 30)
    _turn(b, [(9.055, 7.14, 'Char'), (9.125, 7.30, 'Black'), (9.671, 7.30, 'Char'),
              (9.74, 7.12, 'Char'), (9.74, 3.36, 'Recess'), (9.055, 3.36, 'Char')],
          60, bore=True)
    for x in (9.44, 16.36):
        _hoop(b, x)

    # Author one bay in the radial +Y frame. Repeat vertices and winding
    # exactly so the neutral and indexed poses share a silhouette.
    v0, f0 = len(b.v), len(b.f)
    _socket(b)
    b.cyl(9.017, PITCH, 0, .255, 1.27, .902, 'Steel', n=20, bevel=.045)
    b.cyl(9.01, PITCH, 0, .244, .953, 0, 'Recess', n=20, bevel=.067)
    b.cyl(8.912, PITCH, 0, .144, .766, .606, 'Hot', n=18, bevel=.028)
    b.cyl(8.927, PITCH, 0, .184, .493, 0, 'Char', n=16, bevel=.058)
    _capsule(b)
    _brace(b)
    verts, faces, materials = b.v[v0:], b.f[f0:], b.m[f0:]
    for i in range(1, 6):
        u,v = cos(tau*i/6), sin(tau*i/6)
        offset = len(b.v)-v0
        b.v.extend((x, y*u-z*v, y*v+z*u) for x,y,z in verts)
        b.f.extend(tuple(j+offset for j in face) for face in faces)
        b.m.extend(materials)
    b.v[start:] = [(x, y, z+AXIS_Z) for x,y,z in b.v[start:]]
