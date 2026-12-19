"""Numerical checks for AS-10 reporting, independent of ngspice."""

import cmath
import math
import unittest

import linear


class LinearReportTest(unittest.TestCase):
    def test_log_interpolation_and_endpoint_roundoff(self):
        self.assertAlmostEqual(linear.interpolate([10, 1000], [-4, 2], 100), -1)
        self.assertEqual(linear.interpolate([10, 1000 - 1e-10], [0, 3], 1000), 3)
        with self.assertRaises(ValueError):
            linear.interpolate([10, 1000], [0, 3], 1001)

    def test_crossings_require_opposite_sides(self):
        self.assertEqual(linear.crossings([1, 10, 100], [-2, -3, -2]), [])
        self.assertEqual(linear.crossings([1, 10, 100], [-3, -2, -1]), [])
        low, high = linear.crossings([1, 100, 10000], [-6, 0, -6])
        self.assertEqual((low["direction"], high["direction"]), ("rising", "falling"))
        self.assertAlmostEqual(low["hz"], 10)
        self.assertAlmostEqual(high["hz"], 1000)
        self.assertEqual(high["bracket_hz"], [100, 10000])

    def test_exact_crossing_and_threshold_plateau(self):
        point, = linear.crossings([1, 10, 100], [-4, -3, 0])
        self.assertEqual(point["hz"], 10)
        plateau, = linear.crossings([1, 10, 100, 1000], [-4, -3, -3, 0])
        self.assertIsNone(plateau["hz"])
        self.assertEqual(plateau["bracket_hz"], [10, 100])

    def test_unwrap_preserves_the_initial_reference(self):
        phasors = [cmath.rect(1, math.radians(deg)) for deg in (170, -175, -150)]
        phases = linear.unwrap(phasors)
        for actual, expected in zip(phases, (170, 185, 210), strict=True):
            self.assertAlmostEqual(actual, expected)
        self.assertAlmostEqual(linear.wrap_deg(359), -1)

    def test_band_extrema_include_interpolated_edges(self):
        hz = [10, 100, 1000, 10000, 100000]
        candidate = [10 ** (db / 20) for db in (-10, 0, 0, 0, 10)]
        values = linear.error_stats(hz, candidate, [1] * len(hz), "audible")
        self.assertAlmostEqual(values["magnitude_db"], 10 * math.log10(20 / 100))
        self.assertEqual(values["magnitude_hz"], 20)


if __name__ == "__main__":
    unittest.main()
