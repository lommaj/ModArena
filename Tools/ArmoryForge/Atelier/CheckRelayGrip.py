"""blender -b --python-exit-code 1 -P CheckRelayGrip.py -- FragGrip.json [--suggest]

Use the game's -RelayGripProof export. All positions stay in UE component cm.
No scene or asset edits. Seat and yaw are absolute, curl changes in degrees
relative to this export. Re-export any changed fit before accepting it.
"""
import argparse
import json
import sys
from collections import Counter
from itertools import product
from math import isfinite, radians
from pathlib import Path

from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--expect-prop", default="SM_Crew_Frag")
    parser.add_argument("--expect-faces", type=int, nargs=2, metavar=("GLOVE", "SHELL"))
    parser.add_argument("--seat", type=float, nargs=3)
    parser.add_argument("--yaw", type=float)
    parser.add_argument("--curl-delta", type=float, nargs=2, default=[0., 0.])
    parser.add_argument("--suggest", action="store_true")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    data = json.loads(args.source.read_text(encoding="utf-8-sig"))
    hand, shell = [list(map(Vector, data[k])) for k in ("hand", "shell")]
    hf, sf = data["handFaces"], data["shellFaces"]
    if data["prop"] != args.expect_prop:
        raise ValueError("Unexpected held mesh")
    if args.expect_faces and [len(hf), len(sf)] != args.expect_faces:
        raise ValueError("LOD0 triangle counts differ from the reference")
    for points, faces in ((hand, hf), (shell, sf)):
        if not points or not faces or any(len(v) != 3 or not all(map(isfinite, v)) for v in points):
            raise ValueError("Missing or invalid geometry")
        if any(len(f) != 3 or any(type(i) is not int or not 0 <= i < len(points) for i in f) for f in faces):
            raise ValueError("Invalid triangle indices")
    names = [b.lower().split("_")[0] for b in data["bones"]]
    contacts = ("hand", "thumb", "index", "middle", "ring", "pinky")
    groups = {g: [i for i, n in enumerate(names) if n == g] for g in set(names)}
    if len(hand) != len(names) or not all(g in groups for g in contacts):
        raise ValueError("Incomplete grip bone groups")
    pivot = Vector(data["seat"])
    seat = Vector(args.seat or pivot)
    yaw = data["yaw"] if args.yaw is None else args.yaw

    def rotate(center, angle):
        return Matrix.Translation(center) @ Matrix.Rotation(radians(angle), 4, "Z") @ Matrix.Translation(-center)

    def measure(at, angle, curls):
        # The baseline consumes the unmodified exported coordinates. Curl
        # estimates assume rigid digits and are advisory at blended knuckles.
        points = hand.copy()
        for group, delta in zip(("ring", "pinky"), curls):
            if delta:
                turn = rotate(Vector(data[group]), delta)
                for i in groups[group]:
                    points[i] = turn @ hand[i]
        mount = Matrix.Translation(at - pivot) @ rotate(pivot, angle - data["yaw"])
        prop = [mount @ p for p in shell] if at != pivot or angle != data["yaw"] else shell
        glove = BVHTree.FromPolygons(points, hf, all_triangles=True)
        body = BVHTree.FromPolygons(prop, sf, all_triangles=True)
        hits = glove.overlap(body)
        crossed = Counter("/".join(sorted({names[i] for i in hf[a]})) for a, _ in hits)
        # Grouped glove vertex to shell surface, plus a reverse global check
        # for small protrusions between glove vertices. Includes cuff in both.
        # This sampled clearance does not bound distances between edge interiors.
        gaps = {g: min(body.find_nearest(points[i])[3] for i in ids) for g, ids in groups.items()}
        nearest = min(min(gaps.values()), min(glove.find_nearest(p)[3] for p in prop))
        ok = not hits and nearest >= .03 and all(gaps[g] <= .30 for g in contacts)
        return dict(seat=list(at), yaw=angle, curl_delta=curls, overlaps=len(hits),
                    crossed=dict(crossed), nearest_cm=nearest, gaps_cm=gaps, within_limits=ok)

    result = measure(pivot, data["yaw"], [0., 0.])
    report = dict(prop=data["prop"], scale=data["scale"], hand_faces=len(hf), shell_faces=len(sf), actual=result)
    if args.seat or args.yaw is not None or any(args.curl_delta):
        report["trial"] = measure(seat, yaw, args.curl_delta)
    if args.suggest:
        def rank(fit):
            return (not fit["within_limits"], fit["overlaps"], fit["nearest_cm"] < .03,
                    sum((fit["gaps_cm"][g] - .16) ** 2 for g in contacts))

        candidates = []
        for dx, dy, dz, da in product((0, -.08, .08), (0, -.08, .08), (0, -.08, .08), (0, -4, 4)):
            trial = measure(seat + Vector((dx, dy, dz)), yaw + da, args.curl_delta)
            if not trial["overlaps"] and trial["nearest_cm"] >= .03 and rank(trial) < rank(result):
                candidates.append(trial)
        report["suggestions"] = sorted(candidates, key=rank)[:3]
    text = json.dumps(report, indent=2, sort_keys=True)
    print(text, flush=True)
    if args.report:
        if args.report.resolve() == args.source.resolve():
            raise ValueError("Report would overwrite source evidence")
        args.report.write_text(text + "\n", encoding="utf-8")
    if not result["within_limits"]:
        raise RuntimeError("Exported grip outside target. Trial fits do not override the measured result.")


if __name__ == "__main__":
    main()
