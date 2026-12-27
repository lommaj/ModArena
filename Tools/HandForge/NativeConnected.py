"""Relax the grip's digit UVs without crossing the dressed actor's atlas cuts.

The first projection in ContactSkin fits each silhouette triangle separately.
Share the UV of each corner where possible, leaving a local seam where the
source atlas, finger hem or original texel area rules out a shared position.
"""
import numpy as np


def _islands(charts):
    # A shared point alone must not join two native UV islands.
    components = np.arange(len(charts))
    keys = np.unique(charts.reshape(-1, 2), axis=0, return_inverse=True)[1].reshape(-1, 3)
    pairs = np.stack((keys, np.roll(keys, -1, 1)), axis=-1).reshape(-1, 2)
    _, index, counts = np.unique(np.sort(pairs, axis=1), axis=0, return_inverse=True,
                                 return_counts=True)
    order = np.argsort(index.ravel())
    joined = order[np.repeat(counts == 2, counts)].reshape(-1, 2) // 3
    while True:
        low, high = np.sort(components[joined], axis=1).T
        if np.array_equal(low, high):
            return components
        np.minimum.at(components, high, low)
        components = components[components]


def crosses_border(uv, border, ignore=None, epsilon=1.e-15):
    """Separate each source border segment from the entire UV triangle."""
    lo, hi = border.min(axis=1), border.max(axis=1)
    cut = np.zeros(len(uv), dtype=bool) if ignore is None else ignore.copy()
    for start in range(0, len(uv), 128):
        batch = uv[start:start+128]
        maybe = ((batch.min(axis=1)[:, None] < hi) &
                 (batch.max(axis=1)[:, None] > lo)).all(axis=-1)
        i, j = np.where(maybe & ~cut[start:start+128, None])
        tri, seg = batch[i], border[j]
        vectors = np.concatenate((np.roll(tri, 1, axis=1)-tri, np.diff(seg, axis=1)), axis=1)
        normals = vectors[:, :, ::-1] * [1., -1.]
        u = normals @ tri.transpose(0, 2, 1)
        v = normals @ seg.transpose(0, 2, 1)
        overlap = np.minimum(u.max(axis=2)-v.min(axis=2), v.max(axis=2)-u.min(axis=2))
        cut[start+i[(overlap > epsilon).all(axis=1)]] = True
    return cut


class _HandAtlas:
    def __init__(self, geom, atlas):
        self.geom = geom
        self.lo, self.hi = atlas.min(axis=1), atlas.max(axis=1)
        domain = np.concatenate((atlas, np.ones((*atlas.shape[:2], 1))), axis=2)
        self.inverse = np.linalg.inv(domain)
        self.island = _islands(atlas)

    def project(self, centers):
        """Look up actor positions in cm, narrowing candidates by sorted U."""
        order = np.argsort(centers[:, 0])
        u = centers[order, 0]
        start = np.searchsorted(u, self.lo[:, 0]-1.e-7)
        end = np.searchsorted(u, self.hi[:, 0]+1.e-7)
        count = end - start
        i = np.repeat(np.arange(len(count)), count)
        j = order[np.arange(len(i)) + np.repeat(end-np.cumsum(count), count)]
        v = centers[j, 1]
        near = (v >= self.lo[i, 1]-1.e-7) & (v <= self.hi[i, 1]+1.e-7)
        i, j = i[near], j[near]
        weights = np.einsum('ni,nij->nj', np.c_[centers[j], np.ones(len(j))], self.inverse[i])
        inside = weights.min(axis=1) >= -1.e-7
        xyz = np.full((len(centers), 3), np.nan)
        island = np.full(len(centers), -1, dtype=int)
        xyz[j[inside]] = np.einsum('ni,nij->nj', weights[inside], self.geom[i[inside]])
        island[j[inside]] = self.island[i[inside]]
        return xyz, island


def _area(uv):
    return np.linalg.det(uv[:, 1:]-uv[:, :1]) * .5


def _base_color(path):
    # Use the same 2K BGR export as the outfit material. Conversion of the
    # sRGB values to linear light would hide visible seams in dark fabric.
    with path.open('rb') as stream:
        header = stream.read(18)
    if (header[:3] != bytes((0, 0, 2)) or
            header[12:18] != bytes((0, 8, 0, 8, 24, 0))):
        raise ValueError(f'Expected a bottom-up 2048x2048 24-bit TGA at {path}')
    return np.memmap(path, dtype=np.uint8, offset=18, mode='r', shape=(2048, 2048, 3))


def _protect_edges(faces, original, result, color_path):
    """Restore both incident faces if the refinement creates a visible seam."""
    # Match the two opposite traversals of every physical edge, including
    # masked hems, face changes and cuts between separate atlas islands.
    directed = np.stack((faces, np.roll(faces, -1, 1)), axis=2).reshape(-1, 2)
    _, index, counts = np.unique(np.sort(directed, axis=1), axis=0, return_inverse=True,
                                 return_counts=True)
    if not np.all(counts == 2):
        raise ValueError('Contact skin needs closed digit and palm surfaces')
    i, j = np.argsort(index.ravel()).reshape(-1, 2).T
    if not np.array_equal(directed[i], directed[j, ::-1]):
        raise ValueError('Inconsistent contact skin triangle winding')
    a = np.stack((i, i//3*3+(i+1)%3), axis=1)
    b = np.stack((j//3*3+(j+1)%3, j), axis=1)
    color = _base_color(color_path)
    t = np.linspace(0., 1., 7)[None, :, None]

    def sample(edge):
        p = np.clip(edge[:, :1]*(1.-t)+edge[:, 1:]*t-.5, 0., 2047.)
        pixel = np.minimum(p.astype(int), 2046)
        x, y = pixel.transpose(2, 0, 1)
        u, v = (p-pixel).transpose(2, 0, 1)[..., None]
        return (((1.-u)*color[y, x]+u*color[y, x+1])*(1.-v) +
                ((1.-u)*color[y+1, x]+u*color[y+1, x+1])*v)

    def score(uv, edges):
        left, right = uv[a[edges]], uv[b[edges]]
        length = np.linalg.norm(left-right, axis=2).max(axis=1)
        contrast = np.abs(sample(left)-sample(right)).mean(axis=2).max(axis=1)
        return contrast, length

    # Compare at Blender loop precision. Each rejection restores at least
    # one triangle permanently. Only its neighbors need to be rechecked.
    before = original.astype('f').astype('d').reshape(-1, 2)*2048.
    after = result.astype('f').astype('d').reshape(-1, 2)*2048.
    edges = np.arange(len(i))
    contrast, distance = score(before, edges)
    while len(edges):
        rgb, jump = score(after, edges)
        reject = ((rgb > 30.) & (contrast[edges] <= 30.)) | ((jump > 4.) & (distance[edges] <= 4.))
        if not reject.any():
            break
        bad = edges[reject]
        reset = np.unique(np.r_[i[bad], j[bad]]//3)
        result[reset] = original[reset]
        after.reshape(-1, 3, 2)[reset] = before.reshape(-1, 3, 2)[reset]
        edges = np.flatnonzero(np.isin(i//3, reset) | np.isin(j//3, reset))
    return result


def connect_digits(faces, movable, points, facing, geom, charts, border, corners, color_path):
    """Three weighted consensus passes. Work in the 2K actor map's texels."""
    atlas = _HandAtlas(geom, charts*2048.)
    border = border*2048.
    uv = corners[movable]*2048.
    origin = points[movable].mean(axis=1)
    physical, island = atlas.project(uv.mean(axis=1))
    if np.any(island < 0):
        raise ValueError('Initial digit centroid outside native hand')
    # Never worsen an existing miss over 5.2 mm. Check true distance as well
    # as the landmark plane so that folds cannot jump to the opposite side.
    limit = np.maximum(np.linalg.norm(physical[:, :2]-origin, axis=1)+.001, .52)
    groups = np.column_stack((faces[movable].ravel(), np.repeat(island, 3),
                              np.repeat(facing[movable], 3)))
    key = np.unique(groups, axis=0, return_inverse=True)[1].ravel()

    # Hold orientation and quarter-to-fourfold area relative to the original
    # transfer at both working precision and Blender loop precision.
    signed = _area(uv)
    stored = _area(uv.astype('f').astype('d'))
    minimum = .25*np.maximum(abs(signed), abs(stored))
    maximum = 4.*np.minimum(abs(signed), abs(stored))
    for _ in range(3):
        weight = np.repeat(np.clip(abs(_area(uv))**.2, .33, 1.8), 3)
        total = np.bincount(key, weight)
        mean = np.array([np.bincount(key, weight*q)/total for q in uv.reshape(-1, 2).T]).T
        proposal = mean[key].reshape(uv.shape)
        todo = np.flatnonzero(abs(proposal-uv).max(axis=(1, 2)) > 1.e-4)
        for alpha in (1., .8, .6, .4, .2):
            if not len(todo):
                break
            test = (uv[todo]+alpha*(proposal[todo]-uv[todo])).astype('f').astype('d')
            area = _area(test)
            # An originally compressed silhouette face can still move toward
            # its neighbors. Contract about its new center before validation.
            grow = abs(area) > maximum[todo]
            if grow.any():
                x = test[grow]
                center = x.mean(axis=1, keepdims=True)
                shrink = np.sqrt(.994*maximum[todo[grow]]/abs(area[grow]))
                test[grow] = (center+(x-center)*shrink[:, None, None]).astype('f').astype('d')
                area = _area(test)
            keep = (np.sign(area) == np.sign(signed[todo])) & (abs(area) > .00048)
            keep &= (abs(area) >= minimum[todo]) & (abs(area) <= maximum[todo])
            keep &= np.ptp(test, axis=1).max(axis=1) < 39.
            keep &= ~crosses_border(test, border, epsilon=1.e-12)
            xyz, ix = atlas.project(test.mean(axis=1))
            keep &= ix == island[todo]
            keep &= np.linalg.norm(xyz-physical[todo], axis=1) <= .68
            keep &= np.linalg.norm(xyz[:, :2]-origin[todo], axis=1) <= limit[todo]
            uv[todo[keep]] = test[keep]
            todo = todo[~keep]
    result = corners.copy()
    result[movable] = uv/2048.
    return _protect_edges(faces, corners, result, color_path)
