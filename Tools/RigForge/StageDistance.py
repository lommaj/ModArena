"""Generate alternate Courier control meshes and FBX files outside Content.
Runs offline with the existing, compiled RigBridge exporter and local bind pose.
"""
import collections
import hashlib
import itertools
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent
BASE=HERE.parents[1]/"Saved"/"RigForge"
OUT=BASE/"Distance"
REGIONS={"head"} | {axis+"_"+side for axis in ("upperarm","lowerarm","hand","thigh","calf","foot") for side in ("l","r")}
SAMPLES=[]
for x,y,z in itertools.product((-1.,0.,1.),repeat=3):
    length=math.sqrt(x*x+y*y+z*z)
    if length: SAMPLES.append((x/length,y/length,z/length))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check_mesh(folder):
    lines=(folder/"Courier.mesh").read_text().splitlines()
    n,m,count=map(int,lines[0].split())
    assert count==7 and len(lines)==1+count+n+m
    palette=lines[1:1+count]
    raw=lines[1+count:1+count+n]
    faces=[tuple(map(int,line.split())) for line in lines[1+count+n:]]
    labels=[]
    points=[]
    for line in raw:
        joint,*fields=line.split()
        values=list(map(float,fields))
        assert len(values)==8 and all(math.isfinite(a) for a in values)
        assert abs(math.hypot(*values[3:6])-1)<.0001
        assert 0<=min(values[6:])<=max(values[6:])<=1
        labels.append(joint)
        points.append(tuple(values[:3]))
    assert REGIONS<=set(labels) and len(set(labels))==55
    parts=json.loads((folder/"Parts.json").read_text())
    locked=[]
    profiles=[]
    support=[]
    vertex=face=0
    sections=collections.Counter()
    for joint,slot,stable,first,end,lo,hi in parts:
        assert vertex==first and face==lo and 0<=slot<7
        assert all(owner==joint for owner in labels[first:end])
        # Check each independently weighted solid after welding coincident
        # positions across UV seams. Verify both winding and edge incidence.
        edges=set()
        for a,b,c,material in faces[lo:hi]:
            assert first<=min(a,b,c) and max(a,b,c)<end and material==slot
            p,q,r=points[a],points[b],points[c]
            u=[q[i]-p[i] for i in range(3)]
            v=[r[i]-p[i] for i in range(3)]
            assert sum((u[i]*v[i-1]-u[i-1]*v[i])**2 for i in range(3))>1.e-12
            for edge in ((p,q),(q,r),(r,p)):
                assert edge not in edges,(joint,slot,"repeated oriented edge")
                edges.add(edge)
        assert all((b,a) in edges for a,b in edges),(joint,slot,"open boundary")
        if stable:
            local=[(a-first,b-first,c-first,index) for a,b,c,index in faces[lo:hi]]
            locked.append((joint,raw[first:end],local))
        # Use support in 26 directions per part to detect silhouette recession
        # and inflation. The resulting bound is sampled, not a Hausdorff metric.
        cloud=set(points[first:end])
        support.extend(max(x*dx+y*dy+z*dz for x,y,z in cloud) for dx,dy,dz in SAMPLES)
        sections[slot]+=hi-lo
        profiles.append((joint,slot,stable))
        vertex,face=end,hi
    assert vertex==n and face==m and len(sections)==7
    assert {item[0] for item in locked}=={"lowerarm_l","lowerarm_r","hand_l","hand_r"}
    info={"vertices":n,"triangles":m,"sections":count,"triangles_by_slot":[sections[i] for i in range(count)],
          "closed_parts":len(parts),"locked_parts":len(locked),"weighted_joints":len(set(labels)),
          "regions":len(REGIONS),"source_sha256":digest(folder/"Courier.mesh")}
    return info,(palette,set(labels),profiles,locked),support


def stage():
    for file in ("RigBridge.exe","Pose.txt","Reference.fbx","Courier.mesh","SK_Courier.fbx"):
        if not (BASE/file).is_file():
            raise FileNotFoundError(f"Missing local input {BASE/file}. Generate Courier-01 first.")
    OUT.mkdir(exist_ok=True)
    profiles=[]
    for lod in range(3):
        with tempfile.TemporaryDirectory(dir=OUT) as scratch:
            work=Path(scratch)
            shutil.copyfile(BASE/"Pose.txt",work/"Pose.txt")
            subprocess.run([sys.executable,str(HERE/"Courier.py"),"--lod",str(lod)],cwd=work,check=True)
            info,keys,shape=check_mesh(work)
            if lod==0:
                assert info["source_sha256"]==digest(BASE/"Courier.mesh"),"Local LOD0 differs from original"
                assert info["triangles"]==30752
                basekeys,base=keys,shape
            else:
                assert keys==basekeys,"Changed joint, section order or interface geometry"
                assert info["triangles"]<profiles[-1]["triangles"]
            errors=sorted(abs(a-b) for a,b in zip(shape,base,strict=True))
            info["max_support_delta_cm"]=round(errors[-1],5)
            info["p99_support_delta_cm"]=round(errors[math.ceil(len(errors)*.99)-1],5)
            assert errors[-1] <= (0.,.35,.65)[lod], "Profile drift exceeded the per-level limit"
            assert info["triangles"]==(30752,18368,11584)[lod], "Unexpected source topology"
            info["screen_size"]=(1.,.35,.15)[lod]
            if lod:
                # Export to a private scratch directory. The existing bridge's
                # "build" verb is FBX serialization and invokes no compiler.
                shutil.copyfile(BASE/"Reference.fbx",work/"Reference.fbx")
                subprocess.run([str(BASE/"RigBridge.exe"),"build"],cwd=work,check=True)
                filename=f"SK_Courier_LOD{lod}.fbx"
                os.replace(work/"SK_Courier.fbx",OUT/filename)
                info["fbx_sha256"]=digest(OUT/filename)
            else:
                info["fbx_sha256"]=digest(BASE/"SK_Courier.fbx")
            profiles.append(info)
            print("LOD",lod,json.dumps(info))
    # FBX writers insert timestamps. Identify reruns by authored source hashes.
    # A Git export can rewrite line endings independently of authored geometry.
    bridge=(HERE/"RigBridge.cpp").read_bytes().replace(b"\r\n",b"\n")
    identity=[digest(BASE/"Pose.txt"),hashlib.sha256(bridge).hexdigest()]
    identity.extend((p["source_sha256"],p["screen_size"]) for p in profiles)
    report={"profile":hashlib.sha256(json.dumps(identity).encode()).hexdigest(),
            "bind_bones":len((BASE/"Pose.txt").read_text().splitlines()),"lods":profiles}
    assert report["bind_bones"]==89
    (OUT/"Report.json").write_text(json.dumps(report,indent=2))
    print("Checked offline output",OUT)


if __name__=="__main__":
    stage()
