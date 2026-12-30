"""Original articulated left/right sports gloves around ShieldForge's common stem.
Centimetres. Code coordinates are Unreal collector space. Only the final Y sign
changes when writing Blender coordinates. Run Build.ps1, never a live scene.
"""
import sys
sys.dont_write_bytecode = True
from pathlib import Path
from math import cos, sin, pi, tau, radians, tan
from hashlib import sha256
import json, struct, zlib, traceback
import bpy, bmesh
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree

assert bpy.app.background and "--" in sys.argv
if __name__ == '__main__':
    args=sys.argv[sys.argv.index("--")+1:]
    assert args[2:] in ([],["audit"],["motion"])
    audit_only=args[2:]==["audit"]
    motion_only=args[2:]==["motion"]
    out,src=map(Path,args[:2])
    assert out.resolve() == Path("C:/MA-Work/HandLab/Smooth")
    log = out/("Motion.log" if motion_only else "Audit.log" if audit_only else "Build.log")
    log.write_text("")

def say(line):
    with log.open("a") as f:
        print(line,file=f,flush=True)

paints = {
    # linear base, metal, roughness, glow. Woven and Rubber take a tile normal.
    "Woven": ((.034,.059,.081),.03,.68,0),
    "Rubber": ((.008,.015,.021),.04,.57,0),
    "Leather": ((.089,.121,.146),.06,.44,0),
    "Ceramic": ((.55,.63,.61),.14,.33,0),
    "Binding": ((.93,.242,.052),.15,.37,0),
    "Titanium": ((.237,.318,.371),.86,.29,0),
    "Signal": ((.058,.86,.9),.04,.24,1.36)
}

def material(name):
    c,m,r,g=paints[name]
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    mat.diffuse_color=(*c,1)
    node=next(n for n in mat.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    for k,v in [('Base Color',(*c,1)),('Roughness',r),('Metallic',m),
                ('Emission Color',(*c,1)),('Emission Strength',g)]:
        node.inputs[k].default_value=v
    return mat

# Read the FBX vertex records emitted by ShieldForge without importing any scene.
def fbx(path):
    raw=path.read_bytes()
    assert raw.startswith(b'Kaydara FBX Binary')
    def array(name,fmt):
        i=raw.index(name+fmt)+len(name)+1
        n,packed,size=struct.unpack_from('<III',raw,i)
        payload=raw[i+12:i+12+size]
        return struct.unpack('<'+str(n)+fmt.decode(),zlib.decompress(payload) if packed else payload)
    verts=array(b'Vertices',b'd')
    faces=array(b'PolygonVertexIndex',b'i')
    assert all(v<0 for v in faces[2::3])
    return [(x,-y,z) for x,y,z in zip(*[iter(verts)]*3)],[(a,b,~c) for a,b,c in zip(*[iter(faces)]*3)]

def read_shells():
    shells={}
    for path in sorted(src.rglob('SM_*.fbx')):
        if path.stem=='SM_Aegis':continue
        vs,fs=fbx(path)
        assert min(p[2] for p in vs)<-17 and path.stem not in shells
        shells[path.stem]=(vs,fs)
    assert len(shells)==36
    return shells

X,Y,Z=V((1,0,0)),V((0,1,0)),V((0,0,1))
verts,weights,faces,coats,uv,links,labels=[],[],[],[],[],{},[]
def link(name,parent,start,end):
    assert name not in links
    links[name]=(parent,V(start),V(end))
    return name

def vert(v,w):
    if isinstance(w,str):w={w:1.}
    assert abs(sum(w.values())-1)<.00001 and set(w)<=set(links)
    verts.append(tuple(v))
    weights.append(w)
    return len(verts)-1

def face(ids,paint,coords):
    assert len(ids)==3
    faces.append(ids)
    coats.append(list(paints).index(paint))
    uv.append(coords)

def connect(rings,paint,label,hard=False):
    """Closed link with per-loop seam. UV0 uses one tile every 6 cm."""
    start=len(faces)
    n=len(rings[0])
    assert all(len(r)==n for r in rings)
    def at(i,j):return V(verts[rings[i][j%n]])
    widths=[sum((at(i,j)-at(i,j+1)).length for j in range(n)) for i in range(len(rings))]
    width=max(widths)/6
    h=0.
    for i in range(1,len(rings)):
        v=h+sum((at(i,j)-at(i-1,j)).length for j in range(n))/(6*n)
        for j in range(n):
            a,b,c,d=rings[i-1][j],rings[i-1][(j+1)%n],rings[i][(j+1)%n],rings[i][j]
            s,t=j*width/n,(j+1)*width/n
            face((a,b,c),paint,((s,h),(t,h),(t,v)))
            face((a,c,d),paint,((s,h),(t,v),(s,v)))
        h=v
    for row in (rings[0][::-1],rings[-1]):
        center=sum((V(verts[a]) for a in row),V())/n
        p=vert(center,weights[row[0]])
        for i in range(n):
            unit=lambda j:(.5+.45*cos(j*tau/n),.5+.45*sin(j*tau/n))
            face((p,row[i],row[(i+1)%n]),paint,((.5,.5),unit(i),unit(i+1)))
    labels.append((label,start,len(faces),hard))

def signed(x,power):
    return (-1 if x<0 else 1)*abs(x)**power

def tube(label,points,paint,up=Z,n=16,power=.82):
    """Variable section loft through (center, depth, width, influence) keys."""
    rings=[]
    for i,(pos,a,b,w) in enumerate(points):
        d=(V(points[min(len(points)-1,i+1)][0])-V(points[max(0,i-1)][0])).normalized()
        side=up.cross(d).normalized()
        top=d.cross(side).normalized()
        assert side.length>.9
        rings.append([vert(V(pos)+side*a*signed(cos(j*tau/n),power)+top*b*signed(sin(j*tau/n),power),w) for j in range(n)])
    connect(rings,paint,label)

def panel(name,pos,normal,along,size,paint,w,curve=.48,n=16):
    """Rolled-edge superelliptic pad positioned in the mesh frame."""
    normal=normal.normalized()
    b=normal.cross(along).normalized()
    a=b.cross(normal)
    assert b.length>.98
    length,width,thickness=size
    rings=[]
    for z,scale in ((-.50,.89),(-.28,1.),(.25,.984),(.45,.92),(.50,.82)):
        rings.append([vert(V(pos)+normal*(z*thickness)+a*(scale*length*.5*signed(cos(j*tau/n),curve))
                          +b*(scale*width*.5*signed(sin(j*tau/n),curve)),w) for j in range(n)])
    connect(rings,paint,name,True)

def trim(name,a,b,radius,paint,w,n=7):
    axis=(V(b)-V(a)).normalized()
    up=Z if abs(axis.z)<.88 else Y
    tube(name,[(a,radius,radius,w),(b,radius,radius,w)],paint,up,n,1.)

def blend(parent,child,alpha):
    return {parent:1-alpha,child:alpha}

def digits():
    # MCP, PIP, DIP, tip. Fingertips end in front of the squared stem. The
    # curved path is individual per digit so the knuckles form a natural fan.
    for name,z,start,bend,end,depth,r in [
        ('index',-11.40,.32,4.14,-2.73,5.39,1.035),
        ('middle',-13.45,.58,4.20,-3.22,5.15,1.025),
        ('ring',-15.42,.29,3.99,-2.42,5.12,.978),
        ('pinky',-17.22,-.26,3.67,-1.48,5.02,.86)]:
        p=[V(v) for v in [(start,5.06,z),(bend+.86,4.87,z+.05),(depth+.23,.78,z+.07),(depth-.07,end,z+.13)]]
        bones=[]
        for i in range(3):
            bones.append(link(name+'_%02d'%(i+1),bones[-1] if i else 'hand',p[i],p[i+1]))
        a,b,c=bones
        loft=[]
        for i,(w,u) in enumerate(zip((a,b,c),(p[1]-p[0],p[2]-p[1],p[3]-p[2]))):
            if not i:loft.append((p[0]-X*.87,1.21*r,.89*r,'hand'))
            for t,rad in [(0,1.0),(.15,.97),(.43,.934),(.76,.929),(.92,.956)]:
                if i==2 and t>.76:continue
                # Quadratic rounding at joints. The seam binding follows the articulation.
                wp=blend(bones[i-1] if i else 'hand',w,.53) if t==0 else w
                if t==.92 and i<2:wp=blend(w,bones[i+1],.23)
                fac=(1.15,1.,.935)[i]
                q=p[i]+u*t
                if (i==0 and t>=.43) or (i==1 and t<=.43):
                    # Sweep the first bend over two phalanx lengths. A small
                    # bend radius pinches the inner wall through itself.
                    h={0:{.43:0.,.76:.22,.92:.36},1:{0.:.51,.15:.70,.43:.96}}[i][t]
                    q=p[0].lerp(p[1],.43)*(1-h)**2+p[1]*2*h*(1-h)+p[1].lerp(p[2],.52)*h*h
                if t==0 and i==2:q+=((p[i-1]-p[i])+(p[i+1]-p[i]))*.05
                loft.append((q,r*rad*fac,r*rad*.978,wp))
        direction=(p[3]-p[2]).normalized()
        for dist,width in [(-.38,.82),(-.12,.54),(0,.28)]:
            loft.append((p[3]+direction*dist,r*width,r*width,c))
        tube(name,loft,'Rubber')
        for i,bone in enumerate(bones):
            direction=(p[i+1]-p[i]).normalized()
            outer=Z.cross(direction).normalized()
            length=(p[i+1]-p[i]).length
            center=p[i].lerp(p[i+1],.476)+outer*((1.035,.905,.82)[i]*r)
            panel(name+' pad',center,outer,direction,(length*.73,1.72*r,.38),'Leather',bone)
            panel(name+' guard',center+outer*.2,outer,direction,(length*.615,1.31*r,.24),
                  'Ceramic' if i==0 else 'Woven',bone)
            if i==0:
                for shift in (-.21,.21):
                    panel('inlay',center+outer*.321+direction*shift,outer,Z+direction*.23,
                          (.89*r,.15,.048),'Rubber',bone,n=8)
            else:
                for j in (-1,0,1):
                    panel('ridge',center+outer*.32+direction*j*.27,outer,Z,(.94*r,.13,.085),'Leather',bone,n=8)
        # Double-fold gussets across the interphalangeal creases.
        for i in (1,2):
            axis=(p[i+1]-p[i-1]).normalized()
            normal=Z.cross(axis)
            for edge in (-1,1):
                panel('joint fold',loft[1+5*i][0]+normal*r*.92+axis*edge*.103,normal,Z,
                      (1.29*r,.161,.27),'Woven',blend(bones[i-1],bones[i],.5),n=10)

def thumb():
    p=[V(x) for x in [(-6.02,4.48,-12.54),(-6.64,1.44,-10.49),(-6.57,-1.89,-9.08),(-5.75,-4.92,-8.10)]]
    a=link('thumb_01','hand',p[0],p[1])
    b=link('thumb_02',a,p[1],p[2])
    c=link('thumb_03',b,p[2],p[3])
    loft=[(p[0]+V((.34,.39,-.82)),1.5,1.6,'hand'),(p[0],1.69,1.83,blend('hand',a,.5))]
    for i,bone in enumerate((a,b,c)):
        for t,rad in [(.22,1.04),(.45,1.),(.73,.95),(.89,.982),(1.,1.)]:
            if i==2 and t>.73:continue
            radius=rad*(1.411,1.25,1.079)[i]
            wp=blend(bone,(b,c)[i],.52) if t==1 else bone
            loft.append((p[i].lerp(p[i+1],t),radius,radius*1.06,wp))
    for t,r in ((.88,.87),(.964,.68),(1.,.37)):loft.append((p[2].lerp(p[3],t),r,r,c))
    tube('thumb',loft,'Woven',n=20)
    for i,bone in enumerate((a,b,c)):
        axis=(p[i+1]-p[i]).normalized()
        normal=axis.cross(Z).normalized()
        across=normal.cross(axis)
        center=p[i].lerp(p[i+1],.505)+normal*(1.43,1.16,.98)[i]
        panel('thumb pad',center,normal,axis,(2.94,2.41-.15*i,.437),'Rubber',bone)
        panel('thumb cap',center+normal*.245,normal,axis,(2.61,2.11-.15*i,.30),
              'Leather' if i!=1 else 'Ceramic',bone)
        for sign in (-1,1):
            # Broken orange piping marks the moving joints without painting the glove bright.
            panel('thumb seam',center+normal*.352+across*sign*(.90-.085*i),normal,axis,
                  (1.89,.097,.075),'Binding',bone,n=10)
        if i==1:
            for j in (-1,0,1):
                panel('chevron',center+normal*.408+axis*.375*j,normal,across+axis*.36,
                      (1.12,.18,.06),'Rubber',bone,n=10)
        if i==2:
            panel('nail overlay',center+normal*.393,normal,axis,(1.88,1.2,.18),'Woven',bone,curve=.73)
            for j in (-1,0,1):
                panel('nail rib',center+normal*.484+axis*.33*j,normal,across,(.85,.105,.043),'Leather',bone,n=8)
        if i<2:
            for j in (-1,1):
                panel('thumb fold',p[i+1]+normal*(1.38 if i==0 else 1.26)+axis*.118*j,
                      normal,across,(1.82,.173,.18),'Rubber',blend(bone,(b,c)[i],.5),n=12)

def body():
    wrist=V((-7.79,5.96,-15.29))
    arm=V((.868,-.277,.41)).normalized()
    # The wrist axis rises slightly into the heel. A tapered undersleeve
    # continues down out of shot. Its length preserves near-plane clearance.
    link('root',None,(0,0,0),(0,0,1))
    link('cuff','root',wrist-9*arm,wrist)
    link('hand','cuff',wrist,(.4,5.,-13.66))
    lengths=[(-11.6,4.42,4.92),(-10.,4.2,4.78),(-8.,4.08,4.66),(-6.4,3.91,4.38),
             (-5.6,3.84,4.17),(-3.7,3.5,4.03),(-2.4,3.08,3.78),(-1.,2.49,3.5),(.83,2.21,3.43)]
    tube('sleeve',[(wrist+arm*x,a,b,'cuff') for x,a,b in lengths],'Woven',n=24,power=.97)
    for k in range(8):
        x=-10.5+k*.457
        a=4.32-.064*k
        b=4.86-.048*k
        tube('rib',[(wrist+arm*(x+t),a*c,b*c,'cuff') for t,c in [(-.18,.974),(-.12,1.016),(.12,1.014),(.18,.981)]],
             'Rubber' if k in (0,1,7) else 'Woven',n=20,power=.97)
    for x,size,r,h,finish in [(-6.33,.41,4.08,4.6,'Binding'),(-4.61,2.96,4.01,4.45,'Rubber'),
                              (-4.5,2.35,4.16,4.56,'Leather'),(-3.15,.3,3.91,4.48,'Titanium'),
                              (-2.6,.61,3.44,4.01,'Rubber'),(-1.92,.63,3.21,3.94,'Woven')]:
        tube('brace',[(wrist+arm*(x+t*size),r*c,h*c,'cuff') for t,c in
                     [(-.5,.938),(-.38,1.),(.32,.985),(.5,.91)]],finish,n=28,power=.93)
    normal=Z-arm*Z.dot(arm)
    normal.normalize()
    side=normal.cross(arm)
    center=wrist-4.52*arm+4.36*normal
    panel('lock',center,normal,arm,(3.37,5.54,.92),'Rubber','cuff')
    panel('lock bezel',center+normal*.462,normal,arm,(2.91,4.71,.54),'Titanium','cuff')
    panel('readout',center+normal*.76,normal,arm,(2.37,4.29,.25),'Rubber','cuff')
    for i in range(-3,4):
        panel('meter',center+normal*.88+side*i*.51,normal,arm+side*.19,
              (1.37-.14*abs(i),.258,.09),'Signal' if i<2 else 'Leather','cuff',n=10)
    for j in range(-4,5):
        for i in (-1,1):
            p=wrist+arm*(-4.46+i*.87)+normal*(4.45*cos(j*.19))+side*(4.12*sin(j*.19))
            radial=normal*cos(j*.19)+side*sin(j*.19)
            panel('stitch',p,radial,side*cos(j*.19)-normal*sin(j*.19),(.45,.106,.24),'Binding','cuff',n=8)
    loft=[]
    for x,y,z,r,h,amt in [(-9.18,6.34,-15.72,2.69,3.64,0.),(-8.,5.99,-15.37,2.5,3.51,.36),
            (-7.12,5.72,-15.17,2.42,3.54,.76),(-6.04,5.54,-14.61,2.26,3.77,1.),
            (-4.72,5.26,-14.28,1.91,3.98,1.),(-3.63,5.21,-14.16,1.66,4.04,1.),
            (-2.,5.18,-14.12,1.61,4.11,1.),(-.61,5.11,-14.19,1.52,4.06,1.),
            (.36,5.01,-14.22,1.31,3.93,1.),(1.01,4.91,-14.21,1.09,3.49,1.),
            (1.29,4.91,-14.21,.84,3.23,1.)]:
        loft.append(((x,y,z),r,h,blend('cuff','hand',amt) if amt<1 else 'hand'))
    tube('palm',loft,'Woven',n=24,power=.705)
    # Articulating armour splines float over the dorsal tendons.
    for i in range(4):
        p=V((-2.64,6.82-.108*abs(i-1.6)**2,-11.84-1.59*i))
        axis=V((1,-.15,.096*(2-i))).normalized()
        normal=Z.cross(axis).normalized()
        panel('tendon',p,normal,axis,(5.46-.17*i,1.65,.59),'Rubber','hand')
        panel('lamella',p+normal*.31,normal,axis,(4.91-.22*i,1.27,.36),'Leather','hand')
        panel('tip',p+normal*.474+axis*1.04,normal,axis,(2.18-.12*i,1.05,.2),'Ceramic','hand')
        panel('trail',p+normal*.481-axis*1.29,normal,axis,(1.41,.143,.066),'Binding','hand')
    # Tactile contact pads. On the widest stem the inside projects to
    # Y=3.47, seating against the ~3.455 cm lateral compression bands.
    for k in range(4):
        panel('palm welt',(-.4,3.825,-12.28-k*1.02),-Y,X,
              (3.82,.833,.71),'Leather','hand',.56)
    digits()
    thumb()
    # Lower the contact saddle to clear the underside of Anchor's raised drum.
    for j,(x,y,z) in enumerate(verts):
        verts[j]=(x,y,z-1.19)
    for key,(parent,a,b) in links.items():
        if key!='root':links[key]=(parent,a-Z*1.19,b-Z*1.19)

def mirrored(v,sign):
    return V((v[0],sign*v[1],v[2]))

def mesh_object(sign,name):
    scene=bpy.context.scene
    scene.unit_settings.system='METRIC'
    scene.unit_settings.scale_length=.01
    data=bpy.data.meshes.new(name)
    vs=[mirrored(v,-sign) for v in verts]
    data.from_pydata(vs,[],faces)
    assert not data.validate()
    for m in paints:data.materials.append(material(m))
    uvs=data.uv_layers.new(name="UV0")
    for f,w,coords in zip(data.polygons,coats,uv):
        f.material_index=w
        f.use_smooth=True
        for li,c in zip(f.loop_indices,coords):
            uvs.data[li].uv=c
    bm=bmesh.new()
    bm.from_mesh(data)
    assert all(e.is_manifold for e in bm.edges)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    assert all(e.is_contiguous for e in bm.edges)
    volume=bm.calc_volume(signed=True)
    assert volume>0
    bm.to_mesh(data)
    bm.free()
    data.update()
    assert not data.validate()
    minarea=min(f.area for f in data.polygons)
    data.calc_tangents(uvmap='UV0')
    assert minarea>.00001 and all(loop.tangent.length>.95 for loop in data.loops),minarea
    data.free_tangents()
    ob=bpy.data.objects.new(name,data)
    scene.collection.objects.link(ob)
    ob.select_set(True)
    bpy.context.view_layer.objects.active=ob
    bpy.context.view_layer.update()
    say(f"{name} triangles={len(faces)} vertices={len(verts)} parts={len(labels)} volume={volume:.1f} minarea={minarea:.6f}")
    return ob

def save_fbx(name,arm=False):
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,apply_unit_scale=True,
        use_mesh_modifiers=False,add_leaf_bones=False,bake_anim=False,axis_forward='-Y',axis_up='Z',mesh_smooth_type='FACE',
        object_types={'ARMATURE','MESH'} if arm else {'MESH'})

def rig(ob,sign,side):
    # Build a self-contained deform rig. It is intentionally independent of
    # the world character, avoiding any reference-pose or body mesh import.
    data=bpy.data.armatures.new('WristRig_'+side)
    root=bpy.data.objects.new('WristRig_'+side,data)
    bpy.context.scene.collection.objects.link(root)
    root.select_set(True)
    bpy.context.view_layer.objects.active=root
    bpy.ops.object.mode_set(mode='EDIT')
    for name,(parent,a,b) in links.items():
        bone=data.edit_bones.new(name)
        bone.head,bone.tail=mirrored(a,-sign),mirrored(b,-sign)
        if parent:
            bone.parent=data.edit_bones[parent]
            bone.use_connect=(bone.head-bone.parent.tail).length<.00001
    bpy.ops.object.mode_set(mode='OBJECT')
    ob.parent=root
    ob.modifiers.new("Skin",'ARMATURE').object=root
    groups={n:ob.vertex_groups.new(name=n) for n in links}
    for i,w in enumerate(weights):
        for bone,v in w.items():
            if v>0:groups[bone].add([i],v,'REPLACE')
    assert all(len(v.groups)>0 and abs(sum(w.weight for w in v.groups)-1)<.0001 for v in ob.data.vertices)
    bpy.context.view_layer.update()
    def evaluated():
        graph=bpy.context.evaluated_depsgraph_get()
        return [v.co.copy() for v in ob.evaluated_get(graph).data.vertices]
    bind=evaluated()
    assert max((a-b.co).length for a,b in zip(bind,ob.data.vertices))<.0001
    proof={}
    for digit in ('index','middle','ring','pinky','thumb'):
        pb=root.pose.bones[digit+'_02']
        pb.rotation_mode='XYZ'
        pb.rotation_euler.z=radians(12)
        bpy.context.view_layer.update()
        flex=evaluated()
        pb.rotation_euler.z=0
        bpy.context.view_layer.update()
        travel=[(a-b).length for a,b in zip(bind,flex)]
        own=max(d for d,w in zip(travel,weights) if digit+'_03' in w)
        leak=max(d for d,w in zip(travel,weights) if not any(k.startswith(digit) for k in w))
        assert own>.62 and leak<.0001,(digit,own,leak)
        proof[digit]=round(own,3)
    say(f"{side} 12deg independent flex cm {proof}")
    return proof

def validate_bind(shells,sign,name):
    vs,fs=fbx(out/(name+'.fbx'))
    assert len(fs)==len(faces) and len(vs)==len(verts)
    assert max((V(a)-mirrored(b,sign)).length for a,b in zip(vs,verts))<.0001
    raw=(out/(name+'.fbx')).read_bytes()
    assert all(m.encode()+b'\x00\x01Material' in raw for m in paints)
    assert b'LayerElementSmoothing' in raw
    tree=BVHTree.FromPolygons(vs,fs,all_triangles=True)
    issues={}
    contact={}
    part=[ix for ix,(_,a,b,_) in enumerate(labels) for _ in range(a,b)]
    self_hits={labels[part[i]][0] for i,j in tree.overlap(tree) if part[i]==part[j] and not set(fs[i])&set(fs[j])}
    say(f"self intersections {self_hits}")
    if self_hits:
        bad=[(i,j) for i,j in tree.overlap(tree) if part[i]==part[j] and not set(fs[i])&set(fs[j])]
        say(f"example {len(bad)} {[[vs[v] for v in fs[i]] for i in bad[0]]}")
    zones=[label for label,start,end,hard in labels for _ in range(start,end)]
    assert not self_hits
    # Every trim piece intersects or nests into its supporting layer.
    joined=[{ix} for ix in range(len(labels))]
    for i,j in tree.overlap(tree):
        a,b=part[i],part[j]
        if joined[a] is joined[b]:continue
        joined[a].update(joined[b])
        for ix in joined[b]:joined[ix]=joined[a]
    loose=[(inx,label[0]) for inx,label in enumerate(labels) if inx not in joined[0]]
    say(f"loose={len(loose)} {loose[:36]}")
    assert not loose
    gaps={}
    # Compare against actual binary export triangles (shared grip plus any uniquely
    # extended fins). Distances use palm, fingers and thumb samples, not a box.
    surface={v for i,f in enumerate(fs) if zones[i] in ('palm welt','palm','thumb','index','middle','ring','pinky') for v in f}
    for item,(xyz,tris) in shells.items():
        shell=BVHTree.FromPolygons(xyz,tris,all_triangles=True)
        pairs=tree.overlap(shell)
        if pairs:
            hit=sorted(set(zones[i] for i,j in pairs))
            issues[item]=(len(pairs),hit)
            if item in ('SM_Bloom','SM_Anchor','SM_Pulse','SM_Arc','SM_Wave','SM_Knot'):
                boxes={}
                for label in hit:
                    samples=[vs[k] for i,_ in pairs if zones[i]==label for k in fs[i]]
                    boxes[label]=[[round(min(v),2),round(max(v),2)] for v in zip(*samples)]
                contact[item]=boxes
        distance=min(shell.find_nearest(vs[v])[3] for v in surface)
        gaps[item]=round(distance,4)
    say(f"{name} {len(issues)} overlapping shells, first examples {list(issues.items())[:3]}, gaps={min(gaps.values())}..{max(gaps.values())}")
    if not audit_only:(out/(name+'-fit.json')).write_text(json.dumps(dict(overlaps=issues,gap_cm=gaps,contact=contact),indent=2))
    return issues

def project(vs,fs,sign):
    # Match ArenaView::FViewMotion stable pose and 76-degree first-person FOV.
    # Use projected triangle area only as a framing guide. No occlusion or UE.
    p,y,r=map(radians,(12.,-15.,-13.))
    forward=V((cos(p)*cos(y),cos(p)*sin(y),sin(p)))
    right=V((sin(r)*sin(p)*cos(y)-cos(r)*sin(y),sin(r)*sin(p)*sin(y)+cos(r)*cos(y),-sin(r)*cos(p)))
    up=V((-cos(r)*sin(p)*cos(y)-sin(r)*sin(y),-cos(r)*sin(p)*sin(y)+sin(r)*cos(y),cos(r)*cos(p)))
    report={}
    for offset in (0.,2.,3.,4.,5.,6.):
        anchor=V((52.,16.2,-13.7+offset))
        points=[anchor+forward*a+right*b+up*c for a,b,c in vs]
        slope=tan(radians(38))
        coords=[(720+720*v.y/(v.x*slope),405-720*v.z/(v.x*slope)) for v in points]
        visible=[v for v in coords if 0<=v[0]<=1440 and 0<=v[1]<=810]
        box=[round(f(v),1) for f in (min,max) for v in zip(*visible)]
        report[str(offset)]=dict(in_frame=len(visible),box=box)
    say(f"1440x810 predicted glove bounds at lifts 0,3,5cm: {[report[str(i)]['box'] for i in (0.,3.,5.)]}")
    return report

def audit(shells,sign,side):
    key='SM_Glove_'+side
    rig_name='SK_Glove_'+side
    manifest=json.loads((out/(key+'.json')).read_text())
    assert manifest['digest']==geometry_hash(sign), 'Generated bind no longer matches the recipe'
    vs,fs=fbx(out/(key+'.fbx'))
    assert (vs,fs)==fbx(out/(rig_name+'.fbx')), 'Static and deforming FBX data disagree'
    raw=(out/(rig_name+'.fbx')).read_bytes()
    assert b'LayerElementSmoothing' in raw
    assert raw.count(b'Cluster')==len(links) and raw.count(b'Weights')==len(links)-1
    assert all(name.encode() in raw for name in links)
    assert all(m.encode()+b'\x00\x01Material' in raw for m in paints)
    say(f"{side} identical exports, 18 joints, 17 weighted clusters, bind {manifest['digest']}")
    assert not validate_bind(shells,sign,key)
    glove=BVHTree.FromPolygons(vs,fs,all_triangles=True)
    names=[label for label,a,b,_ in labels for _ in range(a,b)]
    report={}
    for lift,pitch,yaw,roll in [(0,12,-15,-13),(3,12,-15,-13),(5,12,-15,-13),
                               (3,0,-15,-13),(3,-8,-15,-13),(3,12,-15,13),
                               (3,0,-15,13),(3,0,-20,19),(3,0,-15,-24),(3,12,-15,-24),(3,12,-15,-30),(2,12,-15,-28),
                               (3,7,-15,-26),(3,12,-10,-24)]:
        key_lift=str(lift) if pitch==12 and roll==-13 else f"{lift}/{pitch}/{yaw}/{roll}"
        p,y,r=map(radians,(pitch,yaw,roll))
        forward=V((cos(p)*cos(y),cos(p)*sin(y),sin(p)))
        right=V((sin(r)*sin(p)*cos(y)-cos(r)*sin(y),sin(r)*sin(p)*sin(y)+cos(r)*cos(y),-sin(r)*cos(p)))
        up=V((-cos(r)*sin(p)*cos(y)-sin(r)*sin(y),-cos(r)*sin(p)*sin(y)+sin(r)*cos(y),cos(r)*cos(p)))
        def local(vector):
            return V((vector.dot(forward),vector.dot(right),vector.dot(up)))
        slope=tan(radians(38))/720.
        step=4
        origin=local(V((-52.,-16.2,13.7-lift)))
        depth=min(52+forward.x*a+right.x*b+up.x*c for a,b,c in vs)*.33
        # Sample the full lower right viewport. No image or camera is created.
        rays=[]
        for u in range(721,1440,step):
            for v in range(407,810,step):
                direction=local(V((1,(u-720)*slope,(405-v)*slope))).normalized()
                _,_,idx,dist=glove.ray_cast(origin,direction)
                if idx is not None:rays.append((direction,names[idx],dist,v))
        coverage={}
        for name,(xyz,tris) in shells.items():
            shell=BVHTree.FromPolygons(xyz,tris,all_triangles=True)
            hit=[(zone,row) for d,zone,t,row in rays if shell.ray_cast(origin,d,t)[2] is None]
            if key_lift in ('3','5'):assert hit,(name,lift)
            zones={}
            for zone,row in hit:zones[zone]=zones.get(zone,0)+1
            coverage[name]=dict(first_row=min((row for zone,row in hit),default=810),samples=len(hit),zones=zones)
        counts=[e['samples'] for e in coverage.values()]
        tops=[e['first_row'] for e in coverage.values()]
        say(f"{side} pose={key_lift} n={depth:.2f} visible area ~{min(counts)*step*step}..{max(counts)*step*step}px, first rows {min(tops)}..{max(tops)}")
        report[key_lift]=coverage
    (out/(key+'-visibility.json')).write_text(json.dumps(report,indent=2))

def geometry_hash(sign):
    geometry=json.dumps([[list(mirrored(v,sign)) for v in verts],faces,weights,coats,uv],separators=(',',':'))
    return sha256(geometry.encode()).hexdigest()

def cover(a,b,c):
    center=(a+b+c)/3.
    radius=max((a-center).length_squared,(b-center).length_squared,(c-center).length_squared)**.5
    return center,radius,a,b,c

def separated(tree,cell,clearance,depth=0):
    # Every point on this triangle is inside this sphere. If shell geometry
    # touches the larger search sphere, split it instead of inferring a
    # surface clearance from samples at the vertices.
    center,radius,a,b,c=cell
    if tree.find_nearest(center,radius+clearance)[2] is None:return True
    if depth==8:return False
    ab=(a+b)*.5
    bc=(b+c)*.5
    ac=(a+c)*.5
    return all(separated(tree,cover(*child),clearance,depth+1) for child in
               ((a,ab,ac),(ab,b,bc),(ac,bc,c),(ab,bc,ac)))

def index_motion(shells):
    # Use the actual exported bind vertices and skin records in collector space.
    # FBX -> UE mirrors Y once for every vertex and the joint pivot. The rotation
    # below is then +Z in UE coordinates, not a local Blender bone roll.
    path=out/'SK_Glove_R.fbx'
    vs,fs=fbx(path)
    raw=path.read_bytes()
    manifest=json.loads((out/'SM_Glove_R.json').read_text())
    assert manifest['digest']==geometry_hash(1)
    assert (vs,fs)==fbx(out/'SM_Glove_R.fbx')
    assert max((V(a)-V(b)).length for a,b in zip(vs,verts))<.0001
    factors=[0.]*len(vs)
    for bone in ('index_02','index_03'):
        stream=raw.split(bone.encode()+b'\x00\x01SubDeformer',1)[1].split(b'DeformerL',1)[0]
        def values(key,fmt):
            start=stream.index(key+fmt)+len(key)+1
            n,packed,size=struct.unpack_from('<III',stream,start)
            data=stream[start+12:start+12+size]
            return struct.unpack('<'+str(n)+fmt.decode(),zlib.decompress(data) if packed else data)
        indices=values(b'Indexes',b'i')
        strength=values(b'Weights',b'd')
        # Transform maps mesh-local bind vertices into link space. Its
        # inverse gives the joint pivot with the FBX scene axis correction
        # canceled, even when TransformLink is rotated 180 degrees in world.
        from mathutils import Matrix
        transform=values(b'Transform',b'd')
        matrix=Matrix([transform[i:i+4] for i in range(0,16,4)]).transposed()
        x,y,z=matrix.inverted().translation
        head=V((x,-y,z))
        assert (head-links[bone][1]).length<.0001,(head,links[bone][1])
        if bone=='index_02':pivot=head
        else:assert links[bone][0]=='index_02'
        assert len(indices)==len(strength)>0
        for i,w in zip(indices,strength):
            factors[i]+=w
    assert max(abs(f-sum(w.get(k,0) for k in ('index_02','index_03'))) for f,w in zip(factors,weights))<.00001
    moving=[i for i,w in enumerate(factors) if w>0]
    tris=[f for f in fs if any(factors[i]>0 for i in f)]
    radius=max((V(vs[i])-pivot).xy.length*factors[i] for i in moving)
    say(f"Index pivot UE cm {list(pivot)}, moving vertices={len(moving)} triangles={len(tris)} radius={radius:.4f}")
    trees={k:BVHTree.FromPolygons(v,f,all_triangles=True) for k,(v,f) in shells.items()}
    results={}
    failures=[]
    # Between poses any vertex moves at most a 0.125 degree chord to
    # the closer end. Barycentric interpolation preserves that upper bound.
    chord=2*radius*sin(radians(.125*.5))
    floor=.10
    guard=floor+chord+.001
    # A triangle that sits directly on a shell must fail the margin test.
    item=next(iter(shells))
    xyz,triangles=shells[item]
    assert not separated(trees[item],cover(*(V(xyz[i]) for i in triangles[0])),guard)
    for angle in sorted([i*.25 for i in range(11)]+[.55]):
        posed=list(vs)
        c,s=cos(radians(angle)),sin(radians(angle))
        for i in moving:
            x,y,z=vs[i]
            a,b=x-pivot.x,y-pivot.y
            w=factors[i]
            posed[i]=(x+w*((c-1)*a-s*b),y+w*(s*a+(c-1)*b),z)
        shift=max((V(posed[i])-V(vs[i])).length for i in moving)
        assert abs(shift-2*radius*sin(radians(angle*.5)))<.00001
        if angle>0:
            tip=min(moving,key=lambda i:vs[i][1])
            assert posed[tip][0]>vs[tip][0], 'UE +Z opens the gripping fingertip toward +X'
        index=BVHTree.FromPolygons(posed,tris,all_triangles=True)
        samples={}
        vectors=[V(v) for v in posed]
        cells=[cover(vectors[a],vectors[b],vectors[c]) for a,b,c in tris]
        for name,shell in trees.items():
            pairs=index.overlap(shell)
            if pairs:failures.append((name,angle,len(pairs)))
            gap=min(shell.find_nearest(posed[i])[3] for i in moving)
            clear=all(separated(shell,cell,guard) for cell in cells)
            if not clear:failures.append((name,angle,'uncertified clearance'))
            samples[name]=dict(crossings=len(pairs),sample_cm=round(gap,6),clear=clear)
        nearest=min(samples,key=lambda k:samples[k]['sample_cm'])
        say(f"R +{angle:.2f}deg travel={shift:.5f}cm nearest sample={samples[nearest]['sample_cm']}cm {nearest} intersections={sum(d['crossings'] for d in samples.values())}")
        results[str(angle)]=dict(samples=samples,travel_cm=shift)
    say(f"Index sweep target={floor}cm, sample guard={guard:.6f}cm chord={chord:.6f}cm failures={len(failures)}")
    report=dict(clearance_cm=floor,chord_cm=chord,guard_cm=guard,bind=manifest['digest'],pivot_cm=list(pivot),axis='+Z',bones=['index_02','index_03'],
                moving_vertices=len(moving),moving_triangles=len(tris),failures=failures,poses=results)
    (out/'SK_Glove_R-motion.json').write_text(json.dumps(report,indent=2))
    assert len(shells)==36 and len(results)==12 and not failures,failures[:5]

def main():
    bpy.context.preferences.filepaths.save_version=0
    shells=read_shells()
    body()
    say(f"shells={len(shells)} links={len(links)}")
    if motion_only:
        index_motion(shells)
        say("HAND ready")
        return
    errors=[]
    for sign,side in [(1,'R'),(-1,'L')]:
        if audit_only:
            audit(shells,sign,side)
            continue
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.preferences.filepaths.save_version=0
        name='SM_Glove_'+side
        ob=mesh_object(sign,name)
        save_fbx(name)
        errors.extend(validate_bind(shells,sign,name))
        flex=rig(ob,sign,side)
        save_fbx('SK_Glove_'+side,True)
        bpy.ops.wm.save_as_mainfile(filepath=str(out/('Glove_'+side+'.blend')))
        report=dict(name=name,estimates=project(*fbx(out/(name+'.fbx')),sign),materials=paints,cm=list(ob.dimensions),triangles=len(faces),
            digest=geometry_hash(sign),flex=flex,
            bounds=[[min(mirrored(v,sign)[i] for v in verts),max(mirrored(v,sign)[i] for v in verts)] for i in range(3)],
            joints={k:dict(parent=p,start=list(mirrored(a,sign)),end=list(mirrored(b,sign))) for k,(p,a,b) in links.items()})
        (out/(name+'.json')).write_text(json.dumps(report,indent=2))
    if errors:raise RuntimeError("Unresolved collector contact")
    say("HAND ready")

if __name__ == '__main__':
    try:
        main()
    except Exception:
        say(traceback.format_exc())
        raise
