"""Generate the original Aegis armor token in a fresh Blender background process."""
import sys, traceback, json, math, os
from pathlib import Path
from math import radians, cos, sin, tau
import bpy, bmesh
from mathutils import Vector

root=Path(__file__).resolve().parents[2]
out=root/'Saved'/'ShieldForge'
out.mkdir(parents=True,exist_ok=True)
key='SM_Aegis'
log=out/'Build.log'
def say(text):
    with log.open('a') as f: print(text,file=f,flush=True)

# Linear RGB. The importer builds matching Unreal PBR materials from this palette.
paints={
    'Obsidian':([.026,.044,.065],.67,.34,0),
    'Titanium':([.32,.41,.47],.86,.25,0),
    'Enamel':([.78,.84,.76],.30,.28,0),
    'Signal':([.98,.163,.018],.31,.28,0),
    'Carbon':([.007,.012,.018],.14,.52,0),
    'Ion':([.024,.93,.69],.06,.18,4.2),
}
def choice(prop,val):
    values=[i.identifier for i in prop.enum_items]
    if val not in values: raise RuntimeError(f'{val} absent in {values}')
    return val
def enum(obj,name,value): return choice(obj.bl_rna.properties[name],value)
def op_arg(op,name,value): return choice(op.get_rna_type().properties[name],value)
def paint(name,base,metal,rough,glow):
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    shader=next(n for n in mat.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    mat.diffuse_color=(*base,1)
    for k,v in [('Base Color',(*base,1)),('Metallic',metal),('Roughness',rough),('Emission Color',(*base,1)),('Emission Strength',glow)]:
        shader.inputs[k].default_value=v
    return mat
def outline(points):
    # Trace from central brow, clockwise on the wearer's right.
    return points+[(-x,z) for x,z in reversed(points) if abs(x)>1e-5]
def scale(points,f,dx=0,dz=0):
    return [(x*f+dx,z*f+dz) for x,z in points]
def mirror(points): return [(-x,z) for x,z in points]
def disk(x,z,r,n=8,phase=0):
    return [(x+r*cos(tau*i/n+phase),z+r*sin(tau*i/n+phase)) for i in range(n)]
def clip(x,z,w,h,c=.25,angle=0):
    a,b=w/2,h/2
    c=min(a*.9,b*.9,c)
    p=[(-a,-b+c),(-a+c,-b),(a-c,-b),(a,-b+c),(a,b-c),(a-c,b),(-a+c,b),(-a,b-c)]
    return [(x+xx*cos(angle)-zz*sin(angle),z+xx*sin(angle)+zz*cos(angle)) for xx,zz in p]
def slab(shape,lo,hi,metal,bevel,segments=2,side=1):
    # XZ plane, depth measured out from centre. Each island is closed.
    assert hi>lo
    m=bmesh.new()
    rings=[[m.verts.new((x,-side*y,z)) for x,z in shape] for y in (lo,hi)]
    for ring in rings:m.faces.new(ring)
    for i in range(len(shape)):m.faces.new((rings[0][i-1],rings[0][i],rings[1][i],rings[1][i-1]))
    bmesh.ops.recalc_face_normals(m,faces=list(m.faces))
    if bevel>0:
        bmesh.ops.bevel(m,geom=list(m.edges)+list(m.verts),offset=bevel,segments=segments,clamp_overlap=True)
    bmesh.ops.remove_doubles(m,verts=list(m.verts),dist=.001)
    bmesh.ops.dissolve_degenerate(m,edges=list(m.edges),dist=.0002)
    bmesh.ops.triangulate(m,faces=list(m.faces))
    if min(f.calc_area() for f in m.faces)<1e-8:
        say(f'Degenerate {metal} {shape} {bevel}')
    assert all(e.is_manifold for e in m.edges) and m.calc_volume()>0
    m.verts.index_update()
    k=len(vertices)
    vertices.extend(tuple(v.co) for v in m.verts)
    faces.extend([k+v.index for v in f.verts] for f in m.faces)
    indices.extend([list(paints).index(metal)]*len(m.faces))
    m.free()
vertices,faces,indices=[],[],[]
def design():
    shell=outline([(0,25),(7,25),(19,21),(23,17),(22,3),(19,-8),(12,-17),(3,-24),(0,-25)])
    # Exposed teal power cell between two ribbed dark metal shells.
    slab(scale(shell,.985),-2.3,2.3,'Carbon',.55,3)
    slab(shell,-.63,.63,'Ion',.28)
    for s in (1,-1):
        def place(p,a,b,k,c,t=2): slab(p,a,b,k,c,t,s)
        def pair(p,*args):
            for q in (p,mirror(p)): place(q,*args)
        place(shell,1.48,3.48,'Titanium',.67,3)
        place(scale(shell,.966),3.28,4.17,'Obsidian',.32)
        place(scale(shell,.892),3.95,4.46,'Ion',.2)
        place(scale(shell,.857),4.27,4.93,'Carbon',.29)
        # Cleaved ceramic shoulder panels, orange clasps and stacked vent rails.
        wing=[(1.15,20.22),(6,20.22),(16.8,16.88),(18.97,14.6),(18.62,6.4),(15,3.68),(12.85,4.35),(9.6,11),(1.15,14.05)]
        pair(wing,4.8,6.28,'Enamel',.5,3)
        pair([(10,22.55),(16,20.55),(14.85,16.12),(8.82,18.06)],3.21,6.88,'Signal',.38)
        pair(clip(12.39,19.4,3.7,.75,.24,-.31),6.77,7.07,'Carbon',.1)
        pair(clip(12.39,19.4,2.6,.32,.08,-.31),7.02,7.22,'Ion',.065,1)
        if s==1: pair([(18.75,11),(23.2,12.1),(22.5,1.62),(20.53,-2.95),(17.95,-1.15),(17.95,3.3)],-5.95,5.95,'Obsidian',.39)
        for z in (3.1,5.2,7.3,9.4):
            pair(clip(20.68+z*.055,z,2.39,.85,.28,.21),5.82,6.21,'Titanium',.14)
        for j in range(3):
            pair(clip(11.7+j*1.16,13.74-j*.47,.58,2.39,.16,-.37),6.25,6.4,'Obsidian',.052,1)
        for x,z in ((4.34,17.4),(16.3,9.97)):
            pair(disk(x,z,.96,8,.39),6.13,6.39,'Obsidian',.1,1)
            pair(disk(x,z,.63,6),6.35,6.53,'Titanium',.058,1)
            pair(disk(x,z,.32,6),6.51,6.58,'Carbon',.024,1)
        pair([(14.75,2.16),(18.5,4.2),(16.8,-5.32),(11.5,-12.73),(1.2,-19.98),(1.2,-16.48),(11.2,-7.86)],4.74,5.86,'Titanium',.35)
        pair([(14.85,-2.35),(16.24,-1.02),(15.17,-5.24),(11.23,-10.96),(9.23,-11.84)],5.67,6.13,'Signal',.17)
        # Layered badge with deep luminous aperture and a white split chevron.
        hub=outline([(0,12.65),(9.26,9.45),(13.59,2.64),(10,-6.52),(0,-15.53)])
        place(hub,4.8,6.48,'Obsidian',.47,3)
        place(scale(hub,.89),6.24,6.74,'Titanium',.17)
        place(scale(hub,.845),6.66,7.29,'Carbon',.18)
        place(scale(hub,.726),7.23,7.64,'Ion',.16)
        place(scale(hub,.644),7.61,7.95,'Obsidian',.128)
        chevron=[(.38,5.85),(5.52,3.33),(5.50,.25),(2.05,1.76),(2.01,-5.18),(.38,-6.82)]
        pair(chevron,7.84,8.76,'Enamel',.23,3)
        # Header and bottom locks protect the seam when viewed edge-on.
        if s==1: place(clip(0,23.11,12.7,4.59,1.09),-5.15,5.15,'Obsidian',.34)
        for x in (-3.33,0,3.33):
            place(clip(x,23.02,2.18,.98,.18),5.02,5.4,'Ion',.15)
        if s==1: place(outline([(0,-25.58),(2.4,-24.80),(5.74,-22.06),(4.35,-19.79),(0,-22.04)]),-5.1,5.1,'Signal',.37)
    return assemble()
def assemble():
    mesh=bpy.data.meshes.new(key)
    mesh.from_pydata(vertices,[],faces)
    for name,v in paints.items(): mesh.materials.append(paint(name,*v))
    for poly,index in zip(mesh.polygons,indices):
        poly.material_index=index
    assert not mesh.validate()
    mesh.update()
    # Each face uses the dominant projection plane; PBR finishes are procedural.
    uv=mesh.uv_layers.new(name='UV0')
    for face in mesh.polygons:
        a=max(range(3),key=lambda i: abs(face.normal[i]))
        for i in face.loop_indices:
            co=mesh.vertices[mesh.loops[i].vertex_index].co
            uv.data[i].uv=(.5+co[1 if a==0 else 0]/55,.5+co[1 if a==2 else 2]/55)
    ob=bpy.data.objects.new(key,mesh)
    bpy.context.scene.collection.objects.link(ob)
    ob.select_set(True)
    bpy.context.view_layer.objects.active=ob
    bpy.context.view_layer.update()
    return ob
def export(ob):
    say(f'Geometry {len(vertices)} vertices {len(faces)} triangles, extents {tuple(ob.dimensions)} cm')
    if key=='SM_Aegis': assert 45<ob.dimensions.x<49 and 16<ob.dimensions.y<19 and 50<ob.dimensions.z<53
    assert len(faces)<30000 and min(p.area for p in ob.data.polygons)>0
    (out/(key[3:]+'.json')).write_text(json.dumps(dict(name=key,materials=paints,triangles=len(faces),cm=list(ob.dimensions)),indent=2))
    op=bpy.ops.export_scene.fbx
    op(filepath=str(out/(key+'.fbx')),use_selection=True,apply_unit_scale=True,use_mesh_modifiers=True,
        add_leaf_bones=False,bake_anim=False,axis_forward=op_arg(op,'axis_forward','-Y'),axis_up=op_arg(op,'axis_up','Z'))
    assert (out/(key+'.fbx')).stat().st_size>20000
def turntable(ob,scene,film):
    camera=bpy.data.cameras.new('Studio')
    cam=bpy.data.objects.new('Studio',camera)
    scene.collection.objects.link(cam)
    scene.camera=cam
    cam.location=(73,-141,35) if key=='SM_Aegis' else (-75,29,11)
    target=Vector((0,0,0 if key=='SM_Aegis' else -4.5))
    cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.lens=74 if key=='SM_Aegis' else 67
    cam.data.clip_end=1000
    world=scene.world
    bg=next(n for n in world.node_tree.nodes if n.type=='BACKGROUND')
    bg.inputs[0].default_value=(.012,.024,.037,1)
    bg.inputs[1].default_value=.75
    def panel(label,location,power,rgb,size):
        typ=choice(bpy.types.Light.bl_rna.properties['type'],'AREA')
        data=bpy.data.lights.new(label,type=typ)
        data.energy=power
        data.color=rgb
        data.size=size
        lamp=bpy.data.objects.new(label,data)
        scene.collection.objects.link(lamp)
        lamp.location=location
        lamp.rotation_euler=(-lamp.location).to_track_quat('-Z','Y').to_euler()
    panel('Sky',(-50,-60,70),138000,(.84,.95,1),64)
    panel('Fill',(76,-39,-12),67000,(1,.58,.36),53)
    panel('Edge',(-40,50,40),255000,(.18,.75,1),52)
    panel('Kick',(0,0,-94),69000,(.26,.5,1),33)
    panel('Key',(85,35,55),142000,(.54,.78,1),44)
    # Couple of reflected highlight bands on the plate. Keep the studio out of the export.
    try: scene.render.engine='CYCLES'
    except TypeError as e: raise RuntimeError('Cycles is required for preview') from e
    scene.cycles.samples=6
    scene.cycles.max_bounces=3
    scene.cycles.use_denoising=True
    scene.render.threads_mode=enum(scene.render,'threads_mode','FIXED')
    scene.render.threads=4
    scene.render.resolution_x=720
    scene.render.resolution_y=720
    scene.render.resolution_percentage=100
    scene.render.image_settings.file_format=enum(scene.render.image_settings,'file_format','PNG')
    scene.render.fps=24
    scene.frame_start=1
    scene.frame_end=96
    scene.render.filepath='//Turntable/'
    # Absolute yaw avoids keyframe easing and makes the first/last samples loop.
    ob.driver_add('rotation_euler',2).driver.expression='(frame - 1) * 2 * pi / 96'
    ob.driver_add('location',2).driver.expression='1.5 * sin((frame - 1) * 2 * pi / 48)'
    scene.frame_set(1)
    scene.render.use_persistent_data=True
    bpy.ops.wm.save_as_mainfile(filepath=str(out/(key[3:]+'.blend')))
    scene.render.filepath=str(out/'Turntable')+os.sep
    if film:
        bpy.ops.render.render(animation=True)
    else:
        scene.render.filepath=str(out/(key[3:]+'-Studio.png'))
        bpy.ops.render.render(write_still=True)
def main():
    if not bpy.app.background: raise RuntimeError('Refusing to touch an interactive scene')
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    if not scene.world:
        scene.world=bpy.data.worlds.new('Night')
        scene.world.use_nodes=True
    units=scene.unit_settings
    units.system=enum(units,'system','METRIC')
    units.scale_length=.01
    bpy.context.preferences.filepaths.save_version=0
    ob=design()
    export(ob)
    turntable(ob,scene,'--film' in sys.argv)
    say('AEGIS ready')
if __name__=='__main__':
    log.write_text('')
    try:main()
    except Exception:
        say(traceback.format_exc())
        raise
