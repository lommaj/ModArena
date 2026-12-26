"""Eclipse r01 insulated plasma vessel. Run in Blender 5.3 background mode.
MA_ATELIER points to a private output directory. Pass -- --study to inspect
the unbaked geometry or -- --audit for a clean reload of the exported FBXs.
"""
import json
import os
from math import cos, radians, sin, sqrt, tan, tau
from pathlib import Path
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import Glacier158 as studio
import HeroWeapons157 as forge
from SurfaceDetail158 import finish

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Eclipse158'
STUDY = '--study' in sys.argv
Z = -.14
X = 18.6
ION = (.035, .83, 1.)
GLOW = '35ebff'
SOCKETS = dict(grip_r=(-3, 0, -8.5), grip_l=(12, 0, -8), muzzle=(46, 0, Z))
SUPPORT = (12, -2.5, -7.6)


def ceramic(mat, sheen):
    # Bake an irregular cobalt wash under the glaze and a discontinuous
    # mineral-colored crazing pattern. The worn raised lip is a separate mesh.
    nt = mat.node_tree
    shader = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    coord = next(n for n in nt.nodes if n.type == 'TEX_COORD').outputs['Object']
    link = nt.links.new

    def node(kind, x, y):
        n = nt.nodes.new('ShaderNode'+kind)
        n.location = (x, y)
        return n

    def fade(input_socket, start, end, strength, y):
        n = node('MapRange', -630, y)
        for i, value in enumerate((start, end, 0., strength), 1):
            n.inputs[i].default_value = value
        link(input_socket, n.inputs[0])
        return n.outputs[0]

    scale = node('VectorMath', -1490, -850)
    scale.operation = 'MULTIPLY'
    scale.inputs[1].default_value = (.74, 1., 1.22)
    link(coord, scale.inputs[0])
    cloud = node('TexNoise', -1200, -870)
    cloud.inputs['Scale'].default_value = .148
    cloud.inputs['Detail'].default_value = 4.
    link(scale.outputs[0], cloud.inputs[0])
    wash = fade(cloud.outputs['Fac'], .46, .66, .72, -870)
    base = shader.inputs['Base Color']
    mottled = forge.make_mix_rgba(nt.nodes, nt.links, wash, base.links[0].from_socket,
                                  sheen, loc=(-170, -815))
    cell = node('TexVoronoi', -1190, -1300)
    cell.feature = 'DISTANCE_TO_EDGE'
    cell.inputs['Scale'].default_value = 1.33
    link(scale.outputs[0], cell.inputs[0])
    line = fade(cell.outputs['Distance'], .022, .0005, .18, -1270)
    grain = node('TexNoise', -1070, -1650)
    grain.inputs['Scale'].default_value = 1.15
    grain.inputs['Detail'].default_value = 4.
    link(coord, grain.inputs[0])
    flake = fade(grain.outputs['Fac'], .435, .62, 1., -1640)
    breaks = node('Math', -330, -1210)
    breaks.operation = 'MULTIPLY'
    link(line, breaks.inputs[0])
    link(flake, breaks.inputs[1])
    mixed = forge.make_mix_rgba(nt.nodes, nt.links, breaks.outputs[0], mottled,
                                (.58, .32, .12), loc=(70, -780))
    link(mixed, base)


def scallops(mat):
    # The rotor is one continuous surface. Rub only the crests where the
    # carrier approaches the bushings, leaving dark matte pocket floors.
    tree = mat.node_tree
    coord = next(n for n in tree.nodes if n.type == 'TEX_COORD').outputs['Object']
    shader = next(n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED')
    def vec(op, src, v=None):
        n = tree.nodes.new('ShaderNodeVectorMath')
        n.operation = op
        tree.links.new(src, n.inputs[0])
        if v is not None:
            n.inputs[1].default_value = v
        return n.outputs['Value' if op == 'LENGTH' else 'Vector']
    radius = vec('LENGTH',vec('MULTIPLY',vec('SUBTRACT',coord,(0,0,Z)),(0,1,1)))
    edge = tree.nodes.new('ShaderNodeMapRange')
    tree.links.new(radius,edge.inputs['Value'])
    edge.inputs['From Min'].default_value = 6.46
    edge.inputs['From Max'].default_value = 6.71
    edge.inputs['To Max'].default_value = .72
    for name,color in [('Base Color',(.27,.208,.16)),('Roughness',(.245,)*3),('Metallic',(.81,)*3)]:
        socket = shader.inputs[name]
        result = forge.make_mix_rgba(tree.nodes, tree.links, edge.outputs[0],
                                     socket.links[0].from_socket, color)
        tree.links.new(result,socket)


def palette():
    forge.MAT_DEFS.update({
        'Solar': ((.84,.45,.065),.31,.24,.42,(.99,.77,.47),2.2,(1,2,1),(0,0,0),0,.032,'paint'),
        'Dusk': ((.274,.174,.285),.39,.30,.46,(.73,.53,.36),2.7,(1,2,1),(0,0,0),0,.033,'paint'),
        'Alumina': ((.168,.131,.19),.30,.44,.62,(.47,.38,.43),3.,(1,2,2),(0,0,0),0,.055,'cast'),
        'Witness': ((1.,.575,.037),.43,.24,.35,(.98,.84,.51),2.4,(1,3,1),(0,0,0),0,.024,'paint'),
        'Seal': ((.071,.067,.08),.1,.41,.60,(.16,.147,.18),4,(1,4,1),(0,0,0),0,.07,'grip'),
        'Porous': ((.142,.124,.129),.19,.37,.56,(.29,.28,.25),3,(2,4,2),(0,0,0),0,.085,'grip'),
        'Frame': ((.193,.18,.18),.68,.32,.51,(.66,.57,.47),4,(1,3,3),(0,0,0),0,.074,'cast'),
        'Lip': ((.63,.531,.41),.78,.27,.47,(.91,.82,.69),2,(9,2,2),(0,0,0),0,.048,'metal'),
        'Glass': ((.025,.064,.081),.28,.23,.39,(.058,.07,.087),1,(1,1,1),(0,0,0),0,.006,'glass'),
    })
    mats = forge.build_procedural_materials(GLOW, 3)
    ceramic(mats['Solar'], (.46,.174,.017))
    ceramic(mats['Dusk'], (.038,.032,.078))
    finish(mats['Solar'],enamel=True,span=23.,seams=(23.62,41.16))
    finish(mats['Dusk'],span=29.,amount=.56,seams=(-10.82,13.43))
    finish(mats['Witness'],enamel=True,span=12.,amount=.64)
    for mat in ('Lip', 'Frame', 'Alumina', 'DarkSteel'):
        finish(mats[mat],span=16.,amount=.83)
    scallops(mats['Alumina'])
    return mats


def ovoid(b, profile, mat):
    # The lower arc of each shell is relieved to seat in the fixed cradle.
    sides = 64
    b.loft_x([(x, [(radius*cos(tau*i/sides), Z + radius*sin(tau*i/sides) *
                     (1. if i<=sides//2 else .79)) for i in range(sides)])
              for x,radius in profile], mat, 0)


def fastener(b, x, radius, z=Z):
    for side in (-1, 1):
        for offset, size, depth, mat, n in [
                (-.08,.55,.29,'Seal',22), (.035,.451,.19,'Lip',22),
                (.13,.354,.096,'Frame',18), (.168,.185,.041,'Seal',6)]:
            b.cyl(x, side*(radius+offset), z, depth, size, mat=mat, n=n,
                  axis='Y', bevel=min(.033,depth*.34))


def crescent(b):
    # Physical tapered glass inlay on a sealed cap. In the rear view +Y is
    # the left edge. A narrow flat end at each horn avoids zero-area faces.
    bm = bmesh.new()
    loops = []
    for i in range(45):
        f = i/44
        a = radians(-17+127*f)
        outside = 4.31
        inside = outside - .059 - .66*sin(f*tau/2)
        loops.append([bm.verts.new((x, r*cos(a), Z+r*sin(a)))
                      for x,r in [(-11.78,outside),(-11.93,outside),(-11.93,inside),(-11.78,inside)]])
    for u,v in zip(loops,loops[1:]):
        for i in range(4):
            bm.faces.new([u[i-1],v[i-1],v[i],u[i]])
    bm.faces.new(loops[0])
    bm.faces.new(loops[-1])
    b.add_bm(bm,'Ion')


def vessel(b):
    ovoid(b,[(-10.86,5.05),(-10.72,5.51),(-10.3,5.87),(-9.45,6.31),
             (-8.2,6.75),(-6.3,7.21),(-3.,7.83),(1.,8.29),(5.,8.43),
             (8.,8.39),(11.,8.15),(13.16,7.87),(13.45,7.76),(13.53,7.64)],'Dusk')
    ovoid(b,[(23.59,7.68),(23.66,7.91),(23.92,8.01),(26.8,8.19),(29.,8.18),
             (32.,7.89),(35.,7.31),(37.,6.68),(38.7,5.89),(39.9,5.09),
             (40.67,4.41),(41.12,3.83),(41.2,3.51)],'Solar')
    fastener(b, 9.51, 8.25)
    fastener(b, 26., 8.16)
    fastener(b, -6.4, 6.57, -2.48)
    for x, length, outer, inner, mat, bevel in [
            (-10.95,.52,5.37,4.79,'Lip',.146), (-11.24,.75,5.19,4.27,'Frame',.2),
            (-11.54,.49,4.71,4.3,'Seal',.115), (-11.53,.71,4.39,0,'Glass',.068),
            (41.17,.79,3.89,1.9,'Seal',.17), (41.62,.49,3.54,1.91,'Lip',.09),
            (42.1,1.18,3.05,1.85,'Frame',.094), (44.25,3.5,3.19,1.75,'DarkSteel',.15),
            (45.76,.36,3.23,2.91,'Frame',.085), (45.64,.21,2.08,1.62,'Frame',.064),
            (44.,2.95,1.81,1.43,'Seal',.11), (42.21,.14,1.94,0,'Glass',.04)]:
        b.cyl(x,0,Z,length,outer,inner,mat,n=48,bevel=bevel,segs=2)
    crescent(b)
    # The stationary end cheeks and the axle leave a free annular volume.
    for x,mat in [(13.72,'Frame'),(14.11,'Lip'),(14.52,'Seal'),
                  (22.67,'Seal'),(23.06,'Lip'),(23.44,'Frame')]:
        b.cyl(x,0,Z,.46,7.91 if mat=='Lip' else 7.59,3.,mat,n=56,bevel=.09,segs=2)
    b.cyl(X,0,Z,10.5,3.18,mat='Frame',n=40,bevel=.12)
    b.cyl(14.82,0,Z,.24,7.66,6.58,'Ion',n=56,bevel=.052)


def rotor(a):
    # One smooth eight-scallop carrier. Each pocket dies into the shoulder
    # instead of breaking the silhouette or passing through the inner sleeve.
    n = 112
    bm = bmesh.new()
    rows = []
    for dx, r, depth in [(-3.44,3.52,0),(-3.44,6.4,0),(-3.34,6.61,0),(-3.12,6.7,0),
                         (-2.79,6.7,.04),(-2.36,6.7,.38),(-1.81,6.7,.8),(-1.14,6.7,.99),
                         (0,6.7,1.08),(1.14,6.7,.99),(1.81,6.7,.8),(2.36,6.7,.38),
                         (2.79,6.7,.04),(3.12,6.7,0),(3.34,6.61,0),(3.44,6.4,0),(3.44,3.52,0)]:
        row = []
        for i in range(n):
            t = tau*i/n
            rad = r - depth * (.5+.5*cos(8*t))**1.4
            row.append(bm.verts.new((X+dx,rad*cos(t),Z+rad*sin(t))))
        rows.append(row)
    for j in range(len(rows)):
        p,q = rows[j-1],rows[j]
        for i in range(n):
            bm.faces.new([p[i-1],q[i-1],q[i],p[i]])
    a.add_bm(bm,'Alumina')
    a.box(X,0,Z+6.39,4.51,2.82,1.53,'Witness',.26,3)


def keel(b):
    # The sealed bridge passes under the action. Concave floor keeps the
    # index inside its clearance envelope throughout continuous rotation.
    arc = []
    for r,angles in [(7.44,range(-38,39,4)),(8.16,range(38,-39,-4))]:
        arc.extend((r*sin(radians(t)), Z-r*cos(radians(t))) for t in angles)
    b.loft_x([(9.5,arc),(27.4,arc)],'Frame',.112,2)
    studio.shell(b,[(-9.47,2.42,-6.74,-4.48,.37),(-7.01,2.87,-7.22,-4.54,.41),
                    (-3,3.13,-7.54,-4.82,.42),(4.84,3.19,-7.61,-5.06,.46),
                    (9.1,3.35,-7.92,-5.35,.49),(12.68,3.61,-8.01,-5.44,.5)],'Frame',.18)
    studio.shell(b,[(7.65,3.17,-8.15,-6.46,.41),(10.,3.91,-8.35,-6.31,.63),
                    (13.,4.03,-8.29,-6.47,.61)],'Porous',.19)
    studio.shell(b,[(24.8,3.51,-8.19,-5.68,.58),(28.,4.,-8.01,-5.42,.61),
                    (33.,3.66,-7.51,-4.97,.56),(36.4,2.67,-6.23,-4.1,.5),
                    (37.82,2.16,-5.44,-3.51,.4)],'Frame',.216)
    for i in range(10):
        x = 25.23+.94*i
        b.box(x,0,-7.61+.104*(x-25.23),.61,6.42,1.37,'Porous',.22,2,(0,-.104,0))
    for i in range(5):
        b.box(8.46+i*.95,0,-7.83,.61,6.68,1.21,'Seal',.235)
    # Short, palm-filling squeeze handle with a flared heel.
    def band(z, cx, w, h):
        return [(cx+w*cos(tau*i/24), h*sin(tau*i/24), z) for i in range(24)]
    bm = bmesh.new()
    profiles = [(-6.25,-2.34,4.66,2.75),(-7.11,-2.58,4.21,2.39),
                (-7.64,-2.82,3.38,2.09),(-8.46,-3.,2.96,1.91),(-9.35,-3.17,2.72,1.87),
                (-10.62,-3.33,2.53,1.79),(-13.46,-3.82,2.54,1.82),(-15.22,-4.08,2.67,1.92),
                (-15.54,-4.15,2.75,1.97),(-15.98,-4.24,2.61,1.85)]
    rings = [[bm.verts.new(p) for p in band(*spec)] for spec in profiles]
    for i,j in zip(rings,rings[1:]):
        for k in range(len(i)):
            bm.faces.new([i[k-1],i[k],j[k],j[k-1]])
    bm.faces.new(rings[0])
    bm.faces.new(rings[-1])
    b.add_bm(bm,'Porous',.114,2)
    for i in range(4):
        b.box(-1.3-i*.26,0,-9.24-1.44*i,1.16,2.72,1.23,'Seal',.34,3,(0,.15,0))
    b.box(-4.19,0,-15.92,4.31,3.03,.57,'Frame',.228,3)


def meshes():
    b,a = forge.GeoBuilder(),forge.GeoBuilder()
    vessel(b)
    keel(b)
    rotor(a)
    mats = palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),('','_Action'))]


def spin(deg):
    base = Vector((0,0,Z))
    return Matrix.Translation(base) @ Matrix.Rotation(radians(deg),4,'X') @ Matrix.Translation(-base)


def render(objs, folder):
    scene = bpy.context.scene
    scene.world = bpy.data.worlds.new('Eclipse studio')
    scene.world.color = (.041,.052,.078)
    scene.cycles.use_denoising = True
    scene.cycles.samples = 5 if STUDY else 14
    for eye,size,power,rgb in [
            ((35,36,50),39,48800,(1.,.89,.75)), ((27,-34,22),30,53500,(.58,.79,1.)),
            ((-45,24,20),24,20500,(.96,.98,1.)), ((15,18,-48),27,11500,(.82,.93,1.)),
            ((73,-11,9),21,18000,(1.,.88,.68))]:
        bpy.ops.object.light_add(type='AREA',location=eye)
        light = bpy.context.object
        light.data.energy = power
        light.data.size = size
        light.data.color = rgb
        light.rotation_euler = (Vector((17,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam = scene.camera = bpy.context.object
    cam.data.clip_start = .1
    scene.render.resolution_percentage = 75 if STUDY else 100
    scene.render.resolution_x,scene.render.resolution_y = 1280,720
    shader = next(n for n in bpy.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    for key,eye,target,lens,scale in [
            ('pickup',(-50,63,33),(16,0,-3),39,None),
            ('side',(17,130,-4),(17,0,-4),0,69),
            ('play',None,None,0,None),
            ('front',(116,0,-4),(0,0,-4),0,52),
            ('rear',(-79,0,-4),(0,0,-4),0,52),
            ('detail',(3,50,26),(18,0,1),69,None),
            ('pulse',(3,50,26),(18,0,1),69,None),
            ('underside',(8,42,-40),(16,0,-5),52,None),
            ('play-pulse',None,None,0,None)]:
        if STUDY and key in ('front','rear','detail','play-pulse'):
            continue
        active = key in ('pulse','play-pulse')
        objs[1].matrix_world = spin(-180 if key=='underside' else (-45 if active else 0))
        shader.inputs['Emission Strength'].default_value = 5.7 if active else 1.4
        if eye is None:
            pitch,yaw,roll = 1.,-16.5,-24.
            inverse = (Matrix.Rotation(radians(-yaw),3,'Z') @ Matrix.Rotation(radians(-pitch),3,'Y') @
                       Matrix.Rotation(radians(roll),3,'X')).transposed()
            cam.location = inverse @ Vector((-61.,18.9,12.8))/.86
            fwd = inverse @ Vector((1,0,0))
            up = inverse @ Vector((0,0,1))
            cam.rotation_euler = Matrix((fwd.cross(up),up,-fwd)).transposed().to_euler()
            cam.data.type = 'PERSP'
            cam.data.sensor_fit = 'HORIZONTAL'
            cam.data.sensor_width = 36
            cam.data.lens = 18/tan(radians(38))
        else:
            forge.point_camera(cam,eye,target,lens,scale)
        scene.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
    objs[1].matrix_world = spin(0)


def configure():
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    scene.render.threads_mode = 'FIXED'
    scene.render.threads = 3
    bpy.context.preferences.filepaths.save_version = 0
    print(forge.configure_cycles(scene,samples=8,use_gpu=True), flush=True)


def measure(objs, exported=False):
    report = {}
    parts = []
    for obj in objs:
        mesh = obj.data
        mesh.calc_loop_triangles()
        bm = bmesh.new()
        bm.from_mesh(mesh)
        assert all(edge.is_manifold and edge.is_contiguous for edge in bm.edges), obj.name
        bm.free()
        pts = [obj.matrix_world @ v.co for v in mesh.vertices]
        faces = [tuple(t.vertices) for t in mesh.loop_triangles]
        shortest = min((pts[f[i]]-pts[f[i-1]]).length for f in faces for i in range(3))
        smallest = min(t.area for t in mesh.loop_triangles)
        mats = [m.name.partition('.')[0] for m in mesh.materials]
        record = dict(triangles=len(faces),bounds=studio.bounds(pts),slots=mats,
                      min_edge_cm=shortest,min_area_cm2=smallest)
        print(obj.name,record,flush=True)
        assert shortest>.001 and smallest>.000055 and all(t.normal.length>.98 for t in mesh.loop_triangles)
        if exported:
            assert len(faces)==len(mesh.polygons) and mesh.uv_layers.active
            assert all(-.001<=u<=1.001 for loop in mesh.uv_layers.active.data for u in loop.uv)
            assert sorted(mats)==['Chassis_'+NAME]+(['Ion'] if obj==objs[0] else [])
        report[obj.name] = record
        parts.append((pts,faces))
    body,action = parts
    fixed = BVHTree.FromPolygons(*body,all_triangles=True)
    lo,hi = studio.bounds(action[0])
    radius = lambda p: sqrt(p.y*p.y+(p.z-Z)**2)
    outer = max(map(radius,action[0]))
    # A 112-sided sleeve has an inner chord radius above 3.51. Prove
    # the bound on the actual triangles, not merely the nominal vertices.
    def nearest_axis(points):
        # Every axial projection is bounded by the most inward support
        # plane drawn normal to the projected triangle centroid.
        axis = sum((Vector((0,p.y,p.z-Z)) for p in points),Vector()).normalized()
        return min((p-Vector((0,0,Z))).dot(axis) for p in points)
    inner = min(nearest_axis([action[0][j] for j in tri]) for tri in action[1])
    assert 3.48<inner<3.53 and 7.15<outer<7.35, (inner,outer)
    def gap(points):
        return max(lo[0]-max(p.x for p in points),min(p.x for p in points)-hi[0],
                   inner-max(map(radius,points)), nearest_axis(points)-outer)
    clearance = min(gap([body[0][j] for j in tri]) for tri in body[1])
    print('Full revolution lower bound',clearance,'cm',flush=True)
    assert clearance>.07, ('Fixed triangles intrude into rotor envelope',clearance)
    # Use both directions, including the under-bridge pass and wraparound.
    for deg in range(-360,361,5):
        turn = spin(deg)
        moved = BVHTree.FromPolygons([turn @ p for p in action[0]],action[1],all_triangles=True)
        assert not fixed.overlap(moved), ('Wheel obstruction',deg)
    grips = {}
    for key,point in [('rear',SOCKETS['grip_r']),('world',SOCKETS['grip_l']),('local',SUPPORT)]:
        center = Vector((point[0],-point[1],point[2]))
        hits = []
        for axis in ((0,1,0),(0,-1,0)) if key=='rear' else ((0,0,1),):
            direction = Vector(axis)
            hit = fixed.ray_cast(center-direction*8,direction,11)[0]
            assert hit is not None and (hit-center).length<(2.5 if key=='rear' else 1), (key,hit)
            hits.append(list(hit))
        grips[key] = hits
    # Conservative palm and wrapped-finger proxies, in cm. Palm extends
    # aft underneath the guard. Thumb and fingers stop ahead of the rotor.
    hand = [((12.,2.5,-9.88),(3.8,2.6,1.6)),((12.,0,-10.1),(4.6,3.5,1.85)),
            ((11.08,5.29,-6.08),(3.45,1.27,2.09)),((10.99,-5.56,-5.91),(3.51,1.34,2.1))]
    def envelope_clearance(center,half):
        x,y,z = center
        a,b,c = half
        return max(lo[0]-x-a,x-a-hi[0],sqrt(max(0,abs(y)-b)**2+max(0,abs(z-Z)-c)**2)-outer)
    hand_gap = min(envelope_clearance(*spec) for spec in hand)
    assert hand_gap>.3, hand_gap
    lip = studio.bounds([p for p in body[0] if p.x>45.99])
    assert all(abs((lip[0][i]+lip[1][i])/2-SOCKETS['muzzle'][i])<.01 for i in range(3))
    mesh = objs[0].data
    ion = [body[0][v] for p in mesh.polygons if mesh.materials[p.material_index].name=='Ion'
           for v in p.vertices]
    assert all(p.x<-11.7 or 14.69<p.x<14.95 for p in ion)
    return dict(meshes=report,lip=lip,contacts=grips,ion=studio.bounds(ion),
                samples=145,degrees=[-360,360],radius=[inner,outer],
                clearance_cm=clearance,hand_boxes=hand,hand_proxy_gap_cm=hand_gap)


def audit():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    objs = []
    for suffix in ('','_Action'):
        name = 'SM_'+NAME+suffix
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=str(ROOT/'fbx'/(name+'.fbx')),use_custom_normals=True)
        added = set(bpy.data.objects)-before
        assert len(added)==1
        obj = added.pop()
        assert obj.name==name and obj.type=='MESH'
        objs.append(obj)
    report = measure(objs,exported=True)
    report['atlas_gap_px'] = studio.atlas_gap(objs)
    (ROOT/'roundtrip.json').write_text(json.dumps(report,indent=2,allow_nan=False))
    return report


def main():
    if '--audit' in sys.argv:
        audit()
        return
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'EclipseBaked.blend'))
        configure()
        render([bpy.data.objects['SM_'+NAME+s] for s in ('','_Action')],ROOT/'review')
        return
    folder = ROOT/('study' if STUDY else 'review')
    for d in (folder,ROOT/'fbx',ROOT/'textures'):
        d.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    configure()
    objs = meshes()
    source = measure(objs)
    if STUDY:
        render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'EclipseSource.blend'),compress=True)
    # Reuse the linear-to-sRGB and atlas protection shared with Pulse.
    previous = studio.NAME
    try:
        studio.NAME = NAME
        tex = studio.bake(objs)
    finally:
        studio.NAME = previous
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'EclipseBaked.blend'),compress=True)
    render(objs,folder)
    result = audit()
    rig = dict(id=NAME,**SOCKETS,ion=ION)
    for key in ('triangles','bounds'):
        rig[key] = {name:entry[key] for name,entry in result['meshes'].items()}
        for name,value in rig[key].items():
            np.testing.assert_allclose(source['meshes'][name][key],value,rtol=0,atol=.0001)
    for lower,upper in rig['bounds'].values():
        lower[1],upper[1] = -upper[1],-lower[1]
    (ROOT/'rig.json').write_text(json.dumps(rig,indent=2,allow_nan=False))


if __name__=='__main__':
    main()
