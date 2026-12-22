"""Measure edge extension in the shoulder region using the game's skin matrices."""
import argparse
import json
from pathlib import Path
import numpy as np


def read_poses(path):
    matrices = {}
    for line in path.read_text().splitlines():
        frame, bone, *values = line.split()
        samples = matrices.setdefault(bone, [])
        if int(frame) != len(samples) or len(values) != 12:
            raise ValueError(f'Invalid sample for {bone} at {frame}')
        samples.append([float(value) for value in values])
    return {k: np.array(v).reshape(84, 3, 4) for k, v in matrices.items()}


def edges(faces):
    pairs = np.vstack([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    return np.unique(np.sort(pairs, axis=1), axis=0)


def measure(data, pairs, matrices):
    indices, mapping = np.unique(pairs.ravel(), return_inverse=True)
    a, b = mapping.reshape(-1, 2).T
    points = np.array([data[i][0] + [1.] for i in indices])
    weights = [data[i][1] for i in indices]
    poses = np.zeros((84, len(indices), 3))
    for bone in sorted(set().union(*weights)):
        w = np.array([d.get(bone, 0.) for d in weights])
        selected = np.flatnonzero(w)
        offsets = np.einsum('tab,nb->tna', matrices[bone], points[selected])
        poses[:, selected] += offsets * w[selected][None, :, None]
    rest = np.linalg.norm(points[a] - points[b], axis=1)
    peak = np.linalg.norm(poses[:, a] - poses[:, b], axis=2).max(axis=0) - rest
    if not np.all(np.isfinite(peak)):
        raise ValueError('Invalid deformation')
    return peak


def shoulders(data, faces):
    pairs = edges(faces)
    points = np.array([entry[0] for entry in data])
    x, _, z = points[pairs].mean(axis=1).T
    return pairs[(abs(x) >= 10) & (abs(x) < 42) & (z > 130) & (z < 164)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('geometry', type=Path, help='TestRosterShoulders export directory')
    parser.add_argument('motion', type=Path, help='RosterReview MeasureOnly output directory')
    args = parser.parse_args()
    failed = []
    print('Rig             Edges   P99 cm   Max cm   Over 2 cm')
    for name in ('Q3_Ranger', 'Q3_Visor', 'UT_Commando', 'UT_Xan',
                 'CS_CT', 'CS_T', 'Q3F_Trooper', 'Variant_Cryo'):
        data, faces = json.loads((args.geometry / f'{name}.json').read_text(encoding='utf-8'))
        pairs = shoulders(data, np.array(faces))
        matrices = read_poses(args.motion / f'SK_{name}.pose')
        growth = measure(data, pairs, matrices)
        p99 = np.percentile(growth, 99)
        peak = growth.max()
        count = np.count_nonzero(growth > 2)
        print(f'{name:<15} {len(pairs):5d} {p99:8.2f} {peak:8.2f} {count:11d}')
        # Regression limits for this specific motion. Ranger retains the approved skin.
        p99_limit, peak_limit = (2.6, 7.5) if name == 'Q3_Ranger' else (1.8, 4.0)
        if p99 > p99_limit or peak > peak_limit:
            failed.append(name)
    if failed:
        raise SystemExit('Check shoulder stretch on ' + ', '.join(failed))


if __name__ == '__main__':
    main()
