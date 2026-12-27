"""Compare two Swift OwnerGrip-*.json sets. Python 3, NumPy, no Unreal.

MeasureSwiftSupport.py "PT115/Final/SwiftSun*/OwnerGrip-*.json" "PT116/.../OwnerGrip-*.json"
Each argument may also be a single take directory. Output is JSON. --check
requires the candidate to meet the fit targets. Without --check, the comparison
is diagnostic. Distances are unsigned triangle-surface distances in collector
cm, not penetration depths. Only the five recorded poses are measured.
For PT116 to PT117 add --hand-uv-only. This requires identical posing,
surfaces and skinning, allowing split vertices and revised digit UVs only.
skinCm uses Hand material, allCm includes the attached finger trim.
Screen lean is from vertical, positive toward the muzzle (screen left).
The distal target uses thumb 02 to the same skin vertex on both hands,
chosen farthest from thumb 01 in the first baseline sample. RMS tracks distal skin from
frame 35, in weapon space and relative to a frame attached to the palm.
These are sampled motions, not a reconstructed pressure scalar or full sweep.
"""
import argparse
import glob
import json
from pathlib import Path

import numpy as np

from MeasureGripVisibility import project, section_ranges

FRAMES = (35, 61, 67, 73, 115)
DIGITS = ("index", "middle", "ring", "pinky", "thumb")


def dot(a, b):
    return np.einsum("...i,...i->...", a, b)


def crosses_and_distances(a, b):
    """Edges of A vs face of B, plus vertices of A over the face of B."""
    edge = np.roll(b, -1, axis=1) - b
    normal = np.cross(edge[:, 0], edge[:, 1])
    length = np.maximum(dot(normal, normal), 1.e-30)
    h = dot(a - b, normal[:, None])
    border = np.cross(normal[:, None], edge)

    def inside(points):
        return (dot(points[:, :, None] - b[:, None], border[:, None]) >= 0).all(axis=2)

    end = np.roll(h, -1, axis=1)
    t = np.divide(h, h-end, out=np.zeros_like(h), where=h != end)
    cut = a + t[:, :, None] * (np.roll(a, -1, axis=1) - a)
    crossing = ((h*end <= 0) & inside(cut)).any(axis=1)
    sq = np.where(inside(a), h*h / length[:, None], np.inf).min(axis=1)
    return np.where(crossing, 0., sq)


def pair_distances(a, b):
    """Exact triangle pair squared distances for non-degenerate surfaces."""
    sq = np.minimum(crosses_and_distances(a, b), crosses_and_distances(b, a))
    # Edge-edge constrained segment minimum. Clamp s, solve for t,
    # then re-solve s for boundary optima at t=0 or t=1.
    u = (np.roll(a, -1, axis=1) - a)[:, :, None]
    v = (np.roll(b, -1, axis=1) - b)[:, None]
    w = a[:, :, None] - b[:, None]
    aa, ab, bb = dot(u, u), dot(u, v), dot(v, v)
    d, e = dot(u, w), dot(v, w)
    det = aa*bb - ab*ab
    s = np.divide(ab*e - bb*d, det, out=np.zeros_like(det), where=det > 1.e-14*aa*bb)
    t = np.clip((ab*np.clip(s, 0, 1) + e) / bb, 0, 1)
    s = np.clip((ab*t - d) / aa, 0, 1)
    delta = w + s[..., None]*u - t[..., None]*v
    return np.minimum(sq, dot(delta, delta).min(axis=(1, 2)))


def nearest(surface, body, lo, hi, limit=128.):
    # Grow until the bound contains a real point pair, using squared
    # AABB separation to prune only pairs that cannot improve the result.
    x, y = surface.min(axis=1), surface.max(axis=1)
    bound = min(.25, limit)
    while True:
        ids = np.flatnonzero(((hi >= x.min(axis=0)-bound) &
                              (lo <= y.max(axis=0)+bound)).all(axis=1))
        if not len(ids):
            if bound == limit:
                return limit
            bound = min(2*bound, limit)
            continue
        use = np.flatnonzero(((y >= lo[ids].min(axis=0)-bound) &
                              (x <= hi[ids].max(axis=0)+bound)).all(axis=1))
        a, c = x[use, None], y[use, None]
        best = np.inf
        for j in range(0, len(ids), 128):
            batch = ids[j:j+128]
            delta = np.maximum(0, np.maximum(a-hi[batch], lo[batch]-c))
            s, b = np.where(dot(delta, delta) <= min(best, bound*bound))
            for k in range(0, len(s), 4096):
                cut = slice(k, k+4096)
                best = min(best, pair_distances(surface[use[s[cut]]], body[batch[b[cut]]]).min())
        if best <= bound*bound:
            return float(np.sqrt(best))
        if bound == limit:
            return limit
        bound = min(2*bound, limit)


def mesh(part):
    vertices = np.asarray(part["v"])
    faces = np.asarray(part["f"])
    if (vertices.ndim != 2 or vertices.shape[1] != 3 or vertices.dtype.kind not in "fiu"
            or not np.isfinite(vertices).all() or faces.ndim != 2 or faces.shape[1] != 3
            or faces.dtype.kind not in "iu" or faces.min() < 0 or faces.max() >= len(vertices)):
        raise ValueError("invalid mesh")
    a, b, c = vertices[faces].transpose(1, 0, 2)
    if np.any(np.linalg.norm(np.cross(b-a, c-a), axis=1) < 1.e-10):
        raise ValueError("degenerate surface")
    return vertices, faces


def unit(v):
    n = np.linalg.norm(v)
    if n < 1.e-6 or not np.isfinite(n):
        raise ValueError("invalid bone axis")
    return v/n


def angle(a, b):
    return float(np.degrees(np.arccos(np.clip(unit(a) @ unit(b), -1, 1))))


def anatomy(hand, verts, faces):
    bones = {row[0]: np.array(row[1:], dtype=float) for row in hand["bones"]}
    names = ["WristRig_L", "root", "cuff", "hand"] + [
        f"{digit}_{j:02d}" for digit in DIGITS for j in (1, 2, 3)]
    if ([row[0] for row in hand["bones"]] != names or
            not all(p.shape == (3,) and np.isfinite(p).all() for p in bones.values())):
        raise ValueError("expected the actual left grip rig")
    start, end = section_ranges(hand, len(faces))["Hand"]
    if end-start != 3552 or len(hand["weights"]) != len(verts):
        raise ValueError("incomplete Hand")
    weights = np.zeros((len(verts), len(names)), dtype=int)
    for i, row in enumerate(hand["weights"]):
        for index, weight in row:
            if (type(index) is not int or not 0 <= index < len(names) or
                    type(weight) is not int or weight <= 0 or weights[i, index]):
                raise ValueError("bad skin influence")
            weights[i, index] = weight
    if np.any(weights.sum(axis=1) != 65535):
        raise ValueError("bad weight sum")
    joints = np.array([bones[name] for name in names])
    attached = weights.argmax(axis=1)
    reach = np.linalg.norm(verts - joints[attached], axis=1)
    if np.any(reach[attached >= 4] > 5.):
        raise ValueError("finger skin detached from dominant joint")
    # Classify by dominant bone at triangle centroid, never by spatial
    # proximity or the shape of a material overlay.
    labels = weights[faces].sum(axis=1).argmax(axis=1)
    if np.bincount(labels[start:end], minlength=19).tolist() != (
            [0, 0, 96, 684] + [160, 160, 208]*4 + [200, 200, 260]):
        raise ValueError("unexpected Hand segmentation")
    native = np.arange(len(faces)) >= start
    palm = bones["hand"]
    x = unit(bones["index_01"] - bones["pinky_01"])
    z = unit(np.cross(x, bones["middle_01"] - palm))
    local = (verts-palm) @ np.stack([x, np.cross(z, x), z], axis=1)
    axes, pads = {}, {}
    thumb_tips = None
    for j, name in enumerate(DIGITS):
        base, mid, tip = (bones[f"{name}_{i:02d}"] for i in (1, 2, 3))
        if not all(3.0 < np.linalg.norm(v) < 5.0 for v in (mid-base, tip-mid)):
            raise ValueError(f"{name} invalid joint length")
        ids = np.unique(faces[native & (labels == 6+3*j)])
        r = np.linalg.norm(verts[ids]-tip, axis=1)
        if not 1 < r.max() < 5:
            raise ValueError(f"{name} skin detached from joint")
        # Average the distal cap, removing duplicate seam vertices.
        pad = np.unique(verts[ids[r >= r.max()-.20]].round(5), axis=0).mean(axis=0)
        pads[name] = (local[ids], verts[ids])
        if name == "thumb":
            thumb_tips = (pad, ids)
            for key, axis in (("base", tip-base), ("distal", pad-tip), ("overall", pad-base)):
                axes[key+"ElevationDeg"] = 90-angle(axis, [0, 0, 1])
            axes["proximalBendDeg"] = angle(mid-base, tip-mid)
            axes["distalBendDeg"] = angle(tip-mid, pad-tip)
    return labels, native, pads, axes, thumb_tips


def verify_collector(source, candidate):
    """Accept the original Swift or precisely the PT116 seat_cells edit."""
    if source == candidate:
        return
    old, faces = mesh(source)
    new, triangles = mesh(candidate)
    if faces.shape != triangles.shape or new.shape != old.shape:
        raise ValueError("unexpected Swift collector counts")
    moved = np.zeros(len(old), dtype=bool)
    for side in (-1, 1):
        for i in range(6):
            center = [7.486-.486*i, side*3.887, .618]
            cell = (np.abs(old-center) < [.1506, .0946, .3816]).all(axis=1)
            # Blender can flip bevel diagonals within the displaced lamps.
            # Preserve the complete vertex multiset and isolated face count.
            expected = old[cell] - [.324*i, side*.062, 0.]
            if (len(np.unique(expected, axis=0)) != 56 or
                    sorted(map(tuple, new[cell].round(5))) != sorted(map(tuple, expected.round(5)))):
                raise ValueError("unexpected Swift lamp shape or placement")
            for indices in (faces, triangles):
                inside = cell[indices]
                if inside.all(axis=1).sum() != 108 or inside.any(axis=1).sum() != 108:
                    raise ValueError("cannot isolate Swift inserts")
            moved |= cell
    if (not np.array_equal(faces[~moved[faces[:, 0]]], triangles[~moved[triangles[:, 0]]]) or
            not np.allclose(old[~moved], new[~moved], atol=.00002, rtol=0)):
        raise ValueError("Swift geometry changed beyond the 12 lamps")

def uv_correspondence(before, after, side):
    """Match posed, oriented triangles, independent of seam duplication and LOD ordering."""
    old, a = mesh(before)
    new, b = mesh(after)
    if before["sections"] != after["sections"] or a.shape != b.shape:
        raise ValueError(f"{side} changed sections")
    start, end = section_ranges(before, len(a))["Hand"]
    if end-start != 3552:
        raise ValueError(f"{side} missing native Hand")
    # Exact common point labels. Rotate each triangle to its lowest label
    # without reversing winding, and retain section identity during sorting.
    _, keys = np.unique(np.vstack((old, new)), axis=0, return_inverse=True)
    sections = np.repeat(np.arange(len(before["sections"])), [n for _, _, n in before["sections"]])

    def ordered(faces, ids):
        tri = ids[faces]
        corner = (tri.argmin(1)[:, None] + np.arange(3)) % 3
        code = np.column_stack((sections, np.take_along_axis(tri, corner, axis=1)))
        unique, order = np.unique(code, axis=0, return_index=True)
        if len(order) != len(faces) or len(np.unique(faces)) != len(ids):
            raise ValueError(f"{side} duplicate faces or unused splits")
        return unique, np.take_along_axis(faces, corner, axis=1)[order]

    origin, source = ordered(a, keys[:len(old)])
    revised, target = ordered(b, keys[len(old):])
    if not np.array_equal(origin, revised):
        raise ValueError(f"{side} changed triangle surface or winding")

    def influences(hand, count):
        rows = hand["weights"]
        if len(rows) != count:
            raise ValueError("weight count mismatch")
        return [tuple(sorted(tuple(pair) for pair in row)) for row in rows]

    w, q = influences(before, len(old)), influences(after, len(new))
    if any(w[i] != q[j] for i, j in zip(source.flat, target.flat)):
        raise ValueError(f"{side} changed skin influence")
    u, v = np.array(before["uv"]), np.array(after["uv"])
    if (u.shape != (len(old), 2) or v.shape != (len(new), 2)
            or not np.isfinite(v).all() or not np.isfinite(u).all()):
        raise ValueError(f"{side} malformed UVs")
    changed = (u[source] != v[target]).any(axis=2).any(axis=1)
    # The palm is the connected Hand component touching the cuff. A finger
    # cap can be entirely palm-weighted, so a weight-only mask is insufficient.
    native = source[start:]
    palm = np.asarray([any(j == 2 for j, _ in row) for row in w])[native].any(axis=1)
    points = origin[start:, 1:]
    while True:
        overlap = np.isin(points, points[palm]).any(axis=1)
        if np.array_equal(overlap, palm):
            break
        palm = overlap
    if (palm.sum() != 528 or changed[:start].any() or changed[start:][palm].any()
            or not changed.any() or len(old) == len(new)):
        raise ValueError(f"{side} expected new digit UVs and splits only")
    uv = v[target[start:]]
    def area(tri):
        return np.linalg.det(tri[:, 1:] - tri[:, :1])
    signed = area(uv)
    if (uv.min() < 0 or uv.max() > 1 or np.ptp(uv, axis=1).max() > .025
            or np.abs(signed).min() < 1.e-12 or (signed * area(u[native]) <= 0).any()):
        raise ValueError(f"{side} out-of-bounds, collapsed or flipped Hand UVs")
    return source, target, int(changed.sum())


def layout(hand):
    return hand["sections"], hand["weights"], hand["uv"], hand["f"]


def compare_uv_pose(before, after, side, match):
    if before["bones"] != after["bones"]:
        raise ValueError(f"{side} changed joint pose")
    if not match:
        source, target, changed = uv_correspondence(before, after, side)
        match.update(source=source, target=target, changed=changed,
                     baseline=layout(before), candidate=layout(after))
    elif match["baseline"] != layout(before) or match["candidate"] != layout(after):
        raise ValueError(f"{side} inconsistent UV revision across samples")
    source, target = match["source"], match["target"]
    original, revised = np.asarray(before["v"]), np.asarray(after["v"])
    if (len(revised) != len(after["weights"]) or
            not np.array_equal(original[source], revised[target])):
        raise ValueError(f"{side} changed posed surface")
    # Use the candidate's physical points with the original indexing. This
    # keeps both the distal RMS sample weights and the PT116 landmark fixed.
    points = np.empty_like(original)
    points[source] = revised[target]
    return points


def take(pattern, state, uv_trial=None):
    if Path(pattern).is_dir():
        pattern = str(Path(pattern) / "OwnerGrip-*.json")
    paths = sorted(glob.glob(pattern))
    if len(paths) != len(FRAMES) or len({Path(p).parent for p in paths}) != 1:
        raise ValueError(f"need one export per frame {FRAMES}: {pattern}")
    results = []
    recording = not state
    matches = {"left": {}, "right": {}}
    for f, path in zip(FRAMES, paths):
        data = json.loads(Path(path).read_text(encoding="utf-8-sig"))
        if (data["mesh"] != "SM_Swift158" or data["frame"] != f or
                type(data["engine"]) is not int or data["engine"] <= 0 or
                Path(path).name != f"OwnerGrip-{f:03d}.json" or data["units"] != "UE collector cm"):
            raise ValueError(f"wrong Swift sample {path}")
        camera = np.asarray(data["camera"])
        if (camera.shape != (4, 3) or not np.isfinite(camera).all() or
                np.linalg.det(camera[1:] - camera[0]) < 1.e-6 or not 1 < data["fov"] < 179):
            raise ValueError("bad first-person projection")
        hand = data["left"]
        vertices, faces = mesh(hand)
        if uv_trial is not None:
            if recording:
                uv_trial[f] = data
            else:
                prior = uv_trial[f]
                if any(prior[k] != data[k] for k in ("body", "rotor", "camera", "muzzle", "fov")):
                    raise ValueError(f"assembly or projection changed at frame {f}")
                for side in matches:
                    aligned = compare_uv_pose(prior[side], data[side], side, matches[side])
                    if side == "left":
                        vertices = aligned
                    uv_trial[side] = dict(changedFaces=matches[side]["changed"],
                                          before=len(prior[side]["v"]), after=len(data[side]["v"]))
                hand = prior["left"]
                faces = np.asarray(hand["f"])
        uv = np.asarray(hand["uv"])
        if uv.shape != (len(vertices), 2) or not np.isfinite(uv).all():
            raise ValueError("bad grip UVs")
        static, triangles = mesh(data["body"])
        signature = (layout(hand), data["fov"])
        if f == FRAMES[0]:
            if len(triangles) != 30660:
                raise ValueError("unexpected Swift body")
            collector = data["body"]
            if not state:
                state.append((collector, signature))
            else:
                verify_collector(state[0][0], collector)
            clock = data["engine"]-f
        if signature != state[0][1] or data["body"] != collector:
            raise ValueError("different grip topology, skin or static body")
        if data["engine"]-f != clock:
            raise ValueError("inconsistent engine clock")
        labels, native, pads, angles, tips = anatomy(hand, vertices, faces)
        joints = np.array([row[1:] for row in hand["bones"]])
        cap, ids = tips
        if len(state) == 1:
            state.append(int(ids[np.argmax(np.linalg.norm(vertices[ids]-joints[16], axis=1))]))
        outer = vertices[state[1]]
        angles["referenceVertex"] = state[1]
        points = project(np.vstack((joints[16:19], cap, outer)), camera, data["fov"])
        for name, begin, end in (("base", 0, 2), ("overall", 0, 4), ("distal", 1, 4),
                                 ("distalCenter", 1, 3), ("tip", 2, 3)):
            dx, dy = points[end, :2]-points[begin, :2]
            angles[name+"ScreenLeanDeg"] = float(np.degrees(np.arctan2(-dx, -dy)))
        body = static[triangles]
        lo, hi = body.min(axis=1), body.max(axis=1)
        if f == FRAMES[0]:
            reference = pads
        angles["distalGapCm"] = nearest(vertices[faces[(labels == 18) & native]], body, lo, hi)
        digits = {}
        for j, name in enumerate(DIGITS):
            pick = (labels-4)//3 == j
            gap = nearest(vertices[faces[pick & native]], body, lo, hi)
            full = nearest(vertices[faces[pick & ~native]], body, lo, hi, limit=gap)
            digits[name] = dict(skinCm=gap, allCm=full)
            for k, label in enumerate(("palmRmsCm", "weaponRmsCm")):
                delta = pads[name][k] - reference[name][k]
                digits[name][label] = float(np.sqrt(dot(delta, delta).mean()))
        clear = nearest(vertices[faces[labels < 4]], body, lo, hi, limit=.03) >= .03
        results.append(dict(frame=f, digits=digits, thumb=angles, palmAndCuffClear=clear))
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline")
    parser.add_argument("candidate")
    parser.add_argument("--hand-uv-only", action="store_true",
                        help="compare a digit-only UV repair to a seated reference with identical motion")
    parser.add_argument("--check", action="store_true",
                        help="require clearance, seated fingers, forward thumb lean and finger "
                        "motion. Require improvement unless checking an identical pose with new UVs")
    parser.add_argument("--lean", type=float, nargs=2, metavar=("MIN", "MAX"),
                        help="additional distal screen lean study goal in degrees, e.g. --lean 30 40")
    parser.add_argument("--max-gap", type=float, default=.5,
                        help="maximum ring and little contact gap in cm, default .5")
    args = parser.parse_args()
    if (args.lean and not 0 < args.lean[0] < args.lean[1] < 90) or not .03 < args.max_gap < 1:
        parser.error("expected positive, increasing lean under 90 and .03 < max gap < 1")
    state = []
    uv_trial = {} if args.hand_uv_only else None
    try:
        base = take(args.baseline, state, uv_trial)
        trial = take(args.candidate, state, uv_trial)
    except (ValueError, TypeError, KeyError, OSError) as error:
        parser.error(f"invalid grip evidence: {error}")
    issues = []
    for a, b in zip(base, trial):
        for name, digit in b["digits"].items():
            digit["skinDeltaCm"] = digit["skinCm"]-a["digits"][name]["skinCm"]
            if digit["allCm"] < .03:
                issues.append([b["frame"], name, "clearance"])
            if name in ("ring", "pinky") and (digit["skinCm"] > args.max_gap or
                                             (not args.hand_uv_only and digit["skinDeltaCm"] >= 0)):
                issues.append([b["frame"], name, "contact"])
        if not b["palmAndCuffClear"]:
            issues.append([b["frame"], "palm/cuff", "clearance"])
        lean = b["thumb"]["distalScreenLeanDeg"]
        b["thumb"]["distalGainDeg"] = lean-a["thumb"]["distalScreenLeanDeg"]
        if b["thumb"]["distalGapCm"] > .4:
            issues.append([b["frame"], "thumb", "contact"])
        if (not 0 < lean < 90 or (not args.hand_uv_only and b["thumb"]["distalGainDeg"] <= 0)
                or b["thumb"]["distalCenterScreenLeanDeg"] <= 0):
            issues.append([b["frame"], "thumb", "distal lean"])
        if args.lean and not args.lean[0] <= lean <= args.lean[1]:
            issues.append([b["frame"], "thumb", "study target"])
    for name in DIGITS[:-1]:
        if max(row["digits"][name]["palmRmsCm"] for row in trial) < .01:
            issues.append([None, name, "no sampled finger motion"])
    report = dict(baseline=base, candidate=trial, issues=issues)
    if args.hand_uv_only:
        report["uvRevision"] = {key: uv_trial[key] for key in ("right", "left")}
    print(json.dumps(report, allow_nan=False))
    if args.check and issues:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
