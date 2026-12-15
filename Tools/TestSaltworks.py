"""Offline spatial checks for the authored Saltworks collision tables."""
import ast
import configparser
import math
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
CPP = (ROOT / "Source/ModArena/Saltworks.cpp").read_text(encoding="utf8")
HEADER = (ROOT / "Source/ModArena/Saltworks.h").read_text(encoding="utf8")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def array(name, source=CPP):
    value = re.search(r"\b" + name + r"(?:\[\w*\])?\s*=\s*(\{[^;]+\});", source).group(1)
    value = re.sub("//[^\n]*", "", value)
    return ast.literal_eval(value.replace("{", "[").replace("}", "]"))


volumes, pans, rises, lanes = map(array, ["Volumes", "Pans", "Rises", "Lanes"])
west, east, a, b = [ast.literal_eval("[" + p + "]") for p in re.findall(
    r"FVector\(([-\d]+,[-\d]+,[-\d]+)\)", HEADER)]
radius = float(re.search(r"SiteRadius=([\d.]+)f", HEADER).group(1))
offsets = array("Offset", HEADER)
require(len(lanes) == 8 and len(offsets) == 8 and len(pans) == 11, "Incomplete layout")
require(lanes[0][-1] == lanes[2][-1] == lanes[4][-1] == lanes[6][0] == a, "Bad A connections")
require(lanes[1][-1] == lanes[3][-1] == lanes[5][-1] == lanes[6][-1] == b, "Bad B connections")
for x, y, w, d, h, _ in pans:
    volumes.append([x-w/2, y-d/2, x+w/2, y+d/2, 0, h, 0])


def hit(p, q, box, margin=0, height=0):
    x, y, X, Y, z, Z, _ = box
    lo, hi = 0, 1
    for u,v,start,end in zip(p,q,(x-margin,y-margin,z-height),(X+margin,Y+margin,Z)):
        if u == v:
            if not start <= u <= end:
                return False
        else:
            i, j = (start-u)/(v-u), (end-u)/(v-u)
            lo, hi = max(lo,min(i,j)), min(hi,max(i,j))
    return lo <= hi


def supported(p):
    x,y,z = p
    for start,end,Y,w,H in rises:
        t = (x-start)/(end-start)
        if 0 <= t <= 1 and abs(y-Y) <= w/2:
            return abs(z-t*H) < .01
    return any(x0 <= x <= x1 and y0 <= y <= y1 and abs(top-z) < .01
               for x0,y0,x1,y1,_,top,_ in volumes)


def lane(label, path):
    distance = 0
    for p,q in zip(path,path[1:]):
        distance += math.dist(p,q)
        # Test swept volume of the 34 cm radius runner. The floor is 12 cm
        # below a 176 cm tall test shape, matching the in-game sweep.
        for box in volumes:
            if box[5] <= min(p[2],q[2])+.01:
                continue
            # The upper slab meets the rising approach at its endpoint.
            if p[2] != q[2] and box[5] == max(p[2],q[2]) and box[4] == 320:
                continue
            require(not hit([*p[:2],p[2]+12],[*q[:2],q[2]+12],box,34,176),
                    f"{label} blocked at {p} to {q} by {box}")
        n = max(1,math.ceil(math.dist(p,q)/10))
        for i in range(n+1):
            point = [u+(v-u)*i/n for u,v in zip(p,q)]
            require(supported(point), f"{label} unsupported at {point}")
    return distance


def eye(p):
    return [*p[:2],p[2]+156]


names = ["High walk", "Cooling chambers", "North rim", "South rim",
         "East access A", "East access B", "East rotation", "Underpass"]
cfg = configparser.ConfigParser()
cfg.read(ROOT / "Mods/Foundry.ini")
mode = (ROOT / "Source/ModArena/Conversion/SaltRun.cpp").read_text(encoding="utf8")
factor = float(re.search(r"Rules\.Speed\s*\*=\s*([.\d]+)", mode).group(1))
speed = cfg.getfloat("Arena", "Speed")*factor
for i,path in enumerate(lanes):
    d = lane(names[i],path)
    if i in (0,1,4,5):
        d += abs(path[0][1]-(west if i<2 else east)[1])
    print(f"{names[i]:18} {d/100:6.2f} m  {d/speed:5.2f} s at {speed:g} cm/s")

for site in (a,b):
    for j in range(32):
        angle = math.tau*j/32
        lane("Site edge",[site,[site[0]+radius*math.cos(angle),site[1]+radius*math.sin(angle),0]])
for team,center in enumerate((west,east)):
    require(center[2] == 92, "Spawn is not a capsule center")
    for j,off in enumerate(offsets):
        require(all(abs(off-prev) >= 68 for prev in offsets[:j]), "Overlapping spawns")
        foot = [center[0],center[1]+off,0]
        for path in lanes[4*team:4*team+2]:
            lane("Spawn exit",[foot,path[0]])
        for origin in (a,b,[0,-1060,360],[0,1080,0]):
            require(any(hit(eye(origin),eye(foot),box) for box in volumes),
                    f"Exposed start {foot} from {origin}")

print("Saltworks verified 16 starts, 32 exits, 64 sightlines, 8 lanes and 2 objective circles")
