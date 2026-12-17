"""Validate the generated surface numerically before feeding the FBX bridge."""
from collections import Counter
from math import dist, isfinite
from pathlib import Path

regions={"head","upperarm_l","upperarm_r","lowerarm_l","lowerarm_r","hand_l","hand_r",
         "thigh_l","thigh_r","calf_l","calf_r","foot_l","foot_r"}
stream=Path("Courier.mesh").read_text().splitlines()
vertices,triangles,sections=map(int,stream[0].split())
assert (vertices,triangles,sections)==(32474,30752,7)
assert len(stream)==1+sections+vertices+triangles
first=sections+1
coords=[]
bones=[]
poses={line.split()[0] for line in Path("Pose.txt").read_text().splitlines()}
assert len(poses)==89
for row in stream[first:first+vertices]:
    bone,*raw=row.split()
    data=[float(value) for value in raw]
    assert bone in poses and len(data)==8 and all(isfinite(value) for value in data)
    assert abs(dist((0,0,0),data[3:6])-1)<.0001
    assert all(0<=v<=1 for v in data[6:])
    bones.append(bone)
    coords.append(tuple(data[:3]))
assert regions.issubset(bones)
counts=Counter()
for row in stream[first+vertices:]:
    a,b,c,slot=map(int,row.split())
    assert 0<=min(a,b,c) and max(a,b,c)<vertices and 0<=slot<sections
    assert bones[a]==bones[b]==bones[c], "A panel would stretch across joints"
    p,q,r=coords[a],coords[b],coords[c]
    u=[q[i]-p[i] for i in range(3)]
    v=[r[i]-p[i] for i in range(3)]
    assert sum((u[i]*v[i-1]-u[i-1]*v[i])**2 for i in range(3))>1.e-12
    counts[slot]+=1
assert len(counts)==sections
z=[p[2] for p in coords]
assert abs(min(z))<.2 and 175<max(z)<185
print("Courier compatible source:",len(set(bones)),"weighted bones,",len(regions),"regions,",
      triangles,"triangles,",len(counts),"materials, height",round(max(z)-min(z),2),"cm")
