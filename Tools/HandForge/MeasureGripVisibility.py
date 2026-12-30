"""Depth-test OwnerGrip-*.json at 1280x720. Requires Python 3 and NumPy.

python MeasureGripVisibility.py "C:/MA-Work/Playtests158/PT103/Study/*/OwnerGrip-045.json"
Prints JSON lines. Projected counts include self-occlusion. Visible counts also
include the other opaque meshes. Pixel-center geometry only, two-sided,
no HUD, alpha, temporal filtering or post FX. Not a contact or fidelity test.
For roster hands, each side's "outfit" counts only the Outfit material.
Its sleeve and dorsal counts split the material by rigid cuff/hand attachment.
The "contact" counts cover only the Hand material, including weighted joints.
"character" is the disjoint union of Outfit and Hand. Percentages are of all
grip pixels on that side. Legacy hands omit the fields they do not support.
"""
import argparse
import glob
import json
from pathlib import Path

import numpy as np

WIDTH, HEIGHT = 1280, 720
PARTS = ("body", "rotor", "right", "left")


def project(vertices, camera, fov):
    # UE forward X, right Y, up Z. The four sampled points already include
    # the first-person lens correction. Apply only the ordinary horizontal FOV.
    eye = vertices @ (camera[1:] - camera[0]) + camera[0]
    if not np.isfinite(eye).all() or np.any(eye[:, 0] <= 0):
        raise ValueError("invalid geometry or crosses the eye plane")
    focal = WIDTH * .5 / np.tan(np.radians(fov * .5))
    inv = 1. / eye[:, 0]
    return np.column_stack((WIDTH * .5 + eye[:, 1] * focal * inv,
                            HEIGHT * .5 - eye[:, 2] * focal * inv, inv))


def bary(tri, pixels):
    a, b, c = tri.transpose(1, 0, 2)
    x = pixels % WIDTH + .5 - a[:, 0]
    y = pixels // WIDTH + .5 - a[:, 1]
    u, v = b - a, c - a
    area = u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]
    s = (x * v[:, 1] - y * v[:, 0]) / area
    t = (y * u[:, 0] - x * u[:, 1]) / area
    return np.column_stack((1. - s - t, s, t))


def raster(points, faces):
    """Return nearest inverse depth and original triangle at each pixel."""
    if faces.min() < 0 or faces.max() >= len(points):
        raise ValueError("face index out of range")
    tri = points[faces]
    u, v = tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]
    area = u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]
    lo = np.maximum(0, np.ceil(tri[:, :, :2].min(axis=1) - .5))
    hi = np.minimum((WIDTH-1, HEIGHT-1), np.floor(tri[:, :, :2].max(axis=1) - .5))
    ids = np.flatnonzero((hi >= lo).all(axis=1) & (np.abs(area) > 1.e-10))
    x, y = lo[ids].astype(int).T
    w, h = (hi[ids] - lo[ids] + 1).astype(int).T
    # Vectorize over bounded chunks of bounding-box samples, even for
    # individual triangles covering most of the screen.
    end = np.cumsum(w * h, dtype=np.int64)
    start = end - w * h
    depth = np.zeros(WIDTH * HEIGHT)
    winner = np.full(depth.shape, -1, dtype=np.int32)
    for i in range(0, int(end[-1]) if len(end) else 0, 100000):
        sample = np.arange(i, min(i + 100000, end[-1]))
        j = np.searchsorted(end, sample, side="right")
        k = sample - start[j]
        p = (y[j] + k // w[j]) * WIDTH + x[j] + k % w[j]
        face = ids[j]
        weights = bary(tri[face], p)
        inside = weights.min(axis=1) >= -1.e-10
        z = (weights[inside] * tri[face[inside], :, 2]).sum(axis=1)
        p, face = p[inside], face[inside]
        np.maximum.at(depth, p, z)
        closest = depth[p] == z
        winner[p[closest]] = face[closest]
    return depth, winner


def hem(vertices, points, bones):
    # Both the original ring and the roster rim lie 2.6 cm past the cuff joint
    # on its 9 cm axis, including the actual posed longitudinal stretch.
    c, h = np.array(bones["cuff"]), np.array(bones["hand"])
    axis = c - h
    length = np.linalg.norm(axis)
    if length <= 0:
        raise ValueError("zero cuff axis")
    axial = (vertices - c) @ axis / length
    cap = points[np.abs(axial - length * (2.6 / 9.)) < .025, :2]
    if len(np.unique(cap.round(3), axis=0)) < 24:
        raise ValueError("terminal cuff ring not identifiable")
    # Match ArenaProjectionProof::HemGap, requiring a single separating
    # axis for the entire terminal disc, including viewport corners.
    angle = np.arange(32) * np.pi / 16
    axes = np.stack([np.cos(angle), np.sin(angle)])
    center = np.array([WIDTH, HEIGHT]) * .5
    gap = ((cap - center) @ axes).min(axis=0) - center @ np.abs(axes)
    return round(float(gap.max()), 3)


def section_ranges(hand, face_count):
    end = 0
    slots = {}
    for slot, first, count in hand["sections"]:
        if (slot in slots or type(first) is not int or type(count) is not int
                or first != end or count <= 0):
            raise ValueError("duplicate or noncontiguous hand sections")
        end += count
        slots[slot] = first, end
    if end != face_count:
        raise ValueError("section ranges do not cover the entire hand")
    if "Outfit" not in slots:
        raise ValueError("missing Outfit section")
    if "Hand" in slots or len(slots) > 8:
        expected = ("Woven", "Rubber", "Leather", "Ceramic", "Binding",
                    "Titanium", "Signal", "Outfit", "Hand")
        if tuple(slots) != expected:
            raise ValueError("unexpected roster grip layout")
    return slots


def outfit_stats(hand, faces, front, visible, names, section):
    # The seals, meter and palm share these bones. Start from the actual
    # Outfit section before splitting by attachment, including hidden faces.
    if names.count("cuff") != 1 or names.count("hand") != 1:
        raise ValueError("missing or duplicate outfit bones")
    start, stop = section
    outfit = faces[start:stop]
    rigid = np.full(len(hand["weights"]), -1, dtype=np.int32)
    for vertex in np.unique(outfit):
        weights = hand["weights"][vertex]
        if (len(weights) != 1 or weights[0][1] != 65535
                or names[weights[0][0]] not in ("cuff", "hand")):
            raise ValueError("non-rigid or unexpected outfit influence")
        rigid[vertex] = weights[0][0]
    bones = rigid[outfit]
    if np.any(bones != bones[:, :1]):
        raise ValueError("outfit triangle crosses the wrist")
    labels = np.full(len(faces), -1, dtype=np.int32)
    labels[start:stop] = bones[:, 0]
    pixel = labels[front]
    mask = pixel >= 0
    result = dict(projected=int(mask.sum()), visible=int((mask & visible).sum()))
    for part, bone in (("sleeve", "cuff"), ("dorsal", "hand")):
        index = names.index(bone)
        mask = pixel == index
        result[part] = dict(triangles=int((labels == index).sum()),
                            projected=int(mask.sum()), visible=int((mask & visible).sum()))
    if not result["sleeve"]["triangles"]:
        raise ValueError("missing outfit sleeve")
    return result


def contact_stats(faces, front, visible, names, skin, label, section):
    start, stop = section
    digits = ("thumb", "index", "middle", "ring", "pinky")
    required = {"cuff", "hand"} | {f"{d}_{i:02d}" for d in digits for i in range(1, 4)}
    influenced = skin[np.unique(faces[start:stop])].sum(axis=0) > 0
    if stop-start != 3552 or {names[i] for i in np.flatnonzero(influenced)} != required:
        raise ValueError("incomplete or unexpected Hand geometry")
    # One winner per pixel. A blended wrist or knuckle follows the same
    # perspective-correct dominant joint as the all-material regional counts.
    contact = (front >= start) & (front < stop)
    regions = {}
    groups = np.array([n.split("_")[0] for n in names])[label]
    for name in ("cuff", "hand", *digits):
        mask = contact & (groups == name)
        regions["palm" if name == "hand" else name] = dict(
            projected=int(mask.sum()), visible=int((mask & visible).sum()))
    return dict(triangles=stop-start, projected=int(contact.sum()),
                visible=int((contact & visible).sum()), regions=regions)


def hand_stats(hand, points, faces, winner, nearest, side, parts=PARTS):
    names = [bone[0] for bone in hand["bones"]]
    skin = np.zeros((len(points), len(names)))
    if len(hand["weights"]) != len(points):
        raise ValueError("missing skin weights")
    for i, influences in enumerate(hand["weights"]):
        for index, weight in influences:
            if not 0 <= index < len(names) or weight <= 0:
                raise ValueError("invalid skin influence")
            skin[i, index] += weight
    total = skin.sum(axis=1, keepdims=True)
    if np.any(total <= 0) or not np.isfinite(total).all():
        raise ValueError("empty or invalid skin weight")
    skin /= total
    p = np.flatnonzero(winner >= 0)
    idx = faces[winner[p]]
    # Perspective-correct dominant bone, then group digit segments.
    weights = bary(points[idx], p) * points[idx, 2]
    label = np.einsum("ij,ijk->ik", weights, skin[idx]).argmax(axis=1)
    visible = nearest[p] == parts.index(side)
    regions, bones = {}, {}
    for i, name in enumerate(names):
        if name.startswith("WristRig") or name == "root":
            continue
        mask = label == i
        count = int(mask.sum())
        shown = int((visible & mask).sum())
        bones[name] = shown
        record = regions.setdefault(name.split("_")[0], {"projected": 0, "visible": 0})
        record["projected"] += count
        record["visible"] += shown
    if sum(row["projected"] for row in regions.values()) != len(p):
        raise ValueError("root dominates a visible triangle")
    result = dict(projected=len(p), visible=int(visible.sum()),
                  hiddenBy={name: int((nearest[p] == i).sum())
                            for i, name in enumerate(parts) if name != side},
                  hemGapPx=hem(np.asarray(hand["v"]), points,
                               {b[0]: b[1:] for b in hand["bones"]}),
                  regions=regions, visibleByBone=bones)
    sections = hand.get("sections", [])
    if len(sections) >= 8 or any(row[0] in ("Outfit", "Hand") for row in sections):
        slots = section_ranges(hand, len(faces))
        result["outfit"] = outfit_stats(hand, faces, winner[p], visible, names, slots["Outfit"])
        if "Hand" in slots:
            if not result["outfit"]["dorsal"]["triangles"]:
                raise ValueError("missing dorsal on character hand")
            contact = contact_stats(faces, winner[p], visible, names, skin, label, slots["Hand"])
            result["contact"] = contact
            actor = {}
            for key in ("projected", "visible"):
                if sum(row[key] for row in contact["regions"].values()) != contact[key]:
                    raise ValueError("unclassified Hand pixels")
                actor[key] = contact[key] + result["outfit"][key]
                if actor[key] > result[key]:
                    raise ValueError("overlapping character sections")
                actor[key+"Pct"] = round(100.*actor[key]/result[key], 3) if result[key] else None
            result["character"] = actor
    return result


def measure(data, require_contact=False):
    camera = np.asarray(data["camera"], dtype=float)
    if camera.shape != (4, 3) or not 0 < data["fov"] < 180 or data["units"] != "UE collector cm":
        raise ValueError("invalid owner camera or units")
    depths, hands = [], {}
    single = data["mesh"] in ("SM_Flux158", "SM_Translocator158", "SM_Wrench158", "SM_RailPistol158")
    if single and "left" in data:
        raise ValueError("unexpected support hand")
    parts = PARTS[:-1] if single else PARTS
    for name in parts:
        part = data[name]
        points = project(np.asarray(part["v"]), camera, data["fov"])
        faces = np.asarray(part["f"])
        if (faces.ndim != 2 or faces.shape[1] != 3 or not len(faces)
                or not np.issubdtype(faces.dtype, np.integer)):
            raise ValueError("invalid triangle indices")
        depth, winner = raster(points, faces)
        depths.append(depth)
        if name in ("left", "right"):
            hands[name] = (part, points, faces, winner)
    nearest = np.argmax(depths, axis=0)
    result = dict(mesh=data["mesh"], frame=data["frame"])
    for side, args in hands.items():
        result[side] = hand_stats(*args, nearest, side, parts)
    if require_contact:
        if not all("contact" in result[side] for side in hands):
            raise ValueError("missing character Hand section")
        # This optional camera check is for the owner studies. Support fingers
        # may be behind the barrel. Count both grips together, ignoring the
        # wrist end of Hand so a long exposed sleeve cannot pass on its own.
        total = sum(result[side]["visible"] for side in hands)
        contacts = [result[side]["contact"] for side in hands]
        exposed = sum(c["visible"] - c["regions"]["cuff"]["visible"] for c in contacts)
        if not total or 5 * exposed < total:
            raise ValueError("less than 20% of visible grip pixels show Hand beyond the wrist")
        for region in ("palm", "thumb"):
            pixels = sum(c["regions"][region]["visible"] for c in contacts)
            if pixels < 16 or 100 * pixels < total:
                raise ValueError(f"too little visible textured {region} on this frame")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="+", help="OwnerGrip JSON file(s) or glob(s)")
    parser.add_argument("--require-contact", action="store_true",
                        help="Require Hand beyond the wrist on 20%% of visible grip pixels and "
                             "at least 1%% (minimum 16 pixels) each for palm and thumb")
    args = parser.parse_args()
    for pattern in args.paths:
        paths = sorted(glob.glob(pattern))
        if not paths:
            parser.error("no matching files: " + pattern)
        for path in paths:
            result = measure(json.loads(Path(path).read_text(encoding="utf-8-sig")), args.require_contact)
            print(json.dumps(dict(path=path, **result), allow_nan=False))
