"""Author two periodic 13.75 cm material tiles. Pure Python, no image inputs."""
from math import cos, sin, tau, sqrt, floor, hypot
from pathlib import Path
from random import Random
import struct
import sys

SIDE = 512
AREA = SIDE * SIDE


def index(x, y):
    return y % SIDE * SIDE + x % SIDE


def save(path, pixels):
    header = struct.pack("<BBB5xHHHHBB", 0, 0, 2, 0, 0, SIDE, SIDE, 24, 32)
    data = bytearray(header)
    for red, green, blue in pixels:
        data.extend(round(255 * min(1, max(0, value))) for value in (blue, green, red))
    assert len(data) == 18 + 3 * AREA
    path.write_bytes(data)


def field(rng, width, height):
    # Smooth, periodic noise in [-.5, .5] at a chosen physical scale.
    cells = [[rng.random() - .5 for _ in range(width)] for _ in range(height)]
    def coords(count):
        for i in range(SIDE):
            pos = i * count / SIDE
            a = floor(pos)
            t = pos - a
            yield a, (a + 1) % count, t*t*(3 - 2*t)
    cols = list(coords(width))
    for top, bottom, ty in coords(height):
        line = [a + (b-a)*ty for a, b in zip(cells[top], cells[bottom])]
        for left, right, tx in cols:
            yield line[left] + (line[right] - line[left])*tx


def scratches(rng):
    # Shallow tool marks with tapered ends. Wrap all four sides of the tile.
    cuts = [0.] * AREA
    for _ in range(135):
        x, y = rng.randrange(SIDE), rng.randrange(SIDE)
        angle = rng.uniform(-.45, .45) + rng.choice((0, 0, tau*.25))
        dx, dy = cos(angle), sin(angle)
        length = rng.randrange(8, 66)
        depth = rng.uniform(.25, 1)
        for i in range(length * 2):
            u, v = x + dx*i*.5, y + dy*i*.5
            force = depth * sin(tau * .25 * i / length)
            for a in (floor(u), floor(u)+1):
                for b in (floor(v), floor(v)+1):
                    p = index(a, b)
                    cuts[p] = max(cuts[p], force * (1 - hypot(a-u, b-v)))
    return cuts


def make(out, grip):
    rng = Random(19446 if grip else 6591)
    cut = [0.] * AREA if grip else scratches(rng)
    bloom = field(rng, 11, 11)
    middle = field(rng, 91, 91) if grip else field(rng, 16, 249)
    height, masks = [], []
    for i, (cloud, grain) in enumerate(zip(bloom, middle)):
        x, y = i % SIDE, i // SIDE
        fine = rng.random() - .5
        if grip:
            # Diamond knurl with a recessed, matte boundary around each pad.
            a, b = (cos(tau*(x+sign*y)/SIDE*22) for sign in (1, -1))
            pad = min(1, .89*(1 - max(a, b)))
            height.append(.35*pad + .035*fine + .055*grain)
            masks.append((.64 + .32*pad + .064*cloud, .95 - .19*pad + .08*grain, 0))
        else:
            height.append(.052*grain + .021*fine - .115*cut[i])
            masks.append((.92 + .061*cloud + .053*grain - .17*cut[i],
                          .55 + .18*cloud + .29*grain + .084*fine + .24*cut[i], 0))
    def normals():
        for y in range(SIDE):
            for x in range(SIDE):
                nx = (height[index(x-1, y)] - height[index(x+1, y)])*.5
                ny = (height[index(x, y-1)] - height[index(x, y+1)])*.5
                scale = .5 / sqrt(1 + nx*nx + ny*ny)
                yield .5 + nx*scale, .5 + ny*scale, .5 + scale
    stem = "T_MA_" + ("Grip" if grip else "Brushed")
    save(out / (stem + "_M.tga"), masks)
    save(out / (stem + "_N.tga"), normals())


if __name__ == "__main__":
    root = Path(sys.argv[1])
    root.mkdir(exist_ok=True, parents=True)
    for rubber in (False, True):
        make(root, rubber)
