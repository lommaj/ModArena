"""Validate both authored CTF layouts without starting Unreal. Standard library only."""
import argparse
import configparser
import copy
import json
import math
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
MAPS = {"Sunlock": "ctf_2fort", "Cableworks": "ctf_twinforts"}
RADIUS, HEIGHT = 34, 176


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def unique(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"Duplicate JSON field {key}")
        result[key] = value
    return result


def profile(name):
    ini = configparser.ConfigParser()
    ini.read(ROOT / "Mods" / (name + ".ini"))
    return ini["Arena"].getfloat("Speed"), 980 * ini["Arena"].getfloat("Gravity")


RULES = {key: profile(key) for key in ("Foundry", "Orbit")}


def vector(p):
    require(isinstance(p, list) and len(p) == 3 and
            all(type(v) in (int, float) and math.isfinite(v) and abs(v) <= 50000 for v in p),
            f"Bad vector {p}")
    return p


def extents(box):
    return [(v - d / 2, v + d / 2) for v, d in zip(vector(box["center"]), vector(box["size"]))]


def hits(a, b, box, margin=0, height=0):
    """Segment vs closed box, expanded horizontally and downward for a lane."""
    lo, hi = 0., 1.
    for i, (left, right) in enumerate(extents(box)):
        left -= margin if i < 2 else height
        right += margin if i < 2 else 0
        delta = b[i] - a[i]
        if not delta:
            if not left <= a[i] <= right:
                return False
        else:
            t, u = (left - a[i]) / delta, (right - a[i]) / delta
            lo, hi = max(lo, min(t, u)), min(hi, max(t, u))
    return lo <= hi


def on_path(p, line):
    return any(abs(math.dist(a, p) + math.dist(p, b) - math.dist(a, b)) < 1e-5
               for a, b in zip(line, line[1:]))


def validate(data, expected, verbose=False):
    require(data["version"] == 1 and data["id"] == expected and data["sourceId"] == MAPS[expected]
            and data["units"] == "cm" and data["mode"] == "CTF", "Bad map identity")
    bx, by, ceiling = vector(data["bounds"])
    ground = data["ground"]
    require(extents(ground) == [(-bx, bx), (-by, by), (-90, 0)], "Ground and limits disagree")
    teams, decks, ramps, cover = (data[k] for k in ("teams", "decks", "ramps", "cover"))
    routes, links, pads = (data[k] for k in ("routes", "links", "pads"))
    require([t["id"] for t in teams] == ["red", "blue"], "Expected red west and blue east")
    upper = expected == "Cableworks"
    require(len(routes) == (4 if upper else 3) and len(pads) == (4 if upper else 0),
            "Missing crossing or lift")
    ids = set()

    def register(item):
        name = item["id"]
        require(re.fullmatch("[A-Za-z][A-Za-z0-9_]{0,39}", name) and name.lower() not in ids,
                f"Bad or duplicate id {name}")
        ids.add(name.lower())

    for obj in [ground] + decks + cover + ramps:
        register(obj)
        require(obj["material"] in ("concrete", "rust", "corrugated"), f"Unknown material {obj['id']}")
    for box in decks + cover:
        x, y, z = extents(box)
        require(-bx <= x[0] < x[1] <= bx and -by <= y[0] < y[1] <= by
                and 0 <= z[0] < z[1] <= ceiling, f"Invalid solid {box['id']}")
    for ramp in ramps:
        x, y, z = vector(ramp["start"])
        ex, ey, ez = vector(ramp["end"])
        require(z == 0 and y == ey and 0 < ez <= abs(ex-x) * .75 and
                2*RADIUS < ramp["width"] <= 2*(by-abs(y)) and max(abs(x), abs(ex)) <= bx,
                f"Invalid ramp {ramp['id']}")
    slabs = [extents(d) for d in decks]

    def supported(p):
        x, y, z = p
        if abs(x) > bx or abs(y) > by or z < 0 or z + HEIGHT > ceiling:
            return False
        floor = 0
        for (x0, x1), (y0, y1), (z0, z1) in slabs:
            if x0 <= x <= x1 and y0 <= y <= y1:
                if z + HEIGHT > z0 and z < z1 - .01:
                    return False
                if abs(z - z1) < .01:
                    floor = z1
        for ramp in ramps:
            a, b = ramp["start"], ramp["end"]
            t = (x-a[0]) / (b[0]-a[0])
            if 0 <= t <= 1 and abs(y-a[1]) <= ramp["width"]/2:
                floor = max(floor, t*b[2])
        return abs(floor-z) < .01

    samples = 0

    def lane(line, start=None, finish=None):
        nonlocal samples
        register(line)
        label, width = line["id"], line["clearWidth"]
        require(2*RADIUS <= width <= 600, f"{label} width")
        points = [vector(p) for p in line["points"]]
        require(2 <= len(points) <= 64 and (start is None or points[0] == start)
                and (finish is None or points[-1] == finish), f"{label} endpoint")
        distance = 0
        for a, b in zip(points, points[1:]):
            require((a[0] == b[0]) != (a[1] == b[1]), f"{label} needs an axial run")
            for obj in cover:
                require(not hits(a, b, obj, width/2, HEIGHT), f"{label} blocked by {obj['id']}")
            length = math.dist(a, b)
            distance += length
            count = math.ceil(length/10)
            transverse = 1 if a[1] == b[1] else 0
            for k in range(count + 1):
                p = [v + (w-v)*k/count for v, w in zip(a, b)]
                for offset in (0, -width/2, width/2):
                    p[transverse] = a[transverse] + offset
                    require(supported(p), f"{label} missing support or headroom near {p}")
                    samples += 1
        require(abs(distance-line["lengthCm"]) <= .0051, f"{label} length changed")
        for key, (speed, _) in RULES.items():
            require(abs(distance/speed-line[key.lower()+"Seconds"]) <= .00051, f"{label} stale {key} time")
        return points

    for i, team in enumerate(teams):
        start, score = vector(team["flag"]), vector(team["capture"])
        require(start[0] * (2*i-1) > 0 and team["spawnYaw"] == i*180, "Incorrect side")
        require((score[2] > start[2]) if upper else (score == start), "Capture elevation")
        slots = team["spawns"]
        require(len(slots) == len(team["spawnExits"]) == 4, "Missing spawn or exit")
        for k, slot in enumerate(slots):
            require(all(math.dist(slot, other) >= 2*RADIUS for other in slots[:k]), "Overlapping starts")
            require(slot[0] * (2*i-1) > 0, "Start in opposing half")
            lane(team["spawnExits"][k], slot, start)
            eye = [slot[0], slot[1], slot[2]+156]
            require(any(hits([0, 0, 156], eye, obj) for obj in cover), f"Exposed spawn {slot}")
        require(len(team["returns"]) == (2 if upper else 0), "Return route missing")
        for route in team["returns"]:
            lane(route, start, score)
        radius = team["captureRadius"]
        require(68 <= radius <= 200 and not any(hits(score, score, o, radius, HEIGHT) for o in cover),
                "Blocked capture")
        for j in range(24):
            a = math.tau*j/24
            require(supported([score[0]+radius*math.cos(a), score[1]+radius*math.sin(a), score[2]]),
                    "Unsupported capture edge")
    for key in ("flag", "capture"):
        x, y, z = teams[0][key]
        require(teams[1][key] == [-x, y, z], "Asymmetric objectives")
    crossings = set()
    for route in routes:
        points = lane(route, teams[0]["flag"], teams[1]["flag"])
        mid = [(a[1],a[2]) for a,b in zip(points,points[1:]) if a[0]<0<b[0]]
        require(len(mid) == 1 and mid[0] not in crossings, "Missing or duplicate midfield crossing")
        crossings.add(mid[0])
        if verbose:
            print(f"  {route['id']:<16} {route['lengthCm']/100:6.2f} m  "
                  f"Foundry {route['foundrySeconds']:6.3f} s  Orbit {route['orbitSeconds']:6.3f} s")
    walked = routes + [r for t in teams for r in t["returns"]]
    for link in links:
        points = lane(link)
        for p in [points[0], points[-1]]:
            require(any(on_path(p, r["points"]) for r in walked) or any(p == item["end"] for item in pads),
                    f"Unconnected link {link['id']}")
    for pad in pads:
        register(pad)
        a, b, time = vector(pad["start"]), vector(pad["end"]), pad["flightSeconds"]
        require(pad["action"] == "interact" and pad["trigger"] == "touch" and
                0.5 <= time <= 2 and RADIUS <= pad["radius"] <= 120,
                "Invalid optional lift")
        require(all(any(on_path(point, line["points"]) for line in links) for point in (a,b)),
                f"Unconnected pad {pad['id']}")
        for route in routes:
            for u,v in zip(route["points"],route["points"][1:]):
                if min(u[2],v[2]) > 36:
                    continue
                nearest = [max(min(u[i],v[i]),min(max(u[i],v[i]),a[i])) for i in (0,1)]
                require(math.dist(a[:2],nearest) > pad["radius"] + route["clearWidth"]/2,
                        f"{route['id']} enters {pad['id']} accidentally")
        for key, (_, g) in RULES.items():
            for dx,dy in ((0,0),(1,0),(-1,0),(0,1),(0,-1)):
                foot = [a[0]+pad["radius"]*dx,a[1]+pad["radius"]*dy,a[2]]
                for j in range(241):
                    t = j/240
                    p = [v + (w-v)*t for v,w in zip(foot,b)]
                    p[2] += .5*g*time*time*t*(1-t)
                    require(p[2]+HEIGHT < ceiling and not any(hits(p,p,o,RADIUS,HEIGHT) for o in cover),
                            f"{pad['id']} blocked {key} arc")
                    for d in decks:
                        if p[2] < extents(d)[2][1]-.01:
                            require(not hits(p,p,d,RADIUS,HEIGHT), f"{pad['id']} clips deck on {key}")
    if verbose:
        print(f"{expected}: 8 screened starts, {len(routes)} crossings, "
              f"{samples} support samples, {10*len(pads)} pad arcs verified")


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true", help="also check corrupted in-memory fixtures")
    args = parser.parse_args()
    for name in MAPS:
        file = ROOT / "Mods" / "Fortress" / (name + ".map.json")
        require(file.stat().st_size <= 65536, f"Oversized file {name}")
        data = json.loads(file.read_text(encoding="utf8"), object_pairs_hook=unique)
        validate(data, name, True)
        if args.self_test:
            faults = [
                lambda d: d["teams"][0]["spawns"].pop(),
                lambda d: d["teams"][0]["flag"].__setitem__(2, 60),
                lambda d: d["routes"][0].update(lengthCm=1),
                lambda d: d["decks"][0]["center"].__setitem__(2, 100),
                lambda d: d["cover"].append(dict(id="wall",center=[0,0,300],size=[100,2000,600],material="rust")),
            ]
            if data["pads"]:
                faults.append(lambda d: d["pads"][0].update(flightSeconds=.6))
            for change in faults:
                bad = copy.deepcopy(data)
                change(bad)
                try:
                    validate(bad, name)
                except ValueError:
                    continue
                raise ValueError(f"{name} accepted broken fixture")
            print(f"{name}: rejected {len(faults)} corrupt fixtures")


if __name__ == "__main__":
    try:
        run()
    except (KeyError, IndexError, TypeError, ValueError, OSError) as error:
        sys.exit(f"Fortress verification failed: {error}")
