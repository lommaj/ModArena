"""Build Lance A2 with Blender in background mode. Set MA_ATELIER outside Content.
Use -- --study for unbaked review only. All geometry is in Unreal units.
"""
import sys
from math import cos, sin, tau, radians
import os
import json
from pathlib import Path

import bpy
import bmesh
from mathutils import Vector
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import HeroWeapons157 as forge

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'LanceSleeve'
STUDY = '--study' in sys.argv
GLOW = '65e7ff'


def palette():
    defs = forge.MAT_DEFS
    defs['OpticGlass']=((.04,.07,.09),.54,.08,.18,(.16,.2,.22),2,(1,1,1),(0,.03,.05),.21,.004,'glass')
    defs.update({
        'Graphite': ((.23,.25,.27),.72,.31,.56,(.58,.61,.64),2.8,(1,6,1),(0,0,0),0,.08,'paint'),
        'Undersuit': ((.12,.135,.155),.03,.56,.8,(.19,.22,.24),5,(1,3,3),(0,0,0),0,.24,'knurl'),
        'Cool': ((.4,.66,.95),.1,.2,.3,(.7,.9,1),1,(1,1,1),(.12,.45,1),3,0,'ion'),
        'Ceramic': ((.19,.19,.2),.54,.28,.48,(.32,.34,.37),4,(2,3,1),(0,0,0),0,.06,'cast'),
        'HotCopper': ((.91,.5,.2),.68,.23,.33,(1,.73,.36),1,(1,1,1),(1,.34,.08),1.44,.015,'metal'),
    })
    return forge.build_procedural_materials(GLOW, 3)


def shroud(b, a):
    # A 1.4-unit pullback stays clear of both the fixed collar and the return.
    b.cyl(32,0,0,28,.54,mat='Cool',n=20)
    for sign in (1,-1):
        # Fixed half-round runners inside the reciprocating armor.
        b.arc_band(25.7,0,0,15.4,3.34,4.1,24+(180 if sign<0 else 0),156+(180 if sign<0 else 0),'Graphite',18,.055)
        b.box(31,0,sign*3.34,25,2.32,1.07,'Ceramic',.17)
        for y in (-2.75,2.75):
            b.box(31.4,y,1.31*sign,26.2,1.07,.65,'Gunmetal',.12)
            b.box(31.6,y*1.23,1.11*sign,26,.24,.48,'Cool',.04)
        start = 14 if sign == 1 else 194
        a.arc_band(33.5,0,0,25,4.17,5.15,start,start+152,'Ceramic',22,.105)
        for i in range(8):
            x = 22.58+3.076*i
            a.arc_band(x,0,0,2.05,5.04,6.1,start,start+152,'DarkSteel',22,.105)
        for edge in (start,start+147):
            a.arc_band(33.5,0,0,24.8,5.1,5.46,edge,edge+5,'Gunmetal',2,.045)
        a.arc_band(45.68,0,0,.6,3.9,5.52,start,start+152,'Gunmetal',22,.075)
        for y in (-1,1):
            a.box(33.5,4.25*y,sign*1.16,24.95,1.21,.39,'Gunmetal',.075)
            a.box(33.5,4.61*y,sign*1.09,24.84,.73,.24,'Cool',.05)
    # The lower return runs continuously back into the underside of the casing.
    b.cyl(20,0,-7.96,40,1.06,mat='Graphite')
    for x,w,r in [(39.6,1.5,1.16),(37,.5,1.21),(33,1.2,1.31),(19,.54,1.29),
                  (17,2.9,1.31),(13,.65,1.28),(5,1.5,1.26),(.45,.92,1.22)]:
        b.cyl(x,0,-7.96,w,r,mat='DarkSteel',n=20)
    b.cyl(40.52,0,-7.96,.36,.8,mat='Ceramic')
    b.cyl(25.9,0,-7.96,12,1.14,mat='Gunmetal')
    b.prism_xz([(-3,-6),(-2,-7.8),(.5,-8.88),(3,-8.88),(3,-6)],-1,1,'Graphite',.18)


def collar(b):
    b.cyl(16.5,0,0,4.8,6.9,mat='Ceramic',n=48)
    for x in (14.34,18.66):
        b.cyl(x,0,0,.68,7.89,mat='DarkSteel',n=48,bevel=.12)
    # Wound copper with a recessed luminous center on each loop.
    for i in range(36):
        ang = tau*i/36
        for r,w,depth,m in ((7.02,1.17,1.18,'Copper'),(7.62,.335,.115,'HotCopper')):
            b.box(16.5,r*cos(ang),r*sin(ang),3.32 if m=='Copper' else 2.57,
                  depth,w,m,.38 if m=='Copper' else .045,2,(ang,0,0))


def fastener(b,x,y,z):
    side = 1 if y>0 else -1
    b.cyl(x,y,z,.095,.274,mat='Ceramic',axis='Y',n=12,bevel=.02)
    b.cyl(x,y+side*.047,z,.095,.177,.08,mat='Gunmetal',axis='Y',n=6,bevel=.015)


def displays(b,s):
    for x,z,width,height,count in ((7.85,.8,8.12,4.2,10),(-16,0,2.85,4.77,6)):
        rear=x<0
        y=7.93 if rear else 7.64
        b.box(x,s*(y-.5),z,width,1.58,height,'DarkSteel',.28)
        b.box(x,s*(y+.28),z,width-.63,.21,height-.62,'Graphite',.086)
        b.box(x,s*(y+.41),z,width-1.18,.16,height-1.18,'OpticGlass',.065)
        for j in range(count):
            d=j-(count-1)*.5
            b.box(x+(0 if rear else d*.565),s*(y+.517),z+(d*.488 if rear else 0),
                  1.04 if rear else .34,.07,.29 if rear else 1.24,'Ion',.022,1)
        if not rear:
            for u in (-1,1):
                for v in (-1,1):
                    fastener(b,x+u*3.54,s*(y+.395),z+v*1.62)
    for x in (-17.45,-14.55):
        for z in (-3.03,3.03):
            fastener(b,x,s*7.49,z)
    for x,z in ((1.6,3.32),(1.6,-3.32),(12.7,-2.55),(12.7,3.38)):
        b.box(x,s*6.44,z,1.7,.51,.8,'Ceramic',.23,2,(0,.16,0))
        fastener(b,x,s*6.72,z)

def receiver(b):
    # True open sleeve for the pickup. Arm is a separate owner-only mesh.
    for x,length,r,inside,mat in (
        (5.2,17.8,7.04,5.97,'Graphite'),(6.7,13.7,7.24,6.93,'DarkSteel'),
        (7.5,11,7.35,7.2,'Graphite'),(13.55,.65,7.52,6.7,'Gunmetal'),
        (-.96,1.1,7.39,6.6,'Gunmetal'),(-2.45,.93,7.23,6.7,'Ceramic'),
        (-3.8,.84,6.98,5.94,'Gunmetal'),(-4.52,1.05,6.61,5.87,'BlackRubber'),
        (-16,7.18,6.94,6.04,'BlackRubber'),(-16,6.19,7.34,6.82,'Graphite'),
        (-13.1,.7,7.44,6.88,'Gunmetal'),(-18.87,.66,7.46,6.89,'Gunmetal')):
        b.cyl(x,0,0,length,r,inside,mat,n=48,bevel=min(.076,(r-inside)*.34))
    for ang in (20,200):
        b.arc_band(-16,0,0,4.9,7.29,7.91,ang,ang+140,'Gunmetal',22,.13)
    for s in (-1,1):
        displays(b,s)
        for z in (-3.1,3.1):
            b.box(-16,6.99*s,z,4.1,1.0,1.43,'DarkSteel',.19)
        b.box(-2.53,s*7.17,0,1.9,.34,1.74,'DarkSteel',.098)
        b.box(-2.53,s*7.36,0,1.1,.15,1.07,'Ceramic',.065)
    for angle in (39, 125, 216, 307):
        b.arc_band(6.4,0,0,11.8,7.26,7.48,angle,angle+17,'DarkSteel',5,.04)
        b.arc_band(7.1,0,0,8.65,7.42,7.57,angle+5,angle+12,'Ceramic',4,.04)
    for s in (-1,1):
        for j in range(5):
            b.box(6+j*.67,6.58*s,-3.42,.34,.19,1.12,'Ceramic',.055,1,(.46*s,.26,0))
        for j in range(3):
            b.box(2+j*.38,7.34*s,1.35,.16,.11,.48,'Brass',.02,1,(0,.4,0))
    # Finger grip and thumb pad inside, visible only through the open rear.
    b.cyl(3,0,0,12.7,1.37,mat='BlackRubber',axis='Z',n=24)
    for j in range(-4,5):
        b.cyl(3,0,j, .26,1.45,mat='Ceramic',n=16,axis='Z')
    b.box(3,0,4.91,3.3,3.48,1.65,'Graphite',.28)
    b.box(1.33,0,4.91,.13,2.1,.36,'Cool',.045)
    # Over-center bridge keeps the empty rear cuff attached in world space.
    b.prism_xz([(-16,7.1),(-9,7.1),(-2,9.6),(13.7,9.6),(14.7,7.55),
                (18.2,7.55),(16.8,10.84),(-2.6,10.84),(-9.5,8.38),(-16,8.38)],
               -1.77,1.77,'DarkSteel',.18)
    b.prism_xz([(-16,-7),(-3,-7),(0,-6.2),(0,-7.6),(-3,-8),(-16,-8)],
               -1.1,1.1,'Graphite',.145)
    for s in (-1,1):
        b.cyl(7.32,1.04*s,8.19,11.9,.83,mat='Ceramic',n=18)
        b.cyl(8.66,1.04*s,8.19,7.6,.94,mat='Gunmetal',n=18)
        b.cyl(.46,1.04*s,8.19,3.54,.46,mat='RawSteel',n=16)
        b.pipe([(-1,1.04*s,8.19),(-2,1.04*s,8.19),(-3,1.04*s,7.6),(-3.5,1.04*s,6.31)],.46,'Ceramic')
        for x,z in ((-10.84,7.7),(1.34,10.2),(14.41,10.1)):
            fastener(b,x,s*1.78,z)
    b.box(6,0,10.89,10.7,1.42,.22,'Ceramic',.08)
    b.box(-11.7,0,8.47,3.45,2.25,.4,'Graphite',.12)
    for j in range(3):
        b.box(-12.4+j*.7,0,8.7,.34,1,.1,'Copper',.035)


def garment(arm):
    def ring(x,r):
        t=min(1,max(0,(-x-20)/22))
        for j in range(36):
            a=tau*j/36
            radius=r+.088*sin(a*5+x*.36)+.1*sin(2.5*x+2*sin(a*2))+.05*cos(3*a+x)+.04*cos(11*a+x*.13)
            radius += (.54*sin(1.21*x+1.57*sin(a*2+x*.25))+.23*sin(2.55*x+2*a))*min(1,t*4)*(1-t*t)
            yield 3*t*t+radius*cos(a),-16*t*t+radius*sin(a)
    arm.loft_x([(x,list(ring(x,5.62+.25*min(1,max(0,(-x-21)/18)))))
                for x in range(-42,0)],'Undersuit',0)
    for angle in (.62,.86,2.34,2.52):
        seam=[]
        for x in range(-42,-20):
            y,z=list(ring(x,5.72+.25*min(1,(-x-21)/18)))[round(36*angle/tau)]
            seam.append((x,y,z))
        arm.pipe(seam,.105,'BlackRubber',n=8)
    for x in (-21.15,-20.6,-8,-7.5):
        arm.cyl(x,0,-.05,.36,5.89,5.31,'BlackRubber',n=36,bevel=.055)
    arm.box(1.06,-1.49,0,5.08,3.96,8.2,'Undersuit',1.06,3)
    for i in range(4):
        z=-2.95+i*1.91
        arm.box(4.93,-.27,z,1.77,4.22,1.85,'BlackRubber',.66,3)
        arm.box(3.85,1.81,z,2.96,1.65,1.79,'Undersuit',.63,2)
    arm.box(1.35,1.65,2.39,3.84,2.06,2.46,'BlackRubber',.76,3,(0,.24,0))


def render(objs, folder):
    sc=bpy.context.scene
    sc.world=bpy.data.worlds.new('Studio')
    sc.world.color=(.16,.19,.24)
    sc.cycles.use_denoising=True
    for xyz,size,energy,color in [
            ((11,48,58),49,94000,(1,.95,.85)),
            ((26,-38,40),31,118000,(.7,.84,1)),
            ((-54,8,19),27,42000,(.91,.96,1)),
            ((9,30,-43),32,17000,(1,.59,.35))]:
        bpy.ops.object.light_add(type='AREA',location=xyz)
        o=bpy.context.object
        o.data.size=size
        o.data.energy=energy
        o.data.color=color
        o.rotation_euler=(Vector((10,0,0))-o.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam=sc.camera=bpy.context.object
    cam.data.clip_start=.1
    sc.render.resolution_x,sc.render.resolution_y=1280,720
    sc.render.resolution_percentage=100
    sc.cycles.samples=6 if STUDY else 16
    for light in bpy.data.lights:
        light.energy*=.59
    for key,eye,target,lens in [('pickup',(-51,79,25),(10,0,0),48),
                                ('rear',(-86,4,1),(0,0,0),70),
                                ('side',(12,109,5),(12,0,0),52),
                                ('equipped',(-59,34,16),(13,0,0),48),
                                ('play',(-91,58,26),(14,12,15),31)]:
        objs[2].hide_render=key in ('pickup','side','rear')
        forge.point_camera(cam,eye,target,lens)
        sc.render.filepath=str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)


def check(paths,counts):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length=.01
    report={}
    for path,tri in zip(paths,counts):
        bpy.ops.import_scene.fbx(filepath=str(path),use_custom_normals=True)
        obj=bpy.context.selected_objects[0]
        me=obj.data
        assert me.uv_layers.active and len(me.polygons)==tri
        bm=bmesh.new()
        bm.from_mesh(me)
        defect=sum(not e.is_manifold for e in bm.edges)
        bm.free()
        pts=[obj.matrix_world @ v.co for v in me.vertices]
        bounds=[[round(f(v[i] for v in pts),3) for i in range(3)] for f in (min,max)]
        slots=[m.name for m in me.materials]
        report[path.stem]=dict(triangles=tri,bounds=bounds,open_edges=defect,slots=slots)
        print(path.stem,report[path.stem],flush=True)
        assert not defect and all(p.normal.length>.98 and p.area>0 for p in me.polygons)
        assert all(-.001<=u<=1.001 for l in me.uv_layers.active.data for u in l.uv)
    body,act,arm=report.values()
    assert abs(body['bounds'][1][0]-46)<.05
    assert act['bounds'][0][0]-1.4>=19.59 and act['bounds'][0][2]>=-6.101
    assert arm['bounds'][0][0] <= -41.99
    (ROOT/'roundtrip.json').write_text(json.dumps(report,indent=2))


def main():
    folder=ROOT/('study' if STUDY else 'review')
    for d in (folder,ROOT/'fbx',ROOT/'textures'):
        d.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc=bpy.context.scene
    sc.unit_settings.system='METRIC'
    sc.unit_settings.scale_length=.01
    bpy.context.preferences.filepaths.save_version=0
    forge.configure_cycles(sc,samples=8,use_gpu=True)
    mats=palette()
    body,action,arm=[forge.GeoBuilder() for _ in range(3)]
    receiver(body)
    collar(body)
    shroud(body,action)
    garment(arm)
    objs=[g.to_object('SM_'+NAME+suffix,mats)
          for g,suffix in zip((body,action,arm),('','_Action','_Arm'))]
    counts=[sum(len(p.vertices)-2 for p in o.data.polygons) for o in objs]
    print('TRIANGLES',counts,flush=True)
    for obj in objs:
        bm=bmesh.new()
        bm.from_mesh(obj.data)
        assert all(e.is_manifold for e in bm.edges), obj.name
        bm.free()
    from mathutils.bvhtree import BVHTree
    def tree(obj, dx):
        me = obj.data
        me.calc_loop_triangles()
        return BVHTree.FromPolygons([v.co + Vector((dx,0,0)) for v in me.vertices],
                                    [tuple(p.vertices) for p in me.loop_triangles], all_triangles=True)
    fixed = tree(objs[0],0)
    for step in range(15):
        contacts=fixed.overlap(tree(objs[1],-.1*step))
        assert not contacts, (step,len(contacts))
    if STUDY:
        render(objs,folder)
        return
    forge.unwrap_combined_uv0(objs)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'LanceSource.blend'),compress=True)
    tex=forge.bake_weapon_pbr(NAME,objs,ROOT/'textures',res=2048,samples=12)
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target=ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key]=str(target)
    print('Textures',tex,flush=True)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    paths=[ROOT/'fbx'/(o.name+'.fbx') for o in objs]
    for obj,path in zip(objs,paths):
        forge.export_fbx([obj],path)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'LanceBaked.blend'),compress=True)
    render(objs,folder)
    check(paths,counts)


if __name__=='__main__':
    main()
