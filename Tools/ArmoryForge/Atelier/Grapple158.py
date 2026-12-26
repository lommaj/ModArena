"""Grapple r01 offhand traversal equipment. Run in background Blender with MA_ATELIER set.
--study previews the source. --audit validates a fresh FBX read.
"""
import json
import os
from math import radians, sin, cos, tau
from pathlib import Path
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import HeroWeapons157 as forge
import Glacier158 as studio
from Vortex158 import connected

ROOT = Path(os.environ['MA_ATELIER']).resolve()
NAME = 'Grapple158'
STUDY = '--study' in sys.argv
ION=(.081,.85,.64)
GLOW='50edcf'
SUFFIXES=('','_Shoe','_Cable')
PIVOT=Vector((-1.,0.,5.2))
SOCKET=Vector((4.1,0.,0.))


def palette():
    forge.MAT_DEFS.update({
        'Petrol': ((.094,.301,.358),.538,.223,.467,(.432,.637,.721),3.37,(4,5,5),(0,0,0),0,.121,'cast'),
        'Facet': ((.227,.244,.26),.56,.305,.432,(.63,.64,.65),4.4,(3,2,7),(0,0,0),0,.061,'metal'),
        'Collar': ((.689,.707,.748),.72,.252,.362,(.79,.834,.848),4.93,(1,6,3),(0,0,0),0,.047,'cast'),
        'Chalk': ((.957,.887,.764),.219,.336,.394,(.975,.954,.824),3.94,(1,2,2),(0,0,0),0,.034,'paint'),
        'Bronze': ((.77,.583,.349),.715,.297,.42,(.958,.722,.26),4.1,(2,1,2),(0,0,0),0,.048,'paint'),
        'Satin': ((.52,.506,.496),.75,.22,.39,(.84,.83,.8),3.79,(1,3,2),(0,0,0),0,.053,'metal'),
        'Char': ((.244,.257,.267),.46,.256,.432,(.46,.48,.496),3.54,(1,7,3),(0,0,0),0,.071,'cast'),
        'Coal': ((.16,.172,.19),.32,.32,.453,(.32,.33,.35),5.,(1,3,2),(0,0,0),0,.054,'cast'),
        'Copper': ((.823,.589,.311),.693,.209,.366,(.674,.413,.339),3.9,(3,2,7),(0,0,0),0,.07,'metal'),
        'Black': ((.071,.076,.084),.092,.442,.56,(.136,.134,.125),5.,(1,2,4),(0,0,0),0,.056,'grip'),
    })
    mats=forge.build_procedural_materials(GLOW,3)
    for name in ('Copper','Char','Coal','Satin','Chalk','Collar'):
        studio.scuff(mats[name],(.383,.379,.354))
        for node in mats[name].node_tree.nodes:
            if node.type=='TEX_VORONOI' and node.feature=='DISTANCE_TO_EDGE':
                node.inputs['Scale'].default_value=1.62
    return mats




def hub(b):
    # The flat rear contact plate sits exactly four cm behind GrappleAnchor.
    def disc(x,h,r,ri,mat,bevel,**options):
        b.cyl(x,0,0,h,r,ri,mat,n=32,bevel=bevel,**options)
    disc(-.571,5.646,4.327,0,'Coal',.373,segs=2)
    disc(-3.34,1.14,4.21,0,'Black',.164)
    disc(-3.833,.328,3.937,3.554,'Facet',.063)
    disc(-3.78,.44,1.221,0,'Char',.073)
    disc(-2.52,.375,4.415,3.86,'Char',.092)
    disc(.084,3.951,4.407,3.92,'Facet',.203,segs=2)
    disc(1.968,.726,4.253,3.675,'Char',.148)
    disc(2.199,.479,3.866,0.,'Coal',.136)
    disc(2.372,.449,3.653,0.,'Char',.144)
    disc(2.644,.421,1.89,0.,'Black',.132)
    disc(2.873,.444,1.708,0.,'Facet',.112)
    disc(3.229,.617,1.494,0.,'Coal',.123,r_outer2=1.268)
    disc(3.596,.431,1.228,0.,'Black',.11,r_outer2=1.009)
    # Convex fairlead lets the cable end disappear inside, even at oblique angles.
    bm=bmesh.new()
    bmesh.ops.create_uvsphere(bm,u_segments=20,v_segments=10,radius=.934)
    bmesh.ops.translate(bm,verts=bm.verts[:],vec=SOCKET)
    b.add_bm(bm,'Char')
    # The views share the same three mint bars on the flat plate and side.
    for z in (1.97,2.383,2.796):
        b.box(-3.918,0,z,.164,1.476,.203,'Ion',.056,2)
    for sector in range(3):
        start=len(b.v)
        for s in (-1,1):
            b.box(-1.,1.077*s,4.494,1.155,.489,1.793,'Copper',.149,2)
            b.cyl(-1.,1.082*s,5.2,.504,.648,0,'Copper',axis='Y',n=20,bevel=.104)
            b.cyl(-1.,1.324*s,5.2,.246,.429,0,'Char',axis='Y',n=16,bevel=.064)
            b.cyl(-1.,1.431*s,5.2,.177,.276,0,'Bronze',axis='Y',n=12,bevel=.065)
        b.cyl(-1.,0,5.2,2.467,.255,0,'Char',axis='Y',n=16,bevel=.049)
        rotate=Matrix.Rotation(sector*tau/3,3,'X')
        b.v[start:]=[rotate@Vector(p) for p in b.v[start:]]
    for i in (-1,0,1):
        a=-.182+i*.112
        b.box(-.003,-4.382*cos(a),-4.382*sin(a),1.235,.158,.215,
              'Ion',.045,1,(a,0,0))


def shoe(b):
    # Authored at the pin, in the fully splayed pose. No hidden parent transform.
    b.cyl(0,0,0,1.486,.548,.345,'Copper',axis='Y',n=24,bevel=.077,segs=2)
    neck=[(-.5,.272),(-.928,1.254),(-.296,1.538),(.247,.408)]
    b.prism_xz(neck,-.71,.71,'Copper',.064,2)
    # The top edge of the back bevel touches local X=-3 at full extension.
    block=[(-1.568,.808),(-3.,3.527),(-3.,4.066),(-1.715,4.066),
           (-.904,3.502),(.195,1.23)]
    b.prism_xz(block,-2.188,2.188,'Chalk',.221,3)
    # Narrow at the hinge, with relief for the two fixed copper ears.
    for i,(x,y,z) in enumerate(b.v):
        if abs(y)>1.6:
            b.v[i]=(x,y*(.704+.296*min(1.,(z-.81)/2.87)),z)


def tether(b):
    # Continuous steel tube with twisted strand ridges and one helix of
    # tracer faces. Closed end caps permit end-to-end length changes in play.
    n,steps=16,96
    for i in range(steps+1):
        for j in range(n):
            a=(i+j)*tau/n
            r=(.58,.567,.506,.557)[j%4]
            b.v.append((-50.+100.*i/steps,r*cos(a),r*sin(a)))
    for i in range(steps):
        for j in range(n):
            a,b0=i*n+j,i*n+(j+1)%n
            b.f.extend(((a,b0,a+n),(b0,b0+n,a+n)))
            b.m.extend(['Ion' if j==0 else ('Char','Facet','Black','Satin')[j%4]]*2)
    for i in (0,steps):
        center=len(b.v)
        b.v.append((50. if i else -50.,0,0))
        for j in range(n):
            a,c=i*n+j,i*n+(j+1)%n
            b.f.append((a,c,center) if i else (c,a,center))
            b.m.append('Coal')


def make_meshes():
    mats=palette()
    objs=[]
    for create,suffix in zip((hub,shoe,tether),SUFFIXES):
        b=forge.GeoBuilder()
        create(b)
        objs.append(b.to_object('SM_'+NAME+suffix,mats))
    return objs


def hinge(i,angle):
    return (Matrix.Rotation(i*tau/3,4,'X') @ Matrix.Translation(PIVOT)
            @ Matrix.Rotation(radians(angle),4,'Y'))


def render(objs,folder):
    sc = bpy.context.scene
    sc.world = bpy.data.worlds.new('Grapple studio')
    sc.world.color = (.044,.068,.115)
    sc.cycles.use_denoising = True
    sc.cycles.samples = 6 if STUDY else 18
    for eye,size,power,rgb in [
            ((35,-36,47),37,5100,(1.,.9,.81)), ((27,35,21),30,5200,(.64,.82,1.)),
            ((-35,-16,14),23,7200,(.96,.98,1.)), ((13,18,-48),27,13000,(.82,.93,1.)),
            ((76,-12,9),21,18000,(.98,.83,.64))]:
        bpy.ops.object.light_add(type='AREA',location=eye)
        light = bpy.context.object
        light.data.energy = power
        light.data.size = size
        light.data.color = rgb
        light.rotation_euler = (Vector((25,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam = sc.camera = bpy.context.object
    cam.data.clip_start = .1
    sc.render.resolution_percentage = 100
    sc.render.resolution_x,sc.render.resolution_y = 1280,720
    emission = next(n for n in bpy.data.materials['Ion'].node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    level = emission.inputs['Emission Strength']


    hub_obj,main,cable=objs
    shoes=[main]
    for i in (1,2):
        inst=main.copy()
        sc.collection.objects.link(inst)
        shoes.append(inst)
    direction=Vector((.423,-.811,-.394)).normalized()
    basis=Vector((1,0,0)).rotation_difference(direction)
    cable.matrix_world=Matrix.Translation(SOCKET+direction*50) @ basis.to_matrix().to_4x4()
    bpy.ops.mesh.primitive_cube_add(size=1,location=(-9,0,0))
    wall=bpy.context.object
    wall.dimensions=(10,1100,1100)
    mat=bpy.data.materials.new('Studio')
    mat.diffuse_color=(.196,.226,.24,1.)
    wall.data.materials.append(mat)
    for key,eye,size in [
            ('pickup',(92,-53,20),38.), ('side',(0,-100,.1),38.),
            ('front',(100,0,0),38.), ('rear',(-100,0,0),38.),
            ('closed',(68,-72,17),32.), ('half',(68,-72,17),34.),
            ('latched',(68,-72,17),38.), ('play',(77,-45,10),91.),
            ('distant',(77,-45,10),615.), ('cable',(83,-45,18),31.)]:
        if STUDY and key not in ('pickup','closed','latched','cable'):
            continue
        angle={'closed':98.,'half':49.}.get(key,0.)
        for i,obj in enumerate(shoes):
            obj.matrix_world=hinge(i,angle)
        wall.hide_render=key not in ('latched','play','distant')
        cable.hide_render=key in ('side','rear','closed','half','pickup')
        level.default_value = .26 if angle>50 else 1.1
        target=(SOCKET+direction*13.) if key=='cable' else (0.,0.,1.)
        forge.point_camera(cam,eye,target,0,size)
        sc.render.filepath = str(folder/(key+'.png'))
        bpy.ops.render.render(write_still=True)
    level.default_value = 3


def sweep(pieces):
    (hv,ht),(sv,st),(cv,ct)=pieces
    for vs,ts in pieces:
        connected(ts,vs,BVHTree.FromPolygons(vs,ts,all_triangles=True))
    hub_tree=BVHTree.FromPolygons(hv,ht,all_triangles=True)
    assert abs(min(p.x for p in hv)+4.)<.001
    assert max(v.x for v in hv)>4.99
    for j in range(197):
        others=[]
        for i in range(3):
            xf=hinge(i,j*.5)
            pts=[xf@p for p in sv]
            tree=BVHTree.FromPolygons(pts,st,all_triangles=True)
            clearance=min(v.x for v in pts)+4.
            assert clearance>-.0001 and (j or clearance<.001), (i,j,clearance)
            # Even a cable tangent to the wall stays inside the half-space
            # x >= socket center - strand radius. No shoe may enter it.
            assert max(v.x for v in pts)<SOCKET.x-.58
            hit=hub_tree.overlap(tree)
            assert not hit, (i,j,len(hit),[list(pts[k]) for k in st[hit[0][1]]])
            assert all(not tree.overlap(other) for other in others)
            others.append(tree)
    np.testing.assert_allclose(studio.bounds(cv),[[-50.,-.58,-.58],[50.,.58,.58]],atol=.0001)
    assert max(v.yz.length for v in cv)<.581
    print('197 hinge positions x 3 shoes against hub, neighbors and wall passed',flush=True)



def measure(objs,exported=False):
    report = {}
    pieces = []
    for obj in objs:
        mesh = obj.data
        mesh.calc_loop_triangles()
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bad = [e for e in bm.edges if not (e.is_manifold and e.is_contiguous)]
        assert not bad, (obj.name,len(bad),bad[0].verts[0].co)
        bm.free()
        pts = [obj.matrix_world @ v.co for v in mesh.vertices]
        faces = [tuple(t.vertices) for t in mesh.loop_triangles]
        shortest = min((pts[tri[i]]-pts[tri[i-1]]).length for tri in faces for i in range(3))
        for tri in mesh.loop_triangles:
            if tri.area<=.0001 or min((pts[tri.vertices[i]]-pts[tri.vertices[i-1]]).length for i in range(3))<=.001:
                print('small',mesh.materials[tri.material_index].name,tri.area,tri.center,flush=True)
        assert shortest>.001, (obj.name,'short edge',shortest)
        min_area = min(t.area for t in mesh.loop_triangles)
        assert min_area>.000055, (obj.name,'near-zero face normal',min_area)
        assert all(t.normal.length>.98 for t in mesh.loop_triangles)
        mats = [m.name.partition('.')[0] for m in mesh.materials]
        if exported:
            assert len(faces)==len(mesh.polygons) and mesh.uv_layers.active
            assert all(abs((mesh.uv_layers[0].data[t.loops[1]].uv-mesh.uv_layers[0].data[t.loops[0]].uv).cross(
                mesh.uv_layers[0].data[t.loops[2]].uv-mesh.uv_layers[0].data[t.loops[0]].uv))>1e-12
                       for t in mesh.loop_triangles)
            assert all(-.001<=u<=1.001 for l in mesh.uv_layers.active.data for u in l.uv)
            expected = ['Chassis_'+NAME]+(['Ion'] if obj!=objs[1] else [])
            assert sorted(mats)==expected, mats
        report[obj.name] = dict(triangles=len(faces),bounds=studio.bounds(pts),slots=mats,
                                min_edge_cm=shortest,min_area_cm2=min_area)
        print(obj.name,report[obj.name],flush=True)
        pieces.append((pts,faces))

    sweep(pieces)
    for obj in (objs[0],objs[2]):
        me=obj.data
        mask=[p for p in me.polygons if me.materials[p.material_index].name.partition('.')[0]=='Ion']
        assert mask
        if obj==objs[2]:
            assert sum(1 if len(p.vertices)==3 else 2 for p in mask)==192
        else:
            assert any(p.center.x<-3.7 for p in mask) and any(p.center.y<-3.9 for p in mask)
    return dict(meshes=report,pose_samples=197)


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
    (ROOT/'roundtrip.json').write_text(json.dumps(report,indent=2))
    return report

def bake(objs):
    # The shared helper writes to a byte-backed Blender image. Its pixels
    # setter stores raw byte values, but Cycles provides scene-linear data.
    # Encode color passes once. ORM and DirectX normals stay untouched.
    write = forge.save_image_array
    bake_pass = forge.bake_pass_to_array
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
        return forge.bake_weapon_pbr(NAME,objs,ROOT/'textures',res=2048,samples=12)
    finally:
        forge.save_image_array = write
        forge.bake_pass_to_array = bake_pass


def unwrap(objs):
    # Keep the helix continuous. Use eight short, unrolled UV strips and
    # planar end caps to avoid a diagonal seam through every tracer segment.
    forge.unwrap_combined_uv0(objs[:2])
    cable=objs[2]
    me=cable.data
    uv=me.uv_layers.new(name='UV0').data
    for face in me.polygons:
        vs=list(face.vertices)
        rows=[i//16 for i in vs]
        if max(rows)>=97:
            for k in face.loop_indices:
                p=me.vertices[me.loops[k].vertex_index].co
                uv[k].uv=(.9+p.y*.025,(.09 if p.x<0 else .17)+p.z*.025)
            continue
        row=min(rows)//12
        for k in face.loop_indices:
            i=me.loops[k].vertex_index
            j=i%16
            if j==0 and any(n%16==15 for n in vs):j=16
            uv[k].uv=(.05+((i//16)-12*row)*.052,.02+.121*row+j*.0058)
    cable.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.005)
    bpy.ops.object.mode_set(mode='OBJECT')


def main():
    if '--review' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'GrappleBaked.blend'))
        forge.configure_cycles(bpy.context.scene,samples=8,use_gpu=True)
        render([bpy.data.objects['SM_'+NAME+s] for s in SUFFIXES],ROOT/'review')
        return
    if '--audit' in sys.argv:
        audit()
        return
    folder=ROOT/('study' if STUDY else 'review')
    for d in (folder,ROOT/'fbx',ROOT/'textures'):
        d.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc=bpy.context.scene
    sc.unit_settings.system='METRIC'
    sc.unit_settings.scale_length=.01
    bpy.context.preferences.filepaths.save_version=0
    forge.configure_cycles(sc,samples=8,use_gpu=True)
    objs=make_meshes()
    source=measure(objs)
    if STUDY:
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'GrappleStudy.blend'),compress=True)
        if '--fit' not in sys.argv:render(objs,folder)
        return
    unwrap(objs)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'GrappleSource.blend'),compress=True)
    # Keep AO of moving parts independent of each other.
    for i,obj in enumerate(objs):
        obj.location.y=24.*i
    bpy.context.view_layer.update()
    tex = bake(objs)
    for obj in objs: obj.location.y=0.
    bpy.context.view_layer.update()
    for key,label in zip(('base_color','normal','orm','emissive'),('BaseColor','Normal','ORM','Emissive')):
        target = ROOT/'textures'/(label+'.png')
        Path(tex[key]).replace(target)
        tex[key] = str(target)
    forge.assign_baked_slots_for_export(NAME,objs,tex,GLOW,3)
    for obj in objs:
        forge.export_fbx([obj],ROOT/'fbx'/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'GrappleBaked.blend'),compress=True)
    if "--fast" not in sys.argv:render(objs,folder)
    result = audit()
    rig = dict(id=NAME,ion=ION)
    for key in ('triangles','bounds'):
        rig[key] = {name:entry[key] for name,entry in result['meshes'].items()}
        for name,value in rig[key].items():
            original = source['meshes'][name][key]
            if key=='triangles':
                assert original==value, name
            else:
                np.testing.assert_allclose(original,value,rtol=0,atol=.0001)
    # Unreal reflects Y on import. Mirror the
    # Blender-space Y bounds and exchange the lower and upper endpoints.
    for lower,upper in rig['bounds'].values():
        lower[1],upper[1] = -upper[1],-lower[1]
    (ROOT/'rig.json').write_text(json.dumps(rig,indent=2,allow_nan=False))
    print('Grapple complete',flush=True)


if __name__=='__main__':
    main()
