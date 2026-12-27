"""Run with python -B Tools/HandForge/TestNativeConnected.py (NumPy)."""
import unittest
from unittest.mock import patch

import numpy as np

import NativeConnected as nc


class NativeConnectedTests(unittest.TestCase):
    def test_islands_join_only_on_whole_edges(self):
        atlas = np.array([[[0, 0], [1, 0], [0, 1]],
                          [[1, 0], [1, 1], [0, 1]],
                          [[1, 1], [2, 1], [2, 2]]], dtype=float)
        a, b, c = nc._islands(atlas)
        self.assertEqual(a, b)
        self.assertNotEqual(b, c)
        geom = np.dstack((atlas * 2, np.ones((3, 3))))
        hit, island = nc._HandAtlas(geom, atlas).project(np.array(
            [[1.75, 1.25], [0.25, 0.25], [0.75, 0.75], [1.25, 1.75]]))
        np.testing.assert_array_equal(island, [c, a, b, -1])
        np.testing.assert_allclose(hit[:3], [[3.5, 2.5, 1], [.5, .5, 1], [1.5, 1.5, 1]])
        self.assertTrue(np.isnan(hit[3]).all())

    def test_interior_border_and_tangency(self):
        # Even when all corners lie on valid fabric, a thin notch can
        # intrude into the middle of a face. Edge-only contact is legal.
        border = np.array([[[1., 0.], [1., 1.]]])
        uv = np.array([[[0., 0.], [2., 0.], [1., 2.]],
                       [[1., 0.], [2., 0.], [1., 2.]],
                       [[0., 2.], [2., 2.], [1., 1.]]])
        np.testing.assert_array_equal(nc.crosses_border(uv, border), [True, False, False])
        mask = np.array([False, True, False])
        np.testing.assert_array_equal(nc.crosses_border(uv, border, mask), [True, True, False])
        self.assertFalse(mask[0])

    def test_protect_edges(self):
        # Two tetrahedra. The first loses a bad edit. The second may keep
        # its continuous UV shift. A broad revert would silently lose both.
        faces = np.array([[0, 2, 1], [0, 1, 3], [1, 2, 3], [2, 0, 3]])
        faces = np.vstack((faces, faces + 4))
        points = np.array([[1., 1.], [3., 1.], [2., 2.], [2., 3.]]) + .5
        orig = points[faces % 4] / 2048.
        image = np.zeros((16, 16, 3), dtype=np.uint8)
        for shift, intensity in [(2, 240), (6, 0)]:
            with self.subTest(shift=shift), patch.object(nc, '_base_color', return_value=image):
                image[:, 4:] = intensity
                trial = orig.copy()
                trial[0, :, 0] += shift / 2048.
                trial[4:, :, 1] += 1 / 2048.
                expected = trial.copy()
                expected[0] = orig[0]
                actual = nc._protect_edges(faces, orig, trial, None)
                np.testing.assert_array_equal(actual, expected)
        # A 7-vs-2 jump resets its two faces. Their restored coordinates
        # now force both neighbors (6 and 5 vs zero) to reset in turn.
        image.fill(0)
        trial = orig.copy()
        trial[:4, :, 0] += np.array([7, 6, 5, 2])[:, None] / 2048.
        with patch.object(nc, '_base_color', return_value=image):
            np.testing.assert_array_equal(nc._protect_edges(faces, orig, trial, None), orig)
        for bad in (faces[:-1], np.vstack((faces[:1, ::-1], faces[1:]))):
            with self.assertRaises(ValueError):
                nc._protect_edges(bad, orig, orig.copy(), None)


if __name__ == '__main__':
    unittest.main()
