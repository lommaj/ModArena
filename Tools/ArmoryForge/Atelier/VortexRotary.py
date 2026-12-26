"""Vortex rotary art variant. MA_ATELIER is an isolated build directory.
Run blender -b --factory-startup --python-exit-code 1 -P VortexRotary.py
Optional -- --study, --audit, or --review. Geometry authored in cm.
"""
import os, sys, json
from math import pi, sin, cos, radians, tau
from pathlib import Path
import bpy, bmesh
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import HeroWeapons157 as forge
import Glacier158 as studio
import Vortex158 as base
from SurfaceDetail158 import finish

ROOT=Path(os.environ['MA_ATELIER']).resolve()
NAME='Vortex158'
ION=(.0865,.847,1.)
GLOW='53edff'
Z=-.81
AXIS=-4.8
STUDY='--study' in sys.argv
SUFFIXES=('', '_Action')
SOCKETS=base.SOCKETS

def palette():
    def mat(name,c,metal=.74,rough=.32,style='metal',glow=(0,0,0),strength=0):
        forge.MAT_DEFS[name]=(c,metal,rough-.057,rough+.085,(.65,.606,.53),2.85,(1,7,3),glow,strength,.041,style)
    mat('Steel',(.567,.59,.615),.87,.288)
    mat('Socket',(.205,.228,.263),.81,.32)
    mat('Titanium',(.654,.654,.647),.8,.22)
    mat('Ink',(.06,.06,.06),.25,.44)
    mat('Gun',(.394,.423,.458),.79,.33,'cast')
    mat('Char',(.244,.264,.309),.68,.3,'cast')
    mat('Brass',(.754,.491,.235),.85,.29)
    mat('Recess',(.119,.131,.153),.54,.415)
    mat('Black',(.072,.078,.095),.044,.58,'grip')
    mat('Carbon',(.21,.227,.255),.43,.317)
    mat('Red',(.61,.138,.073),.18,.367,'paint')
    mat('Hazard',(.96,.666,.088),.26,.355,'paint')
    mat('Hot',(.987,.28,.058),.21,.29,'glass',(1,.091,.009),3.25)
    mat('Board',(.061,.23,.198),.54,.29,'glass')
    mat('Beam',(.19,.85,1.),.06,.2,'glass',(.056,.68,1.),3.45)
    mat('Pane',(.027,.138,.183),.21,.185,'glass',(.001,.047,.07),.76)
    mat('Heat',(.247,.198,.344),.85,.25)
    mat('Chalk',(.865,.848,.784),.09,.55,'paint')
    mats=forge.build_procedural_materials(GLOW,3.2)
    for i,key in enumerate(('Gun','Steel','Brass','Char','Hazard','Recess')):
        finish(mats[key],span=14+i,amount=.83 if key!='Steel' else .55,offset=(.11*i,.74,.581))
        if key in ('Char','Gun','Hazard'):
            studio.scuff(mats[key],(.522,.473,.367))
    # Limit glare over the panel and dissolve the board into smoked teal.
    for key,c in [('Pane',(.003,.097,.134)),('Board',(.009,.065,.046))]:
        shader=next(n for n in mats[key].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
        for label,value in [('Base Color',(*c,1.)),('Roughness',.52),('Metallic',.13),('Coat Weight',.05),('Specular IOR Level',.18),('Emission Color',(*c,1.)),('Emission Strength',.71)]:
            inp=shader.inputs[label]
            for l in list(inp.links):mats[key].node_tree.links.remove(l)
            inp.default_value=value
    # Crossed tows wrap around the barrel. Keep the weave out of the grip.
    tree=mats['Carbon'].node_tree
    nodes,links=tree.nodes,tree.links
    bsdf=next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
    tc=nodes.new('ShaderNodeTexCoord')
    mp=nodes.new('ShaderNodeMapping')
    mp.inputs['Rotation'].default_value=(0,.72,0)
    links.new(tc.outputs['Object'],mp.inputs[0])
    ck=nodes.new('ShaderNodeTexChecker')
    ck.inputs['Scale'].default_value=6.5
    ck.inputs[1].default_value=(.022,.024,.032,1)
    ck.inputs[2].default_value=(.067,.071,.083,1)
    links.new(mp.outputs[0],ck.inputs[0])
    links.new(ck.outputs[0],bsdf.inputs['Base Color'])
    bump=nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value=.33
    bump.inputs['Distance'].default_value=.022
    links.new(ck.outputs[1],bump.inputs['Height'])
    links.new(bump.outputs[0],bsdf.inputs['Normal'])
    return mats

def hose(b,knots,r,mat):
    # Interpolate with a transported ring frame for curved, capped leads.
    ps=list(map(Vector,knots))
    points=[]
    for i in range(len(ps)-1):
        a,c=ps[i:i+2]
        u=(c-ps[max(0,i-1)])*.5
        v=(ps[min(len(ps)-1,i+2)]-a)*.5
        for j in range(5):
            t=j/5
            points.append(a*(1-3*t*t+2*t**3)+u*t*(1-t)**2+c*t*t*(3-2*t)+v*t*t*(t-1))
    points.append(ps[-1])
    bm=bmesh.new()
    last=None
    normal=Vector((0,1,0))
    for i,p in enumerate(points):
        d=(points[min(i+1,len(points)-1)]-points[max(i-1,0)]).normalized()
        if abs(normal.dot(d))>.99: normal=Vector((0,0,1))
        cross=d.cross(normal).normalized()
        normal=cross.cross(d).normalized()
        ring=[bm.verts.new(p+r*(normal*cos(k*tau/10)+cross*sin(k*tau/10))) for k in range(10)]
        if last:
            for k in range(10):bm.faces.new((last[k-1],last[k],ring[k],ring[k-1]))
        else:bm.faces.new(ring)
        last=ring
    bm.faces.new(ring)
    b.add_bm(bm,mat)

def hazard(b,x):
    # Alternating parallelograms on the cylindrical collar.
    b.cyl(x,0,Z,1.36,4.154,3.72,'Char',n=64,bevel=.053)
    for j in range(12):
        bm=bmesh.new()
        rows=[]
        for k in range(5):
            a=j*tau/12+k*.27/4
            rows.append([bm.verts.new((x+u,r*cos(a+u*.177),Z+r*sin(a+u*.177))) for u,r in
                        ((-.512,4.129),(.512,4.129),(.512,4.192),(-.512,4.192))])
        for u,v in zip(rows,rows[1:]):
            for i in range(4):bm.faces.new((u[i-1],u[i],v[i],v[i-1]))
        for row in (rows[0],rows[-1]):bm.faces.new(row)
        b.add_bm(bm,'Hazard',.012,1)
    for s in (-1,1): b.cyl(x+s*.603,0,Z,.115,4.196,4.04,'Steel',n=44,bevel=.023)

def tube(b):
    for x,l,r,ri,m in [(30.19,22.96,3.66,3.23,'Recess'),(40.93,1.66,3.99,3.45,'Gun'),
                (41.58,.36,4.06,3.44,'Steel'),(39.95,.47,3.84,3.42,'Char'),
                (38.56,2.63,3.777,3.59,'Carbon'),(37.25,.55,3.93,3.48,'Recess'),
                (31.38,11.42,3.883,3.42,'Gun'),(23.644,4.17,3.97,3.49,'Carbon'),
                (20.068,2.63,3.968,0,'Char'),(19.088,.82,4.1,0,'Steel')]:
        b.cyl(x,0,Z,l,r,ri,m,n=56,bevel=min(.086,l*.195),segs=2)
    for x in (32,36.8,39.29):
        b.cyl(x,0,Z,.33,3.41,3.095,'Black',n=48,bevel=.075)
    for x in (21.168,25.791):hazard(b,x)
    for side in (0,180):
        for a in (-60,60):
            b.arc_band(34.873,0,Z,5.79,3.859,4.043,side+a-28,side+a+28,'Steel',n=13,bevel=.052)
            for x in (32.427,37.32):
                for ang in (side+a-20,side+a+20):
                    q=radians(ang)
                    b.cyl(x,4.033*cos(q),Z+4.033*sin(q),.185,.213,0,'Char',axis='Y',rot=(q,0,0),n=10,bevel=.047)
    for x in (38.52,28.2):
        for i in range(4):
            b.box(x+(i-1.5)*.271,3.909 if x<37 else 3.791,Z+.12,.055,.08,1.004,'Chalk',.009,1,(0,-.17,0))
        b.box(x,3.951 if x<37 else 3.836,Z+.17,1.35,.043,.065,'Chalk',.009,1,(0,.41,0))
    # Hollow opposed vent stubs. Heat bluing at each rim, recessed port inserts.
    for s in (1,-1):
        t=s*.46
        for h,w,r,ri,m in ((3.93,.86,1.358,.89,'Char'),(4.49,.5,1.174,.84,'Steel'),
                           (5.406,1.553,1.096,.859,'Brass'),(6.217,.66,1.132,.85,'Heat'),
                           (6.55,.098,1.126,.864,'Steel'),(4.7,.08,1.,0,'Hot')):
            b.cyl(37.1+h*sin(.46),0,Z+s*h*cos(.46),w,r,ri,m,axis='Z',rot=(0,t,0),n=24,bevel=.038)
        for j in range(2):
            for k in range(9):
                a=tau*(k+j*.5)/9
                h=5.49+.603*j
                axis=Vector((sin(.46),0,s*cos(.46)))
                norm=Vector((cos(.46)*cos(a),sin(a),-s*sin(.46)*cos(a)))
                p=Vector((37.1,0,Z))+axis*h+norm*(1.086+.033*j)
                rot=Vector((1,0,0)).rotation_difference(norm).to_euler()
                b.cyl(*p,.079,.183,0,'Recess',n=10,bevel=.018,rot=rot)
                if not j:b.cyl(*(p+.037*norm),.028,.096,0,'Hot',n=8,bevel=.009,rot=rot)
    for side in (-1,1):
        b.cyl(30.6,side*3.942,Z-.94,.79,.72,0,'Char',axis='Y',n=20,bevel=.071)
        b.cyl(30.6,side*4.361,Z-.94,.19,.53,0,'Steel',axis='Y',n=16,bevel=.035)
        hose(b,[(30.6,side*4.34,-1.75),(30.6,side*4.87,-1.75),(29.7,side*5.068,-1.87),
             (27.6,side*5.068,-2.13),(26.3,side*5.04,-3.92),(25.1,side*4.75,-5.022),
             (20.3,side*3.81,-5.143),(19.58,side*2.45,-4.9)],.211,'Recess')
        for x in (29.7,29.35,29.):
            b.cyl(x,side*5.068,-1.9,.24,.301,0,'Steel',n=12,bevel=.026)
    hose(b,[(27.98,0,2.79),(27.98,0,4.071),(27.15,0,4.81),(25.4,0,4.904),(23,0,4.904)],.288,'Char')
    b.cyl(27.98,0,3.13,.91,.583,0,'Steel',axis='Z',n=16)

def frame(b):
    # Spine above the drum, two end bells and fixed bearing faces.
    b.prism_xz([(4,1.99),(8.441,1.99),(8.548,3.49),(18.773,3.49),(19.59,2.2),
                (23.91,2.2),(22.6,5.34),(21.24,5.68),(7.11,5.68)],-1.061,1.061,'Gun',.155,2)
    b.box(14.6,0,5.69,15.6,1.47,.44,'Recess',.096,2)
    for i in range(20):
        b.box(7.8+i*.724,0,5.982,.426,1.833,.323,'Steel',.063,1)
    for s in (-1,1):
        b.box(14.6,s*1.083,4.898,7.665,.134,.545,'Recess',.063,2)
        b.box(14.6,s*1.162,4.898,6.81,.112,.101,'Brass',.034,1)
        for x in (8.174,20.731):base.fastener(b,x,1.119*s,4.617,s,.426)
    for x in (8.41,18.94):
        b.cyl(x,0,AXIS,.57,2.791,0,'Char',n=36,bevel=.101)
        b.cyl(x,0,AXIS,.67,1.855,0,'Steel',n=32,bevel=.09)
    b.box(20.681,0,-5.64,3.92,4.136,3.84,'Gun',.46,3)
    b.cyl(21.,0,-10.257,6.272,1.852,0,'Recess',n=24,axis='Z',bevel=.237,segs=2)
    for i in range(4):
        b.cyl(21.,0,-8.14-1.439*i,1.405,2.027,0,'BlackRubber',n=24,axis='Z',bevel=.158,segs=2)
    b.cyl(21.,0,-13.48,.762,2.163,0,'Gun',n=24,axis='Z',bevel=.17,segs=2)
    b.cyl(21.,0,-13.834,.152,1.51,1.267,'Steel',n=18,axis='Z',bevel=.032)
    # Receiver socket and curved rubber backstrap.
    b.box(5.022,0,-4.8,6.895,3.68,2.331,'Char',.27,3)
    b.prism_xz([(4.89,-4.91),(8.419,-4.91),(8.413,-8.413),(6.77,-14.6),(2.086,-14.32),
                (2.681,-11.362),(4.472,-6.04)],-1.775,1.775,'Gun',.31,3)
    for i in range(4):
        h=-7.335-1.715*i
        b.box(min(6.207,5.885+(h+9.5)*.241),0,h,4.285,3.82,1.978,'BlackRubber',.362,3,(0,.186,0))
    b.box(4.68,0,-14.38,4.82,4.062,.94,'Char',.245,2,(0,.114,0))
    for side in (-1,1):
        b.box(4.347,1.915*side,-9.672,.256,.147,1.125,'Ion',.063,2,(0,.204,0))
        base.fastener(b,5.851,1.877*side,-13.635,side,.266)
        b.cyl(20.79,2.031*side,-5.723,.661,1.009,0,'Recess',axis='Y',n=24,bevel=.053)
        b.cyl(20.79,2.391*side,-5.723,.261,.731,0,'Steel',axis='Y',n=24,bevel=.06)
        b.cyl(20.79,2.561*side,-5.723,.168,.402,0,'Char',axis='Y',n=12,bevel=.038)
    # Recessed optic frame, lens and adjustment knobs.
    b.box(4.683,0,2.74,6.533,3.331,.647,'Recess',.141,2)
    b.box(4.846,0,3.79,7.453,4.162,1.843,'Gun',.372,3)
    b.box(4.985,0,4.34,4.32,4.643,1.251,'Char',.262,3)
    cross=lambda w,h:base.section(w,h,6.113,.477,28)
    base.hollow(b,[(4.131,cross(2.218,1.983)),(7.213,cross(2.218,1.983)),
                   (7.213,cross(1.798,1.536)),(4.131,cross(1.798,1.536))],'Gun',.084,2)
    b.box(6.717,0,6.06,.126,3.82,3.283,'Pane',.054,1)
    for s in (-1,1):
        for x,r in ((3.31,.451),(6.69,.853)):
            b.cyl(x,2.29*s,4.023,.91,r,0,'Recess',axis='Y',n=24,bevel=.075)
            b.cyl(x,2.737*s,4.023,.18,r*.79,0,'Steel',axis='Y',n=24,bevel=.051)
            b.box(x,2.831*s,4.023,r*1.31,.045,.076,'Black',.016,1,(0,.63,0))
        for x in (3.6,5.4):base.fastener(b,x,1.79*s,2.801,s,.324)
        b.cyl(6.723,s*3.49,1.61,.61,.261,0,'Recess',axis='Z',n=16)
        b.cyl(6.723,s*3.49,1.93,.18,.203,0,'Steel',axis='Z',n=12)
        b.box(10.864,s*1.113,5.445,1.341,.633,.61,'Recess',.072)
        hose(b,[(6.723,s*3.49,1.91),(6.723,s*3.49,2.533),(7.671,s*3.475,3.457),
                (8.383,s*2.379,4.759),(9.589,s*1.506,5.362),(10.78,s*1.203,5.445)],.117,'Red')
    display(b)

def display(b):
    # Recessed range graphic and six physical status ticks. Ammo comes from the game HUD.
    x=18.8
    b.box(x,0,6.298,1.111,4.773,.494,'Char',.144,2)
    b.cyl(x,0,6.482,4.969,.39,0,'Steel',axis='Y',n=14)
    b.box(x,0,8.345,.131,6.87,3.91,'Pane',.06,2)
    for s in (-1,1):
        b.box(x,s*3.432,8.35,.18,.113,3.895,'Ion',.038,1)
        b.box(x,0,8.35+s*1.891,.18,6.87,.125,'Ion',.038,1)
    for face in (-1,1):
        dx=x+.071*face
        for r in (1.307,.757):
            b.cyl(dx,.42,8.34,.042,r,r-.077,'Ion',n=36,bevel=0)
        for s in (-1,1):
            b.box(dx,.42,8.34+s*.973,.052,.071,1.233,'Ion',0)
            b.box(dx,.42+s*.914,8.34,.052,1.073,.075,'Ion',0)
            for i in range(6):
                b.box(dx,s*2.56,7.262+i*.42,.046,.728 if i!=5 else 1.04,.165,'Ion',.018,1)
        b.cyl(dx,.42,8.34,.047,.142,0,'Hot',n=12,bevel=.016)

def make_meshes():
    import VortexDrum, VortexStock
    b,a=forge.GeoBuilder(),forge.GeoBuilder()
    tube(b)
    frame(b)
    VortexStock.build(b)
    VortexDrum.build(a)
    a.m=['Beam' if m=='Ion' else m for m in a.m]
    mats=palette()
    return [g.to_object('SM_'+NAME+suffix,mats) for g,suffix in zip((b,a),SUFFIXES)]

def spin(angle):
    return Matrix.Translation((0,0,AXIS)) @ Matrix.Rotation(radians(angle),4,'X') @ Matrix.Translation((0,0,-AXIS))

def render(objs,folder):
    folder.mkdir(exist_ok=True)
    sc=bpy.context.scene
    sc.world=bpy.data.worlds.new('Foundry')
    sc.world.color=(.097,.121,.164)
    sc.cycles.use_denoising=True
    sc.cycles.samples=6 if STUDY else 15
    for eye,size,power,rgb in [
            ((35,36,47),35,48500,(1.,.86,.74)), ((27,-35,21),26,63500,(.42,.738,1.)),
            ((-35,16,14),24,24700,(.92,.955,1.)), ((13,18,-48),26,13500,(.68,.823,1.)),
            ((76,-12,9),20,22000,(.91,.79,.62)),((-13,-29,6),13,20900,(1,.47,.219))]:
        bpy.ops.object.light_add(type='AREA',location=eye)
        light=bpy.context.object
        light.data.energy,light.data.size,light.data.color=power,size,rgb
        light.rotation_euler=(Vector((15,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam=sc.camera=bpy.context.object
    cam.data.clip_start=.1
    sc.render.resolution_percentage=100
    sc.render.resolution_x,sc.render.resolution_y=1280,720
    views=[('pickup',(49,88,18),(15,0,-1.9),54,None),('play',None,None,0,None),
           ('reverse',(-32,-76,21),(15,0,-2),49,None),
           ('under',(26,56,-51),(15,0,-3),42,None),
           ('detail',(31,32,10),(14,0,-2),44,None)]
    for key,eye,tgt,lens,scale in views:
        if eye is None: base.camera(cam)
        else: forge.point_camera(cam,eye,tgt,lens,scale)
        objs[1].matrix_world=spin(27 if key=='detail' else 0.)
        sc.render.filepath=str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
    forge.point_camera(cam,views[0][1],views[0][2],54,None)
    objs[1].matrix_world=spin(0)
    sc.frame_start,sc.frame_end=1,96
    sc.render.fps=24
    pivot=bpy.data.objects.new('VORTEX | indexing axle',None)
    sc.collection.objects.link(pivot)
    pivot.location=(0,0,AXIS)
    objs[1].parent=pivot
    objs[1].location=(0,0,-AXIS)
    for frameidx,angle in ((1,0),(16,0),(27,60),(48,60),(59,120),(78,120),(89,180),(96,180)):
        sc.frame_set(frameidx)
        pivot.rotation_euler.x=radians(angle)
        pivot.keyframe_insert(data_path='rotation_euler',index=0)
    sc.frame_set(1)
    bpy.ops.file.pack_all()
    bpy.ops.object.select_all(action='DESELECT')
    for screen in bpy.data.screens:
        for ar in screen.areas:
            if ar.type=='VIEW_3D':
                ar.spaces.active.region_3d.view_perspective='CAMERA'
                ar.spaces.active.clip_end=1000
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/('RotaryStudy.blend' if STUDY else 'Rotary.blend')),compress=True)

def measure(objs,exported=False):
    report,pieces = {},[]
    for obj in objs:
        mesh = obj.data
        mesh.calc_loop_triangles()
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bad = [e for e in bm.edges if not (e.is_manifold and e.is_contiguous)]
        assert not bad,(obj.name,len(bad),bad[0].verts[0].co)
        bm.free()
        pts = [obj.matrix_world @ v.co for v in mesh.vertices]
        faces = [tuple(t.vertices) for t in mesh.loop_triangles]
        shortest = min((pts[tri[i]]-pts[tri[i-1]]).length for tri in faces for i in range(3))
        min_area = min(t.area for t in mesh.loop_triangles)
        mats = [m.name.partition('.')[0] for m in mesh.materials]
        report[obj.name] = dict(triangles=len(faces),bounds=studio.bounds(pts),slots=mats,
                                min_edge_cm=shortest,min_area_cm2=min_area)
        print(obj.name,report[obj.name],flush=True)
        assert shortest>.001,(obj.name,'short edge',shortest)
        assert min_area>.000055,(obj.name,'small face',min_area,min(mesh.loop_triangles,key=lambda t:t.area).center)
        assert all(t.normal.length>.98 for t in mesh.loop_triangles)
        if exported:
            assert len(faces)==len(mesh.polygons) and len(mesh.uv_layers)==1
            assert all(-.001<=u<=1.001 for l in mesh.uv_layers.active.data for u in l.uv)
            assert mats==['Chassis_'+NAME]+(['Ion'] if obj==objs[0] else []),mats
        pieces.append((pts,faces))
    body,collar = pieces
    fixed = BVHTree.FromPolygons(*body,all_triangles=True)
    base.connected(collar[1],collar[0],BVHTree.FromPolygons(*collar,all_triangles=True))
    grips = {}
    for key in ('grip_r','grip_l'):
        p = Vector(SOCKETS[key])
        grips[key] = []
        for side in (-1,1):
            direction = Vector((0,side,0))
            hit = fixed.ray_cast(p-direction*7,direction,10)[0]
            assert hit is not None and 1.62<(hit-p).length<2.5,(key,hit)
            grips[key].append(list(hit))
    lip = [v for v in body[0] if v.x>41.759]
    tip = Vector(SOCKETS['muzzle'])
    assert lip and max(v.x for v in body[0])<41.761
    assert ((sum(lip,Vector())/len(lip))-tip).length < .01
    samples = 7 if STUDY else 61
    for i in range(samples):
        rot=spin(i*60/(samples-1))
        ring=BVHTree.FromPolygons([rot@v for v in collar[0]],collar[1],all_triangles=True)
        hits=fixed.overlap(ring)
        if hits:
            u,v=hits[0]
            print("contacts",[(tuple(round(z,2) for z in body[0][body[1][u][0]])) for u,v in hits[::4]])
            raise ValueError(('body contact',i,len(hits),body[0][body[1][u][0]],rot@collar[0][collar[1][v][0]]))
    return dict(meshes=report,contacts=grips,samples=samples,axis=AXIS,lip=studio.bounds(lip))

RESOLUTION = 4096

def atlas_gap(objs):
    # Overlap detection alone misses the second object's padding overwriting
    # a correctly packed first object. Measure both directions in texels.
    charts = []
    for obj in objs:
        mesh = obj.data
        mesh.calc_loop_triangles()
        pts = [Vector((loop.uv.x*RESOLUTION,loop.uv.y*RESOLUTION,0)) for loop in mesh.uv_layers.active.data]
        tree = BVHTree.FromPolygons(pts,[list(t.loops) for t in mesh.loop_triangles],all_triangles=True)
        charts.append((pts,tree))
    gap = min(charts[1-i][1].find_nearest(v)[-1] for i in range(2) for v in charts[i][0])
    assert gap>11., ('Insufficient UV padding', gap)
    return gap

def bake(objs):
    # The shared helper writes to a byte-backed Blender image. Its pixels
    # setter stores raw byte values, but Cycles provides scene-linear data.
    # Encode color passes once. ORM and DirectX normals stay untouched.
    write = forge.save_image_array
    bake_pass = forge.bake_pass_to_array
    print('Body to rotor UV spacing', atlas_gap(objs), flush=True)
    def padded_pass(*args, **kwargs):
        kwargs['margin'] = 5
        return bake_pass(*args, **kwargs)
    def write_color(rgb, path, colorspace='sRGB'):
        if colorspace=='sRGB':
            rgb = np.clip(rgb, 0., 1.)
            rgb = np.where(rgb<=.0031308, 12.92*rgb, 1.055*rgb**(1/2.4)-.055)
        write(rgb, path, colorspace)
    forge.save_image_array = write_color
    forge.bake_pass_to_array = padded_pass
    try:
        return forge.bake_weapon_pbr(NAME,objs,ROOT/'textures',res=RESOLUTION,samples=12)
    finally:
        forge.save_image_array = write
        forge.bake_pass_to_array = bake_pass

def audit():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    objs = []
    for suffix in SUFFIXES:
        name = 'SM_'+NAME+suffix
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=str(ROOT/'fbx'/(name+'.fbx')),use_custom_normals=True)
        added = set(bpy.data.objects)-before
        assert len(added)==1
        obj = added.pop()
        assert obj.name==name and obj.type=='MESH'
        objs.append(obj)
    report = measure(objs,exported=True)
    report['atlas_gaps_px'] = atlas_gap(objs)
    (ROOT/'roundtrip.json').write_text(json.dumps(report,indent=2))
    return report


def main():
    folder = ROOT/('study' if STUDY else 'review')
    if '--audit' in sys.argv:
        audit()
        return
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'VortexBaked.blend'))
        forge.configure_cycles(bpy.context.scene,samples=8,use_gpu=True)
        render([bpy.data.objects['SM_'+NAME+suffix] for suffix in SUFFIXES],folder)
        return
    for d in (folder,ROOT/'fbx',ROOT/'textures'):
        d.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = .01
    bpy.context.preferences.filepaths.save_version = 0
    forge.configure_cycles(sc,samples=8,use_gpu=True)
    objs = make_meshes()
    source = measure(objs)
    if STUDY:
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VortexStudy.blend'),compress=True)
        render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.0013)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VortexSource.blend'),compress=True)
    tex = bake(objs)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,2.9)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'VortexBaked.blend'),compress=True)
    result = audit()
    rig = dict(id=NAME,**SOCKETS,ion=ION)
    for key in ('triangles','bounds'):
        rig[key] = {name:entry[key] for name,entry in result['meshes'].items()}
        for name,value in rig[key].items():
            original = source['meshes'][name][key]
            if key=='triangles':
                assert original==value,name
            else:
                np.testing.assert_allclose(original,value,rtol=0,atol=.0001)
    for lower,upper in rig['bounds'].values():
        lower[1],upper[1] = -upper[1],-lower[1]
    (ROOT/'rig.json').write_text(json.dumps(rig,indent=2,allow_nan=False))
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/'VortexBaked.blend'))
    forge.configure_cycles(bpy.context.scene,samples=8,use_gpu=True)
    render([bpy.data.objects['SM_'+NAME+suffix] for suffix in SUFFIXES],folder)
    print('Vortex rotary complete',flush=True)


if __name__=='__main__':
    main()
