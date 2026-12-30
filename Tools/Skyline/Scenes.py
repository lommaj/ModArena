"""ModArena 1.5.5. Import the live geometry exchange in centimetres.
Only the new non-blocking architecture is exported to Unreal."""
import bpy, bmesh, csv, importlib.util, json, os, random
from math import *
from types import SimpleNamespace
from mathutils import Vector as V, Quaternion as Q, Matrix
from pathlib import Path
PASSES_DIR=Path(__file__).with_name('Passes')
CLASSIC_SHELLS=frozenset({
    'SM_SC_2Fort','SM_SC_Badlands','SM_SC_CampingGrounds','SM_SC_Deck16',
    'SM_SC_Dustbowl','SM_SC_DustII','SM_SC_FacingWorlds','SM_SC_Inferno',
    'SM_SC_LongestYard','SM_SC_Morpheus','SM_SC_Nuke','SM_SC_Office',
    'SM_SC_SpaceCTF','SM_SC_Well',
})
_WALL_SEAMS=None
def _load_wall_seams():
    global _WALL_SEAMS
    if _WALL_SEAMS is None:
        import runpy
        _WALL_SEAMS=runpy.run_path(str(Path(__file__).with_name('WallSeams.py')))
    return _WALL_SEAMS
def _row_bounds(src_rows,pad=0.0):
    """Build conservative world-space AABBs for playable decks, walls, spawns, and pads."""
    boxes=[]
    for row in src_rows:
        kind,solid,x,y,z,w,d,h=row[:8]
        if kind=='Lamp':continue
        if not solid and kind not in ('Spawn','Lift'):continue
        qx,qy,qz=row[8:11] if len(row)>=11 else (0.0,0.0,0.0)
        if abs(qx)+abs(qy)+abs(qz)>1e-4:
            span=hypot(w,d)
            hx=hy=max(span,120.0)*.5+pad
        else:
            hx=max(abs(w),120.0)*.5+pad
            hy=max(abs(d),120.0)*.5+pad
        hz=max(abs(h),220.0)*.5+pad
        boxes.append((x-hx,x+hx,y-hy,y+hy,z-hz,z+hz))
    return boxes
def _box_overlaps(a,b):
    return (a[0]<b[1] and a[1]>b[0] and
            a[2]<b[3] and a[3]>b[2] and
            a[4]<b[5] and a[5]>b[4])
def _asteroid_box(x,y,z,r):
    """Conservative AABB for a 6-sided tapered orbital rock tube."""
    r_tip=r*.31
    return (
        min(x-r,x+.29*r-r_tip),max(x+r,x+.29*r+r_tip),
        min(y-r,y+.24*r-r_tip),max(y+r,y+.24*r+r_tip),
        z-r*1.42-r*.2,z+r*.2,
    )
def _can_bevel_edge(e,bev):
    """Guard bevels against thin mullions, panels, and sliver faces that collapse."""
    if not e.is_manifold or len(e.link_faces)!=2:return False
    if e.calc_face_angle()<=.68 or e.calc_length()<=bev*2.5:return False
    min_adj=bev*2.5
    min_area=bev*bev*2.0
    for f in e.link_faces:
        if f.calc_area()<min_area:return False
        if any(fe.calc_length()<min_adj for fe in f.edges):return False
    return True
bpy.ops.wm.read_factory_settings(use_empty=True)
out=Path(os.environ['MA_ATELIER'])
(out/'FBX').mkdir(exist_ok=True)
palette={}
def color(name,rgb,metal=.12,rough=.52,emit=0):
    palette[name]=[*rgb,metal,rough,emit]
    mat=bpy.data.materials.new(name)
    mat.diffuse_color=(*rgb,1)
    mat.use_nodes=True
    p=mat.node_tree.nodes.get('Principled BSDF').inputs
    for k,v in [('Base Color',(*rgb,1)),('Roughness',rough),('Metallic',metal),('Emission Color',(*rgb,1)),('Emission Strength',emit)]:
        p[k].default_value=v
color('Basalt',(.047,.06,.089),.54,.38)
color('Titanium',(.26,.324,.40),.66,.32)
color('Bone',(.75,.735,.62),.26,.33)
color('Brass',(.68,.325,.094),.69,.34)
color('Oxide',(.36,.096,.045),.26,.49)
color('Stone',(.32,.27,.223),.06,.8)
color('Lime',(.78,.57,.34),.04,.83)
color('Slate',(.075,.154,.18),.14,.61)
color('Glass',(.038,.099,.16),.37,.19,.25)
color('Pine',(.042,.124,.056),0,.84)
for k,c,e in [('Signal',(.055,.83,1),5),('BlueArc',(.05,.52,1),3),('Rose', (1,.073,.036),3),('Sunset',(1,.385,.075),3),('Halo',(1,.87,.6),4),('Ice',(.43,.8,1),3),('Orchid',(.48,.18,1),3),('Windows',(.98,.62,.32),1.35),('Vault',(.26,.62,.91),1.65)]:
    color(k,c,.04,.29,e)
# Standalone export slots mapping directly to existing 2K matte textured Nanite materials in UE5 (M_SC_Talus, M_SC_Sienna)
for _mk,_mc in (('Talus',(.38,.31,.24)),('Sienna',(.48,.24,.15))):
    color(_mk,_mc,0.0,0.95)
manifest={'palette':palette,'meshes':{}}
def scene(name):
    s=bpy.data.scenes.new(name)
    bpy.context.window.scene=s
    s.unit_settings.system='METRIC'
    s.unit_settings.scale_length=.01
    s.render.resolution_x,s.render.resolution_y=1280,720
    s.world=bpy.data.worlds.new(name)
    s.world.color=(.21,.28,.37)
    return s
def link(name,data):
    o=bpy.data.objects.new(name,data)
    bpy.context.scene.collection.objects.link(o)
    return o
def mirror(p):return V((p[0],-p[1],p[2]))
def mesh(name,bev=0,fbx=True,sky=False):
    m=bpy.data.meshes.new(name)
    m.from_pydata(verts,[],faces)
    keys=list(dict.fromkeys(cols))
    for k in keys:m.materials.append(bpy.data.materials[k])
    m.polygons.foreach_set('material_index',[keys.index(k) for k in cols])
    o=link(name,m)
    is_shell=name in CLASSIC_SHELLS
    is_open_sheet=name in ('SM_SC_FortCanal','SM_SC_FortSteam')
    if not sky:
        bm=bmesh.new()
        bm.from_mesh(m)
        bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
        if bev:
            edges=[e for e in bm.edges if _can_bevel_edge(e,bev)]
            if edges:
                bmesh.ops.bevel(bm,geom=edges,offset=bev,segments=3 if name.endswith('Launch') else 2,clamp_overlap=True,profile=.5,affect='EDGES')
        if name in ('SM_SC_Riad','SM_SC_FacingWorlds','SM_SC_2Fort','SM_SC_FortCanal','SM_SC_Well','SM_SC_Badlands','SM_SC_Dustbowl','SM_SC_Launch','SM_SC_LongestYard','SM_SC_CampingGrounds','SM_SC_Deck16','SM_SC_Inferno','SM_SC_Nuke','SM_SC_Office','SM_SC_Morpheus','SM_SC_MorpheusFan') or name.startswith('SM_SC_Loose') or name in ('Step-through scooter','Citrus handcart','Tea tray and poufs'):
            # Smooth rolled and turned surfaces, keeping hard breaks at rims/ledges.
            _ang_lim=0.55 if name=='SM_SC_Launch' else 0.62 if name in ('SM_SC_Well','SM_SC_Badlands','SM_SC_Dustbowl') else 0.65 if name in ('SM_SC_LongestYard','SM_SC_CampingGrounds','SM_SC_Deck16','SM_SC_Inferno','SM_SC_Nuke','SM_SC_Office','SM_SC_Morpheus','SM_SC_MorpheusFan') else 0.88
            bm.normal_update()
            for f in bm.faces:f.smooth=True
            for edge in bm.edges:
                edge.smooth=edge.is_manifold and edge.calc_face_angle()<_ang_lim
        if name=='SM_SC_DustII':
            # Tiny bevel slivers at the tips of the dome finials upset tangent generation.
            bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.125)
            bmesh.ops.triangulate(bm,faces=list(bm.faces))
            bmesh.ops.dissolve_degenerate(bm,edges=list(bm.edges),dist=.035)
            bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
        elif is_shell and name not in ('SM_SC_2Fort','SM_SC_FacingWorlds'):
            # Micro-weld exact duplicates, triangulate, strip degenerate slivers,
            # and enforce consistent outward winding on the other 11 classic shells.
            bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.001)
            bmesh.ops.triangulate(bm,faces=list(bm.faces))
            bmesh.ops.dissolve_degenerate(bm,edges=list(bm.edges),dist=.01)
            slivers=[f for f in bm.faces if f.is_valid and (f.calc_area()<1e-4 or 2*f.calc_area()<.01*max((e.calc_length() for e in f.edges),default=0.0))]
            if slivers:
                bmesh.ops.delete(bm,geom=slivers,context='FACES')
            bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
        elif not is_open_sheet and name not in ('SM_SC_Riad','SM_SC_2Fort','SM_SC_FacingWorlds'):
            bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>3])
            bmesh.ops.dissolve_degenerate(bm,edges=list(bm.edges),dist=.01)
            bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
        bm.to_mesh(m)
        bm.free()
        m.update()
    seams=None
    if is_shell or name in ('SM_SC_Riad','SM_SC_Launch'):
        seams=_load_wall_seams()
        seams['resolve'](m,bpy.data.meshes['SM_SC_Riad'] if name=='SM_SC_DustII' else None,
                         cloth_uv=wool_coords if name in ('SM_SC_Riad','SM_SC_DustII') else None)
    if is_shell and name!='SM_SC_DustII':
        # Triangulate curved sign caps / bevel seams before assigning planar UVs
        # and discard submillimetre slivers that collapse Unreal tangent calculation.
        bm=bmesh.new()
        bm.from_mesh(m)
        bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>3])
        tiny=[f for f in bm.faces if 2*f.calc_area()<.036*max((e.calc_length() for e in f.edges),default=0.0)]
        if tiny or name in ('SM_SC_2Fort','SM_SC_FacingWorlds'):
            print(name,'thin fragments',len(tiny),flush=True)
        if tiny:
            bmesh.ops.delete(bm,geom=tiny,context='FACES')
        bm.to_mesh(m)
        bm.free()
        m.update()
    if fbx:
        uv=m.uv_layers.new()
        values=[]
        for f in m.polygons:
            axis=max(range(3),key=lambda i:abs(f.normal[i]))
            for idx in f.vertices:
                v=m.vertices[idx].co
                if sky:
                    u=.5+atan2(-v.y,v.x)/tau
                    if abs(v.x)+abs(v.y)<.01:u=.5+atan2(-f.center.y,f.center.x)/tau
                    if f.center.x<0 and abs(v.y)<.01:u=1 if f.center.y<0 else 0
                    values.extend([u,.5+asin(max(-1,min(1,v.normalized().z)))/pi])
                elif name in ('SM_SC_2Fort','SM_SC_FacingWorlds','SM_SC_FaceDust','SM_SC_FaceBelt','SM_SC_FortFan','SM_SC_FortCanal'):
                    repeat=night_scale.get(keys[f.material_index],170)
                    # Preserve the same moving normal field through the steep
                    # chute. Dominant-axis unwrap would cut two seams per spill.
                    a,b=(0,1) if name=='SM_SC_FortCanal' else ((1,2),(0,2),(0,1))[axis]
                    values.extend([v[a]/repeat,v[b]/repeat])
                elif name=='SM_SC_FortSteam':values.extend(steam_uv[tuple(v)])
                elif keys[f.material_index]=='Wool':
                    values.extend(wool_coords[tuple(v)])
                elif keys[f.material_index] in ('Faience','Peel'):
                    values.extend(ceramic_uv(name,v,f.center,axis))
                elif name in ('SM_SC_DustII','SM_SC_Riad') or name.startswith('SM_SC_Loose'):
                    key=keys[f.material_index]
                    size=weaves.get(key,scan_info.get(key,('',170))[1])
                    a,b=((1,2),(0,2),(0,1))[axis]
                    values.extend([v[a]/size,v[b]/size])
                elif keys[f.material_index] in ('Keel','Rainstone','Ceramica','Regolith','Talus','Sienna','Crust','Limewash','Packing','BluePine','Flax','BR_WetDeck','BR_Facade'):
                    _pbr_sc={'Keel':220,'Rainstone':260,'Ceramica':220,'Regolith':320,'Talus':460,'Sienna':420,'Crust':360,'Limewash':260,'Packing':180,'BluePine':200,'Flax':180,'BR_WetDeck':340,'BR_Facade':380}[keys[f.material_index]]
                    a,b=((1,2),(0,2),(0,1))[axis]
                    values.extend([v[a]/_pbr_sc,v[b]/_pbr_sc])
                else:values.extend([v[(axis+1)%3]/170,v[(axis+2)%3]/170])
        if values:
            if not all(isfinite(c) for c in values):
                values=[c if isfinite(c) else 0.0 for c in values]
            uv.data.foreach_set('uv',values)
        bpy.ops.object.select_all(action='DESELECT')
        o.select_set(True)
        bpy.context.view_layer.objects.active=o
        def write():
            bpy.ops.export_scene.fbx(filepath=str(out/'FBX'/(name+'.fbx')),use_selection=True,apply_unit_scale=True,
                mesh_smooth_type='FACE',axis_forward='-Y',axis_up='Z',add_leaf_bones=False,bake_anim=False,
                use_triangles=True,use_tspace=is_shell or name in ('SM_SC_Riad','SM_SC_Launch'))
        if name in ('SM_SC_Riad','SM_SC_2Fort','SM_SC_FacingWorlds'):seams['export_street'](write)
        else:write()
        manifest['meshes'][name]=[keys,len(m.loop_triangles)]
    clear()
    return o
def clear():
    global verts,faces,cols
    verts,faces,cols=[],[],[]
clear()
def poly(points,fs,mat):
    n=len(verts)
    verts.extend(mirror(v) for v in points)
    faces.extend(tuple(i+n for i in f) for f in fs)
    cols.extend([mat]*len(fs))
def prism(bottom,top,m):
    n=len(bottom)
    poly(bottom+top,[tuple(reversed(range(n))),tuple(range(n,2*n))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)],m)
def box(at,d,m='Basalt',yaw=0,q=None):
    p=V(at)
    a,b,c=[x*.5 for x in d]
    rot=q if q is not None else Q((0,0,1),yaw)
    prism(*[[p+rot@V((x,y,z)) for x,y in ((-a,-b),(a,-b),(a,b),(-a,b))] for z in (-c,c)],m)
def beam(a,b,w,h,m):
    v=V(b)-V(a)
    box(V(a)+.5*v,(v.length,w,h),m,q=v.to_track_quat('X','Z'))
def tube(a,b,r,m,n=18,r2=None):
    v=V(b)-V(a)
    rot=v.to_track_quat('Z','Y')
    ring=[rot@V((cos(tau*i/n),sin(tau*i/n),0)) for i in range(n)]
    prism([V(a)+r*u for u in ring],[V(b)+(r if r2 is None else r2)*u for u in ring],m)
def hollow_tube(a,b,r,m,n=48,r2=None,wall=42.0,cap_bottom=False,cap_top=False):
    """Open thick-walled tapered shell with optional bottom/top annular rims."""
    v=V(b)-V(a)
    rot=v.to_track_quat('Z','Y')
    r_top=r if r2 is None else r2
    ri_bot=max(4.0,r-wall)
    ri_top=max(4.0,r_top-wall)
    ring=[rot@V((cos(tau*i/n),sin(tau*i/n),0)) for i in range(n)]
    pts=(
        [V(a)+r*u for u in ring]
        +[V(b)+r_top*u for u in ring]
        +[V(a)+ri_bot*u for u in ring]
        +[V(b)+ri_top*u for u in ring]
    )
    fs=[]
    for i in range(n):
        j=(i+1)%n
        # Outer wall (CCW outward)
        fs.append((i,j,n+j,n+i))
        # Inner wall (CW viewed from outside -> normal inward)
        fs.append((2*n+j,2*n+i,3*n+i,3*n+j))
        if cap_bottom:
            fs.append((j,i,2*n+i,2*n+j))
        if cap_top:
            fs.append((n+i,n+j,3*n+j,3*n+i))
    poly(pts,fs,m)
def arc(at,r,w,h,m,start=0,end=tau,n=64,axis='Z'):
    # Hollow bent extrusion with a constant rectangular cross section.
    def pt(a,t,d):
        x,y=t*cos(a),t*sin(a)
        return V(at)+V((x,y,d) if axis=='Z' else (x,d,y) if axis=='Y' else (d,x,y))
    f=[]
    closed=abs(end-start-tau)<1e-4
    pts=[pt(start+(end-start)*i/n,r+s*w*.5,h*d*.5) for i in range(n+int(not closed)) for s,d in [(-1,-1),(1,-1),(1,1),(-1,1)]]
    for i in range(n):
        a,b=i*4,((i+1)*4)%len(pts)
        for j in range(4):
            k=(j+1)%4
            f.append((a+j,a+k,b+k,b+j))
    if not closed:f.extend([(3,2,1,0),tuple(range(n*4,n*4+4))])
    poly(pts,f,m)
def polar(t,r,z):return (r*cos(t),r*sin(t),z)
s=scene('00 • Launch assembly')
# Physically seated, non-coplanar Z-tiers (0.08-0.25 cm embed; zero hover gaps, zero Z-fighting).
tube((0,0,-4.5),(0,0,1.60),100,'Basalt',96,96.5)
arc((0,0,1.90),95.5,3.0,0.90,'Titanium',n=96)
arc((0,0,2.05),89.5,2.0,1.10,'Brass',n=96)
tube((0,0,0.0),(0,0,2.30),66.0,'Titanium',96)
tube((0,0,2.15),(0,0,2.95),58.0,'Basalt',96)
arc((0,0,2.60),63.7,3.0,0.90,'Signal',n=96)
arc((0,0,3.15),56.9,1.4,0.80,'Titanium',n=96)
for i in range(12):
    t=i*tau/12
    arc((0,0,2.75),77.75,20.5,2.80,'Titanium',t-.225,t+.225,12)
    arc((0,0,3.55),90.0,3.6,2.10,'Signal',t-.175,t+.175,10)
    arc((0,0,4.35),77.5,8.0,0.68,'Basalt',t-.162,t+.162,10)
    for j in range(-3,4):
        a=t+.044*j
        box(polar(a,77.5,4.90),(6.0,1.6,0.72),'Brass' if j==0 else 'Titanium',a+.24)
    for a in (t-.198,t+.198):
        tube(polar(a,84.6,4.05),polar(a,84.6,5.08),2.05,'Basalt',6)
        tube(polar(a,84.6,5.00),polar(a,84.6,5.42),1.15,'Bone',6)
# Single solid V-chevron polygons embedded cleanly into inner Basalt dish (zero crossing wedges).
for tip_x,half_w,back_dx,thick in [(-8.0,27.0,18.0,8.5),(15.0,34.0,20.0,9.5),(38.0,24.0,16.0,8.5)]:
    pts_2d=[
        (tip_x,0.0),
        (tip_x-back_dx,half_w),
        (tip_x-back_dx-thick,half_w),
        (tip_x-thick*1.15,0.0),
        (tip_x-back_dx-thick,-half_w),
        (tip_x-back_dx,-half_w),
    ]
    prism([(px,py,2.82) for px,py in pts_2d],[(px,py,3.92) for px,py in pts_2d],'Signal')
for sign in [-1,1]:
    for x in range(-16,17,8):
        box((x,sign*43.5,3.18),(4.0,6.5,0.88),'Bone')
launch=mesh('SM_SC_Launch',.24)
# Sky uses a continuous UV sphere, with a duplicated meridian in UV space.
N=192
for j in range(97):
    a=pi*(j/96-.5)
    for i in range(N):verts.append(mirror(polar(tau*i/N,80000*cos(a),80000*sin(a))))
for j in range(96):
    for i in range(N):
        u=j*N+i
        v=j*N+(i+1)%N
        faces.append((u,v,v+N,u+N) if 0<j<95 else ((u,v+N,u+N) if j==0 else (u,v,v+N)))
        cols.append('Glass')
sky=mesh('SM_SC_Horizon',sky=True)
sky.hide_set(True)
sky.hide_render=True

def platform(x,y,z,l,d,c):
    for a,b,angle in [(l,d,0),(d,l,pi/2)]:
        for sign in [-1,1]:
            def place(u,v,h,size,m):
                v*=sign
                box((x+cos(angle)*u-sin(angle)*v,y+sin(angle)*u+cos(angle)*v,z+h),size,m,angle)
            count=max(2,round(a/205))
            w=a/count
            for i in range(count):
                t=(i+.5)*w-a*.5
                place(t,b/2-10,-53,(w-5,34,70),'Titanium')
                place(t,b/2+8,-46,(w-19,6,41),'Basalt')
                place(t,b/2+12,-47,(w*.56,4,6),c)
                place(t,b/2-30,.6,(w-6,47,1.6),'Basalt')
                place(t,b/2-31,1.4,(w-13,39,1.2),'Titanium')
                place(t,b/2-60,.51,(w-12,3,1.1),'Bone')
                for j in range(-2,3):
                    place(t+j*11,b/2-30,2,(6,19,1.35),c if j==0 else 'Basalt')
            place(0,b/2-24,-91,(a-43,35,13),'Brass')
    if name=='Morpheus':return
    r=min(l,d)*.35
    tube((x,y,z-155),(x,y,z-52),r*.84,'Basalt',32,r*1.28)
    for j in range(12):
        t=j*pi/6
        arc((x,y,z-143),r*.88,23,48,'Titanium',t-.236,t+.236,6)
    for k in range(3):arc((x,y,z-171-k*7),r*(.9-.22*k),13,9,c)

def spire(x,y,z,w,h,c):
    for i in range(3):
        base=z+h*i*.22
        a=w*(1-.18*i)
        b=base+h*(1-.31*i)
        box((x,y,(base+b)/2),(a,a,b-base),'Glass')
        for s in (-1,1):
            for t in (-1,1):
                box((x+a*.47*s,y+a*.47*t,(base+b)/2),(a*.11,a*.11,b-base+50),'Titanium')
        for j in range(1,6):
            box((x,y,base+j*(b-base)/6),(a+4,a+4,12),c if j==5 else 'Vault')
    tube((x,y,z+h),(x,y,z+h*1.32),w*.066,'Titanium',8,4)
    tube((x,y,z+h*1.28),(x,y,z+h*1.33),7,c,8)
def orbital():
    for k,solid,x,y,z,w,d,h,*_ in rows:
        if solid and h==36:
            c=('Rose' if x<0 else 'BlueArc') if abs(x)>1300 else ('Sunset' if y>0 else 'Orchid')
            platform(x,y,z+18,w,d,c)
    if name=='Morpheus':
        for x in [-1460,0,1460]:
            for side in (-1,1):
                for j in range(-2,3):
                    box((x+side*446,230*j,-1000),(24,24,2030),'Titanium')
                for j in range(-1,2):
                    box((x+326*j,side*629,-1000),(25,19,2030),'Titanium')
                for j in range(8):
                    for k in range(-4,5):
                        box((x+side*441,123*k,-1830+j*210),(8,90,117),rng.choice(['Glass','Glass','Vault','Windows']))
        for i in range(42):
            t=i*2.4
            x,y,z=polar(t,rng.uniform(3100,9900),-4300)
            spire(x,y,z,rng.uniform(295,880),rng.uniform(2450,5030),rng.choice(['Rose','Orchid','BlueArc']))
    if name in ('SpaceCTF','LongestYard'):
        for s in [-1,1]:
            for radius,m in [(1040,'Basalt'),(964,'Titanium'),(938,('Rose' if s<0 else 'BlueArc') if name=='SpaceCTF' else 'Sunset')]:
                arc((s*4300,0,56),radius,34 if m!='Basalt' else 110,98,m,axis='X',n=96)
            for i in range(18):
                a=tau*i/18
                arc((s*4300,0,56),1070,98,176,'Titanium',a-.134,a+.134,9,'X')
                arc((s*4300,0,56),1140,32,58,'Ice',a-.045,a+.045,6,'X')
        protected=_row_bounds(rows,pad=600.0)
        if protected:
            union_box=(
                min(b[0] for b in protected)-200.0,max(b[1] for b in protected)+200.0,
                min(b[2] for b in protected)-200.0,max(b[3] for b in protected)+200.0,
                min(b[4] for b in protected),max(b[5] for b in protected)+400.0,
            )
            protected.append(union_box)
        for s in [-1,1]:
            protected.append((s*4300-180,s*4300+180,-1300,1300,56-1300,56+1300))
        placed=0
        skipped=0
        for i in range(80):
            r=rng.uniform(54,510)
            chosen=None
            for attempt in range(64):
                theta=i*2.4+attempt*.61803398875
                rad=rng.uniform(4400+attempt*40,14600+attempt*40)
                x,y,z=polar(theta,rad,rng.uniform(-4800,970))
                cand=_asteroid_box(x,y,z,r)
                if not any(_box_overlaps(cand,b) for b in protected):
                    chosen=(x,y,z)
                    break
            if chosen is None:
                skipped+=1
                continue
            x,y,z=chosen
            tube((x,y,z),(x+.29*r,y+.24*r,z-r*1.42),r,'Stone' if i%3 else 'Slate',6,r*.31)
            placed+=1
        if skipped:
            print(name,'orbital rocks placed',placed,'skipped for deck clearance',skipped,flush=True)

def chamber():
    gothic=name=='CampingGrounds'
    w,d,h=(1476,1276,916) if gothic else (1676,1476,1036)
    m='Brass' if gothic else 'Oxide'
    for s in (-1,1):
        for j in range(-2,3):
            y=j*(d*.39)
            x=s*(w-9)
            if gothic:
                for t in (-1,1):
                    box((x,y+t*157,426),(30,36,844),'Stone')
                    box((x-s*17,y+t*157,476),(12,8,718),m)
                for i in range(-4,5):
                    ht=310+sqrt(136**2-(i*30)**2)
                    box((x,y+i*30,408+ht/2),(15,25,ht),'Vault' if i%2 else 'Windows')
                for radius,mat in [(143,'Brass'),(162,'Stone'),(182,'Brass')]:
                    arc((x,y,718),radius,14,37,mat,0,pi,44,'X')
                for radius,mat in [(77,'Brass'),(54,'Halo')]:
                    arc((x-20*s,y,701),radius,9,6,mat,axis='X')
            else:
                # Stator with a recessed bank of swept blades.
                tube((x,y,715),(x-s*12,y,715),185,'Basalt',48)
                for i in range(11):
                    a=i*tau/11
                    beam((x-s*26,y+42*cos(a),715+42*sin(a)),(x-s*26,y+169*cos(a+.31),715+169*sin(a+.31)),21,45,'Titanium')
                tube((x-s*20,y,715),(x-s*58,y,715),46,'Oxide',24,31)
                for r,mat in [(186,'Oxide'),(171,'Sunset'),(73,'Titanium')]:
                    arc((x-48*s,y,715),r,10,24,mat,axis='X')
                for k in range(-4,5):
                    span=sqrt(170**2-(k*35)**2)
                    box((x-s*65,y+k*35,715),(8,6,span*2),'Basalt')
            if s==1:
                box((0,y,h-19),(2*w,38,43),'Stone' if gothic else 'Titanium')
                box((0,y,h-43),(2*w,11,6),m)
        for i in range(-4,5):
            x=i*w*.218
            box((x,s*(d-7),h*.5),(38,26,h),'Stone' if gothic else 'Titanium')
            box((x,s*(d-20),h*.51),(12,6,h*.97),m)
            if not gothic:
                box((x,s*(d-24),800),(30,9,190),'Ice')
        if not gothic:
            for i in range(3):
                x=s*(890+i*118)
                tube((x,-d,939),(x,d,939),47,m if i==1 else 'Titanium',24)
                for j in range(-5,6):
                    tube((x,j*260,939),(x,j*260+23,939),55,'Basalt',24)
            for j in range(-11,12):
                box((s*612,48*j,1.2),(24,31,3),'Brass' if j%2 else 'Basalt')
        else:
            for t in [-1,1]:
                x,y=520*s,540*t
                for z,r in [(46,91),(91,83),(726,88),(780,96),(828,116)]:
                    tube((x,y,z),(x,y,z+35),r,'Stone',8,r+8)
                    arc((x,y,z),r,6,9,'Brass',n=8)
                for v in [-1,1]:
                    box((x+v*63,y,425),(9,24,573),'Brass')
                    box((x,y+v*63,425),(24,9,573),'Brass')
                beam((x,y,703),(0,0,901),42,53,'Stone')
    for r,mat in [(388,m),(364,'Halo'),(316,'Titanium'),(242,'Vault'),(145,m),(95,'Halo')]:
        arc((0,0,h-87),r,16,24,mat,n=96)
    for i in range(24):
        a=i*tau/24
        beam(polar(a,103,h-88),polar(a,382,h-89),12,18,m)
        if i%3==0:
            tube(polar(a,377,h-100),polar(a,377,h),7,'Titanium')
            tube(polar(a,377,h-160),polar(a,377,h-105),14,'Halo',8,24)
def dome(x,y,z,r,mat):
    n=48
    rings=14
    pts=[]
    for j in range(rings+1):
        a=j*pi/(2*rings)
        rr=max(0.5,r*cos(a))
        zz=z+r*sin(a)
        for i in range(n):
            t=tau*i/n
            pts.append((x+rr*cos(t),y+rr*sin(t),zz))
    fs=[tuple(reversed(range(n)))]
    for j in range(rings):
        for i in range(n):
            ni=(i+1)%n
            fs.append((j*n+i,j*n+ni,(j+1)*n+ni,(j+1)*n+i))
    fs.append(tuple(range(rings*n,rings*n+n)))
    poly(pts,fs,mat)
    tube((x,y,z+r-4),(x,y,z+r+117),11,'Brass',12,2)
    arc((x,y,z),r,13,24,'Brass')
scan_info=json.loads(Path(__file__).with_name('Riad.json').read_text())
exec(Path(__file__).with_name('Riad.py').read_text(encoding='utf-8'),globals())

def district():
    w,d,h={'DustII':(4700,3500,700),'Inferno':(2580,1880,540),'Nuke':(2480,1780,720),'Office':(2380,1680,520)}[name]
    old=name in ['Inferno','DustII']
    dust=name=='DustII'
    plant=name=='Nuke'
    for side in (-1,1):
        for axis,length,off in [(0,w,d),(1,d,w)]:
            def coord(u,v,z):return (u,(off+v)*side,z) if not axis else ((off+v)*side,u,z)
            def panel(u,v,z,a,b,c,m):box(coord(u,v,z),(a,b,c),m,axis*pi/2)
            for i in range(-3,4):
                u=i*length*.3
                a=length*.3
                c=rng.choice(['Stone','Bone','Lime','Oxide']) if old else 'Titanium' if plant else 'Glass'
                height=h+rng.choice([340,740,1030])
                panel(u,510,height*.5,a-12,690,height,c)
                panel(u,495,height+12,a+15,748,28,'Stone' if old else 'Basalt')
                panel(u,495,height+32,a+10,746,12,'Oxide' if old else 'Bone')
                if old:
                    for j in [-1,0,1]:
                        for z in range(h+132,height-74,326):
                            t=u+j*a*.276
                            panel(t,146,z,114,31,181,'Basalt')
                            panel(t,126,z,93,12,160,rng.choice(['Glass','Glass','Windows']))
                            for e in [-1,1]:
                                panel(t+e*81,123,z,44,14,178,'Slate' if dust else 'Pine')
                            panel(t,121,z-97,232,63,15,'Bone')
                            panel(t,114,z,8,8,171,'Bone')
                    if dust and (i+axis)%3==1:dome(*coord(u,480,height+46),a*.39,'Slate' if i%2 else 'Lime')
                    if not dust:
                        # Seal pitched roof triangular gables along +/-u matching wall panel width (a-12).
                        gh=192
                        gw=a-14
                        for end_s in (-1,1):
                            u_out=u+end_s*(gw*.5)
                            u_in=u+end_s*(gw*.5-36)
                            if u_out<u_in:
                                u_lo,u_hi=u_out,u_in
                            else:
                                u_lo,u_hi=u_in,u_out
                            gable_bot=[coord(u_lo,495-344,height+18),coord(u_lo,495+344,height+18),coord(u_lo,495,height+gh)]
                            gable_top=[coord(u_hi,495-344,height+18),coord(u_hi,495+344,height+18),coord(u_hi,495,height+gh)]
                            prism(gable_bot,gable_top,c)
                        for e in [-1,1]:
                            for j in range(25):
                                v=u+(j-12)*a/25
                                tube(coord(v,495,height+195),coord(v,495+e*402,height+39),a/48,'Oxide',8)
                        if i%2:
                            x,y,_=coord(u+305,130,0)
                            tube((x,y,h-10),(x,y,height+287),89,'Pine',14,9)
                else:
                    for z in range(h+80,height-30,185):
                        panel(u,152,z,a-29,16,128,'Glass')
                        for j in range(-3,4):
                            panel(u+j*a/8,137,z,a/8-13,8,106,rng.choice(['Glass','Glass','Vault','Windows']))
                        panel(u,128,z-71,a,48,15,'Bone')
                # Continue the facades down onto the playable boundary.
                panel(u,-5,h-22,a-5,23,38,'Brass' if dust else 'Oxide' if old else 'Bone')
                for j in [-1,1]:
                    t=u+j*a*.234
                    panel(t,-3,h-186,207,16,224,'Stone' if old else 'Titanium')
                    panel(t,-12,h-184,181,9,199,'Glass')
                    for n in range(-2,3):
                        panel(t+n*35,-18,h-184,5,9,204,'Brass' if old else 'Bone')
                    panel(t,-23,h-295,229,45,23,'Lime' if old else 'Basalt')
                    if old:
                        for n in range(-5,6):
                            beam(coord(t+n*21,-12,h-66),coord(t+n*21,-78,h-105),20,9,'Bone' if n%2 else 'Slate' if dust else 'Oxide')
                    else:panel(t,-21,h-74,169,15,9,'Ice')
            if old:
                for j in range(-2,3):
                    for n in range(12):
                        def line(i):return coord((j+i/12)*length*.4,-85,h+47-125*sin(i*pi/12))
                        tube(line(n),line(n+1),3,'Basalt',6)
                        if n%2:tube(line(n),V(line(n))-V((0,0,17)),7,'Halo',8)
        if plant:
            x,y=side*3900,side*1890
            for j in range(16):
                def rad(i):return 575+.0052*(i-11)**2*920
                hollow_tube((x,y,j*187),(x,y,(j+1)*187),rad(j),'Oxide' if j in [12,14] else 'Stone',48,rad(j+1),
                            wall=48.0,cap_bottom=(j==0),cap_top=(j==15))
            for t in range(3):
                x=side*(1190+t*280)
                tube((x,y*2,0),(x,y*2,2050),119,'Titanium',24,65)
                for z in range(1650,2030,125):tube((x,y*2,z),(x,y*2,z+66),77,'Oxide',24)
        if not old and not plant:
            for i in range(11):spire(rng.uniform(-5000,5000),side*rng.uniform(3200,5700),-250,595,rng.uniform(1500,4100),'Ice')
    # Seal the 4 perimeter corners where orthogonal district wings meet.
    corner_h=h+740
    for sx in (-1,1):
        for sy in (-1,1):
            cx,cy=sx*(w+490),sy*(d+490)
            box((cx,cy,corner_h*.5),(740,740,corner_h),'Stone' if old else 'Titanium' if plant else 'Glass')
            box((cx,cy,corner_h+14),(780,780,28),'Stone' if old else 'Basalt')
            box((cx,cy,corner_h+34),(770,770,12),'Oxide' if old else 'Bone')
    # Architectural joints on the existing large concrete or plaster walls.
    for k,solid,x,y,z,l,b,t,*_ in rows:
        if not solid or t<270 or max(l,b)>3400 or min(l,b)>300:continue
        if dust and (k in ("Crate","Gate") or z-t/2>200):continue
        # Offset top cap proud of proxy wall top (z+t/2) to eliminate coplanar Z-fighting.
        for dz,height in [(-t/2+18,36),(t/2+2,24)]:
            box((x,y,z+dz),(l+8,b+8,height),'Stone' if old else 'Slate')
        for sign in [-1,1]:
            box((x+sign*(l*.5-20) if l>b else x,y+sign*(b*.5-20) if b>l else y,z),
                (27 if l>b else l+9,27 if b>l else b+9,max(10,t-16)),'Lime' if old else 'Titanium')


def frontier():
    w,d=rows[1][5]/2,rows[1][6]/2
    def mesa_rock(cx,cy,h,r,mats,n=28,tiers=5):
        """Manifold multi-tiered sandstone mesa/butte with zero internal horizontal caps."""
        p1=rng.uniform(0,tau)
        p2=rng.uniform(0,tau)
        p3=rng.uniform(0,tau)
        radii=[1.0+0.13*sin(2*tau*k/n+p1)+0.08*sin(3*tau*k/n+p2)+0.05*cos(5*tau*k/n+p3) for k in range(n)]
        ridge_dz=[0.045*sin(2*tau*k/n+p2)+0.03*cos(3*tau*k/n+p1) for k in range(n)]
        z0=-120.0
        pts=[]
        for t in range(tiers+1):
            f=t/tiers
            zz=z0+(h-z0)*f
            sc=1.26-0.36*f
            dz=(h-z0)*f if t>0 else 0.0
            for k in range(n):
                pts.append(V((cx+r*sc*radii[k]*cos(tau*k/n),
                              cy+r*sc*radii[k]*sin(tau*k/n),
                              zz+dz*ridge_dz[k])))
        base_idx=len(verts)
        verts.extend(mirror(v) for v in pts)
        # Single bottom cap
        faces.append(tuple(base_idx+k for k in reversed(range(n))))
        cols.append(mats[0])
        # Continuous outer tier walls (zero internal coplanar caps)
        for t in range(tiers):
            tm=mats[t%len(mats)]
            for k in range(n):
                nk=(k+1)%n
                faces.append((base_idx+t*n+k,base_idx+t*n+nk,base_idx+(t+1)*n+nk,base_idx+(t+1)*n+k))
                cols.append(tm)
        # Single top cap
        faces.append(tuple(base_idx+tiers*n+k for k in range(n)))
        cols.append(mats[(tiers-1)%len(mats)])
    # Continuous overlapping matte rock canyon rim using a superellipse perimeter so corners,
    # end sheds, wind turbine, and water tower legs stay completely clear of the rock skirt.
    # Well ring sits at (w+3650, d+3650, h=620..1080) to silhouette all rear sheds.
    count=48
    def _rim_pt(angle,rx,ry,exp_p=0.42):
        ca,sa=cos(angle),sin(angle)
        return (copysign(abs(ca)**exp_p,ca)*rx, copysign(abs(sa)**exp_p,sa)*ry)
    def _rim_samples(rx,ry,exp_p,m=44):
        dense=480
        pts=[_rim_pt(tau*k/dense,rx,ry,exp_p) for k in range(dense+1)]
        cum=[0.0]
        for k in range(dense):
            cum.append(cum[-1]+hypot(pts[k+1][0]-pts[k][0],pts[k+1][1]-pts[k][1]))
        total=cum[-1]
        out=[]
        idx=0
        for i in range(m):
            target=total*i/m
            while idx<dense-1 and cum[idx+1]<target:
                idx+=1
            seg=max(1e-6,cum[idx+1]-cum[idx])
            f=(target-cum[idx])/seg
            px=pts[idx][0]+(pts[idx+1][0]-pts[idx][0])*f
            py=pts[idx][1]+(pts[idx+1][1]-pts[idx][1])*f
            ang=atan2(py,px)
            out.append((ang,px,py))
        return out
    if name in ['Badlands','Dustbowl']:
        # Single-shell continuous lofted buttes with world-Z Sienna strata raised above perimeter walls
        # (no internal coplanar caps so WallSeams never slices adjacent mesas into scraps).
        count_bd=56 if name=='Dustbowl' else count
        rim=_rim_samples(w+3450 if name=='Dustbowl' else w+3050,d+3350 if name=='Dustbowl' else d+2950,0.42,count_bd)
        z_breaks=[-140.0,260.0,640.0,940.0,1180.0]
        for a,bx,by in rim:
            rad_jitter=rng.uniform(0.97,1.03)
            x,y=bx*rad_jitter,by*rad_jitter
            if name=='Dustbowl':
                h=1380.0+200.0*sin(3.0*a+0.4)+120.0*cos(5.0*a-0.7)
                r=rng.uniform(860,1180)
                n_pts=28
                p1,p2,p3=rng.uniform(0,tau),rng.uniform(0,tau),rng.uniform(0,tau)
                radii=[1.0+0.11*sin(2*tau*k/n_pts+p1)+0.06*sin(3*tau*k/n_pts+p2)+0.04*cos(5*tau*k/n_pts+p3) for k in range(n_pts)]
                edges=[zb for zb in z_breaks if zb<h-60.0]+[h]
                span=max(1.0,h+140.0)
                pts=[]
                for zz in edges:
                    f=(zz+140.0)/span
                    sc=1.22-0.34*f
                    for k in range(n_pts):
                        pts.append(V((x+r*sc*radii[k]*cos(tau*k/n_pts),y+r*sc*radii[k]*sin(tau*k/n_pts),zz)))
                base_idx=len(verts)
                verts.extend(mirror(v) for v in pts)
                faces.append(tuple(base_idx+k for k in reversed(range(n_pts))))
                cols.append('Talus')
                for ti in range(len(edges)-1):
                    za,zb=edges[ti],edges[ti+1]
                    mat='Sienna' if (za>=639.0 and zb<=941.0) else 'Talus'
                    for k in range(n_pts):
                        nk=(k+1)%n_pts
                        faces.append((base_idx+ti*n_pts+k,base_idx+ti*n_pts+nk,base_idx+(ti+1)*n_pts+nk,base_idx+(ti+1)*n_pts+k))
                        cols.append(mat)
                top_off=(len(edges)-1)*n_pts
                faces.append(tuple(base_idx+top_off+k for k in range(n_pts)))
                cols.append('Talus')
            else:
                h=1360.0+240.0*sin(3.0*a+0.4)+150.0*cos(5.0*a-0.7)
                r=rng.uniform(760,1080)
                mesa_rock(x,y,h,r,['Talus','Talus','Sienna','Talus','Talus'],n=28,tiers=5)
    else:
        rim=_rim_samples(w+3650,d+3650,0.45,count)
        for a,bx,by in rim:
            rad_jitter=rng.uniform(0.97,1.03)
            x,y=bx*rad_jitter,by*rad_jitter
            h=rng.uniform(620,1080)
            r=rng.uniform(700,1080)
            mesa_rock(x,y,h,r,['Talus','Stone','Talus','Stone'],n=24,tiers=4)
    # Disjoint exterior canyon-floor apron (top Z=-4.0) seals sky-void moat outside playable bounds.
    _pad=5200.0
    box((-(w+_pad*0.5),0.0,-16.0),(_pad,(d+_pad)*2.0,24.0),'Talus')
    box(((w+_pad*0.5),0.0,-16.0),(_pad,(d+_pad)*2.0,24.0),'Talus')
    box((0.0,-(d+_pad*0.5),-16.0),(w*2.0,_pad,24.0),'Talus')
    box((0.0,(d+_pad*0.5),-16.0),(w*2.0,_pad,24.0),'Talus')
    for s in [-1,1]:
        x,y=(w+649)*s,860*s
        if name=='Well':
            for i in range(4):
                y=s*(-2200+1480*i)
                h=1000+i*343
                tube((x,y,0),(x,y,h),430,'Titanium',40)
                dome(x,y,h,431,'Slate')
                for z in range(150,h,270):arc((x,y,z),432,15,30,'Oxide')
                tube((x-476*s,y,0),(x-476*s,y,h+155),48,'Brass')
        elif name=='Badlands':
            # Tapered 5-leg wind turbine tower with horizontal nacelle, hub collar, and
            # blades raised above the catwalk ring (clearance > 80 cm above z=1600, 66 cm forward of legs).
            for i in range(5):
                a=tau*i/5
                tube((x+320*cos(a),y+320*sin(a),0),(x+150*cos(a),y+150*sin(a),2430),26,'Basalt')
            arc((x,y,1560),257,172,80,'Oxide')
            tube((x,y,2400),(x,y,2470),180,'Basalt',16)
            tube((x+s*150,y,2540),(x-s*245,y,2540),155,'Bone',16,74)
            tube((x-s*225,y,2540),(x-s*310,y,2540),78,'Oxide',16,42)
            for j in range(3):
                a=tau*j/3+.32
                tube((x-s*275,y,2540),(x-s*275,y+840*cos(a),2540+840*sin(a)),56,'Bone',10,18)
        else:
            for t in [-1,1]:
                for e in [-1,1]:
                    beam((x+415*t,y+415*e,0),(x+258*t,y+258*e,1340),51,51,'Basalt')
                    beam((x+391*t,y+391*e,250),(x+258*t,y-258*e,1230),36,36,'Brass')
            tube((x,y,1280),(x,y,1940),450,'Oxide' if s>0 else 'Slate',32)
            for z in range(1300,1940,157):arc((x,y,z),448,32,24,'Titanium')
            tube((x,y,1940),(x,y,2110),486,'Basalt',32,28)
        for j in range(-3,4):
            x=j*1320
            y=s*(d+562)
            h=rng.uniform(545,1110)
            bmat='Slate' if j%2 else 'Oxide'
            box((x,y,h/2),(1256,859,h),bmat)
            # Seal both open triangular gable ends beneath the pitched Titanium roof beams.
            prism([(x-622,y-426,h-4),(x+622,y-426,h-4),(x,y-426,h+214)],
                  [(x-622,y+426,h-4),(x+622,y+426,h-4),(x,y+426,h+214)],bmat)
            for t in (-1,1):
                beam((x,y,h+225),(x+645*t,y,h),960,34,'Titanium')
            for t in range(-3,4):box((x+t*142,y-s*432,h-132),(117,19,165),'Windows' if rng.random()<.38 else 'Glass')
def camera(s,p,t):
    a=link('Review camera',bpy.data.cameras.new('Lens'))
    a.location=mirror(p)
    a.rotation_euler=(mirror(t)-a.location).to_track_quat('-Z','Y').to_euler()
    a.data.lens=23
    a.data.clip_end=100000
    s.camera=a
    light=link('Key',bpy.data.lights.new('Key','SUN'))
    light.rotation_euler=(.51,.47,.7)
    light.data.energy=3.4
bpy.context.window.scene=s
camera(s,(-140,-89,134),(0,0,0))
exchange=Path(os.getenv('MA_EXCHANGE',str(out/'After')))
paths=sorted(p for p in exchange.glob('*.csv') if p.stem!='Orbital')
only=os.getenv('MA_LAYOUT')
if only:
    requested=set(only.split(','))
    paths=[p for p in paths if p.stem in requested]
    assert {p.stem for p in paths}==requested,only
else:assert len(paths)==14
if any(p.stem=='DustII' for p in paths):prepare_stone()
neon={'FacingWorlds','2Fort'}
if any(p.stem in neon for p in paths):
    exec(Path(__file__).with_name('Nightshift.py').read_text(encoding='utf-8'),globals())
    night_materials()
def _build_pass_helpers():
    return SimpleNamespace(
        bpy=bpy,bmesh=bmesh,V=V,Q=Q,Matrix=Matrix,
        mirror=mirror,color=color,scene=scene,link=link,mesh=mesh,clear=clear,
        poly=poly,prism=prism,box=box,beam=beam,tube=tube,hollow_tube=hollow_tube,arc=arc,polar=polar,
        box_quat_note="Q((w,x,y,z))",
        dome=dome,platform=platform,spire=spire,camera=camera,
        orbital=orbital,chamber=chamber,district=district,frontier=frontier,
        row_bounds=_row_bounds,box_overlaps=_box_overlaps,asteroid_box=_asteroid_box,
        can_bevel_edge=_can_bevel_edge,
    )
def _dispatch_pass(map_name,csv_path,cur_scene,cur_rows,cur_rng,is_space,is_indoor,default_bev):
    """Auto-dispatch Passes/Pass_<MapName>.py if present; return ctx or None."""
    pass_path=PASSES_DIR/f'Pass_{map_name}.py'
    if not pass_path.is_file():return None
    spec=importlib.util.spec_from_file_location(f'skyline_pass_{map_name}',pass_path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f'Unable to load Skyline pass spec: {pass_path}')
    mod=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    helpers=_build_pass_helpers()
    ctx=SimpleNamespace(
        layout=map_name,name=map_name,scene=cur_scene,rows=cur_rows,
        csv_path=csv_path,exchange=exchange,atelier=out,rng=cur_rng,
        palette=palette,manifest=manifest,space=is_space,indoor=is_indoor,
        bev=default_bev,handled_export=False,handled_camera=False,helpers=helpers,
    )
    print('PASS DISPATCH',map_name,'->',pass_path.name,flush=True)
    if callable(getattr(mod,'build',None)):
        mod.build(ctx)
    elif callable(getattr(mod,'build_scene',None)):
        mod.build_scene(map_name,exchange,out,helpers)
    else:
        raise AttributeError(f'{pass_path} must export build(ctx) or build_scene(layout, exchange, atelier, helpers)')
    return ctx
(out/'palette.json').write_text(json.dumps(palette))
for index,path in enumerate(paths):
    name=path.stem
    print('ARCHITECTURE',name,flush=True)
    rng=random.Random(name)
    rows=[[r[0],*map(float,r[1:])] for r in csv.reader(path.open())]
    s=scene('%02d • '%(index+1)+name)
    space=name in ('FacingWorlds','SpaceCTF','LongestYard','Morpheus')
    indoor=name in ('CampingGrounds','Deck16')
    default_bev=0 if (name in neon or name in ('Inferno','Office','Nuke','DustII')) else .82 if indoor else .66
    pass_ctx=_dispatch_pass(name,path,s,rows,rng,space,indoor,default_bev)
    if pass_ctx is not None:
        if not pass_ctx.handled_export and verts:
            mesh('SM_SC_'+name,pass_ctx.bev)
    else:
        if name=='FacingWorlds':drift_field()
        if name=='2Fort':pump_assets()
        if name in neon:night_build(name,rows)
        elif space:orbital()
        elif indoor:chamber()
        elif name=='DustII':
            street()
            mesh('SM_SC_Riad',0)
            skyline()
        elif name in ('Inferno','Nuke','Office'):district()
        else:frontier()
        mesh('SM_SC_'+name,default_bev)
    if space:
        s.world.use_nodes=True
        nt=s.world.node_tree
        bg=nt.nodes.get('Background')
        tex=nt.nodes.new('ShaderNodeTexEnvironment')
        tex.image=bpy.data.images.load(str(out/('T_SC_OrbitalSky.tga' if name=='FacingWorlds' else 'T_Skyline_DeepField.tga')),check_existing=True)
        nt.links.new(tex.outputs[0],bg.inputs[0])
        coord=nt.nodes.new('ShaderNodeTexCoord')
        transform=nt.nodes.new('ShaderNodeMapping')
        transform.inputs['Rotation'].default_value[2]=radians(dict(LongestYard=81,Morpheus=116,FacingWorlds=24,SpaceCTF=-110)[name])
        nt.links.new(coord.outputs['Generated'],transform.inputs['Vector'])
        nt.links.new(transform.outputs['Vector'],tex.inputs['Vector'])
    for k,solid,x,y,z,l,b,h,i,j,t,r,red,green,blue,e in rows:
        if k=='Lamp':
            fixture=link('Practical',bpy.data.lights.new('Practical','POINT'))
            fixture.location=mirror((x,y,z))
            fixture.data.color=(red,green,blue)
            fixture.data.energy=(10000. if name=='DustII' else 330.)*min(e,620)
            fixture.data.shadow_soft_size=32
            continue
        if name in neon and k!='SM_Pickup_Medkit':continue
        if name=='DustII' and (solid or k.startswith('SM_SC_Loose')):continue
        if k=='Spawn' or (space and not solid and max(abs(x),abs(y))>5000) or max(abs(x),abs(y),abs(z))>18000 or k=='Sphere':continue
        q=Q((r,i,j,t))
        if k=='Lift':
            o=link('Launch • +X',launch.data)
            o.location=mirror((x,y,z))
            o.rotation_mode='QUATERNION'
            o.rotation_quaternion=Q((r,-i,j,-t))
            o.scale=(l/100,)*3
            continue
        col=tuple(round(min(1,v),2) for v in (red,green,blue))
        m='Survey '+str(col+(round(e,1),))
        if m not in bpy.data.materials:color(m,col,.14,.57,e)
        if k=='Cylinder':tube((x,y,z-h*.5),(x,y,z+h*.5),l*.5,m)
        else:box((x,y,z),(l,b,h),m,q=q)
    proxies=mesh('Live map • mesh proxies',fbx=False)
    if name in neon and proxies:proxies.hide_render=True
    x,y,z=rows[0][2:5]
    tube((x,y,z-92),(x,y,z+47),27,'Bone',12)
    tube((x,y,z+50),(x,y,z+88),16,'Bone',12)
    scale=mesh('180 cm • spawn',fbx=False)
    scale.hide_render=True
    if pass_ctx is not None and pass_ctx.handled_camera:
        pass
    elif name=='DustII':
        market_assets()
        # Blender-only volume preview. Unreal creates a non-colliding MD_Volume
        # with a feathered density field in this same part of the hall.
        dust=bpy.data.materials.new('Long Doors • dust')
        dust.use_nodes=True
        tree=dust.node_tree
        tree.nodes.clear()
        scatter=tree.nodes.new('ShaderNodeVolumeScatter')
        scatter.inputs['Color'].default_value=(.96,.85,.68,1)
        scatter.inputs['Density'].default_value=.00012
        scatter.inputs['Anisotropy'].default_value=.19
        output=tree.nodes.new('ShaderNodeOutputMaterial')
        output.location=(300,0)
        tree.links.new(scatter.outputs[0],output.inputs['Volume'])
        box(site(773,524,488),(911,1637,540),dust.name)
        mesh('Vault atmosphere',fbx=False).display_type='WIRE'
        camera(s,site(729,539,375),site(815,519,473))
        # Match the Dust II key direction in Unreal, reflecting the east axis.
        sun=next(o for o in s.objects if o.type=='LIGHT' and o.data.type=='SUN')
        sun.rotation_euler=V((.466,.134,-.875)).to_track_quat('-Z','Y').to_euler()
        sun.data.angle=radians(1.4)
        sun.data.color=(1,.91,.79)
        sun.data.energy=5.5
        s.camera.data.lens=20.35
        # Separate the camera sky from the diffuse environment. Cycles would
        # otherwise show its uniform grey fill behind the sunlit rooftops.
        s.world.use_nodes=True
        nt=s.world.node_tree
        nt.nodes.clear()
        def sky_node(k,x,y):
            n=nt.nodes.new('ShaderNode'+k)
            n.location=(x,y)
            return n
        back=sky_node('Background',-120,0)
        back.inputs['Color'].default_value=(.60,.723,.87,1)
        back.inputs['Strength'].default_value=.52
        sky=sky_node('Background',-120,320)
        sky.inputs['Strength'].default_value=1.05
        coords=sky_node('TexCoord',-1160,336)
        split=sky_node('SeparateXYZ',-955,340)
        nt.links.new(coords.outputs['Generated'],split.inputs[0])
        ramp=sky_node('ValToRGB',-612,388)
        ramp.color_ramp.elements[0].color=(.93,.871,.724,1)
        ramp.color_ramp.elements[1].position=.68
        ramp.color_ramp.elements[1].color=(.245,.55,.87,1)
        ramp.color_ramp.elements.new(.25).color=(.59,.767,.90,1)
        nt.links.new(split.outputs[2],ramp.inputs[0])
        nt.links.new(ramp.outputs[0],sky.inputs[0])
        mix=sky_node('MixShader',190,175)
        nt.links.new(sky_node('LightPath',-271,740).outputs['Is Camera Ray'],mix.inputs[0])
        nt.links.new(back.outputs[0],mix.inputs[1])
        nt.links.new(sky.outputs[0],mix.inputs[2])
        nt.links.new(mix.outputs[0],sky_node('OutputWorld',490,170).inputs[0])
        s.view_settings.exposure=1.04
        s.render.engine='CYCLES'
        s.cycles.samples=64
        if only:
            prop_studio()
            bpy.context.window.scene=s
    elif name in neon:
        night_scene(s,name)
    else:camera(s,(x,y,z+72),(0,0,220))
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                area.spaces.active.clip_end=125000
                area.spaces.active.region_3d.view_distance=5500
                area.spaces.active.shading.color_type='MATERIAL'
(out/'scene.json').write_text(json.dumps(manifest['meshes'],indent=2))
bpy.context.window.scene=s if only else bpy.data.scenes['00 • Launch assembly']
bpy.ops.file.pack_all()
bpy.ops.wm.save_as_mainfile(filepath=str(out/'ModArena-155.blend'),compress=True)
