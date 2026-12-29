#!/usr/bin/env python3
"""Synthetic receipt/control mutants, not vendor or compiler execution."""
import copy
import json
from pathlib import Path
import sys
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from qualify_esp_dsp_spectral import (NAMES, PEAKS, ENVELOPE, COMPONENT_LIMIT, ENERGY_ABS, ENERGY_REL,
                                      FIRST, HEADERS, HARNESS, TOOL, parse_result, environment, Rejected)


def synthetic():
    # Fabricated control for parser only. These are not observed spectral values.
    vectors = []
    for name, peak in zip(NAMES, PEAKS):
        admitted = peak <= ENVELOPE
        row = {"name": name, "preprocessed_peak": peak, "admitted": admitted,
               "vendor_calls": 3 if admitted else 0, "terminal": True}
        if admitted:
            energy = [0, 0, 0, 0]
            if name in ("bass", "mid", "treble"):
                energy[("bass", "mid", "treble").index(name)] = energy[3] = 50000000
            row.update(bins=512, max_error_lsb=0, reference_max_error_lsb=0,
                       max_energy_error_q30=0, max_energy_tolerance_fraction=0,
                       reference_max_energy_error_q30=0, reference_max_energy_tolerance_fraction=0,
                       output_fnv1a64="0"*16, repeat_equal=True, endpoints=True,
                       oracle_energy_q30=list(energy), energy_q30=list(energy), reference_energy_q30=list(energy))
        vectors.append(row)
    return {"schema": 1, "n": 512, "max_input_component": 8192, "tolerance_lsb": 5,
            "energy_abs_q30": 200000, "energy_relative": 0.02, "admitted": 8, "rejected": 4,
            "compared_bins": 4096, "vendor_calls": 24, "vectors": vectors, "status": "PASS",
            "hann_and_preprocessing": True, "canaries": True, "independent_bit_reversal": True,
            "endpoint_and_complex_rejects": True}


class SpectralFixtures(unittest.TestCase):
    def reject(self, value):
        with self.assertRaises(Rejected):
            parse_result(json.dumps(value))

    def test_control(self):
        self.assertEqual(parse_result(json.dumps(synthetic())), synthetic())
        self.assertEqual((ENVELOPE, COMPONENT_LIMIT, ENERGY_ABS, ENERGY_REL), (8192, 5, 200000, 0.02))

    def test_profile_mutants(self):
        for k, v in (("schema", True), ("n", 1024), ("max_input_component", 32767), ("tolerance_lsb", 24),
                     ("energy_abs_q30", 200001), ("energy_relative", 0.03), ("admitted", 12), ("rejected", 0),
                     ("compared_bins", 4095), ("vendor_calls", 25), ("status", "FAIL"), ("canaries", False),
                     ("hann_and_preprocessing", False), ("independent_bit_reversal", False),
                     ("endpoint_and_complex_rejects", False)):
            with self.subTest(key=k):
                result = synthetic()
                result[k] = v
                self.reject(result)

    def test_duplicate_and_nonfinite(self):
        raw = json.dumps(synthetic()).replace('"schema": 1', '"schema": 1, "schema": 1')
        with self.assertRaises(Rejected):
            parse_result(raw)
        for v in (float("nan"), float("inf"), -float("inf")):
            result = synthetic()
            result["vectors"][0]["max_error_lsb"] = v
            self.reject(result)

    def test_identity_and_coverage(self):
        for k, v in (("name", "unknown"), ("preprocessed_peak", 8193), ("admitted", False), ("bins", 511),
                     ("vendor_calls", 4), ("terminal", False), ("repeat_equal", False), ("endpoints", False),
                     ("output_fnv1a64", "xyz")):
            result = synthetic()
            result["vectors"][0][k] = v
            self.reject(result)
        result = synthetic()
        result["vectors"].pop()
        self.reject(result)
        result = synthetic()
        result["vectors"][2], result["vectors"][3] = result["vectors"][3], result["vectors"][2]
        self.reject(result)

    def test_excluded_vectors(self):
        for index in (7, 9, 10, 11):
            for k, v in (("admitted", True), ("vendor_calls", 1), ("preprocessed_peak", 8192),
                         ("terminal", False), ("output_fnv1a64", "0"*16)):
                result = synthetic()
                result["vectors"][index][k] = v
                self.reject(result)

    def test_component_limit_both_paths(self):
        for key in ("max_error_lsb", "reference_max_error_lsb"):
            for v in (24, 5.000001, -1, False, 10**100):
                result = synthetic()
                result["vectors"][0][key] = v
                self.reject(result)
            result = synthetic()
            result["vectors"][0][key] = 5
            self.assertEqual(parse_result(json.dumps(result)), result)

    def test_energy_absolute_and_relative_gate(self):
        # Positive 300,000 Q30 error passes only where relative 2% is larger.
        result = synthetic()
        row = result["vectors"][3]
        row["energy_q30"][3] += 300000
        row["max_energy_error_q30"] = 300000
        row["max_energy_tolerance_fraction"] = 0.3
        self.assertEqual(parse_result(json.dumps(result)), result)
        for prefix in ("", "reference_"):
            bad = copy.deepcopy(result)
            bad["vectors"][2][prefix+"energy_q30"][3] = 200001
            bad["vectors"][2][prefix+"max_energy_error_q30"] = 200001
            bad["vectors"][2][prefix+"max_energy_tolerance_fraction"] = 1.000005
            self.reject(bad)
            bad = copy.deepcopy(result)
            bad["vectors"][3][prefix+"energy_q30"][3] = 51000001
            bad["vectors"][3][prefix+"max_energy_error_q30"] = 1000001
            bad["vectors"][3][prefix+"max_energy_tolerance_fraction"] = 1.000001
            self.reject(bad)

    def test_energy_shapes_and_aggregate_binding(self):
        for key, value in (("oracle_energy_q30", [0]*3), ("oracle_energy_q30", [False,0,0,0]),
                           ("energy_q30", [0.0,0,0,0]), ("reference_energy_q30", [-1,0,0,0]),
                           ("max_energy_error_q30", 1), ("max_energy_tolerance_fraction", 0.01)):
            result = synthetic()
            result["vectors"][0][key] = value
            self.reject(result)

    def test_zero_and_dominant_observations(self):
        result = synthetic()
        result["vectors"][0].update(energy_q30=[0,0,0,1], max_energy_error_q30=1,
                                    max_energy_tolerance_fraction=1/200000)
        self.reject(result)
        result = synthetic()
        row = result["vectors"][3]
        row.update(oracle_energy_q30=[0,50000000,0,50000000], energy_q30=[0,50000000,0,50000000],
                   reference_energy_q30=[0,50000000,0,50000000])
        self.reject(result)

    def test_extra_fields(self):
        result = synthetic()
        result["physical"] = "PASS"
        self.reject(result)
        result = synthetic()
        result["vectors"][0]["raw_pcm"] = []
        self.reject(result)

    def test_owner_profile_and_source_allowlist(self):
        self.assertIn("detect_leaks=1", environment()["ASAN_OPTIONS"])
        self.assertEqual(len(set(FIRST)), len(FIRST))
        self.assertTrue(set((HARNESS, TOOL, *HEADERS)) <= set(FIRST))


if __name__ == "__main__":
    unittest.main()
