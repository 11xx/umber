"""Deterministic controls for timing attribution, order and tail retention."""
import copy
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import report


def fixture():
    rows = []
    stamp = 0
    for r in range(4):
        for i, (name, flags) in enumerate(report.CASES.items()):
            for order in range(2):
                arm = "B" if order ^ ((r + i) & 1) else "A"
                mode = flags if arm == "B" else 0
                for j in range(57):
                    delay = 200000 if name == "delay" and arm == "B" else 0
                    rows.append(dict(case=name, round=r, order=order, index=j, arm=arm,
                                     phase="first" if not j else "warmup" if j <= 8 else "steady",
                                     start_ns=stamp, build_ns=10, injected_ns=delay, draw_ns=100 if j else 999999,
                                     finish_ns=7777 if j == 56 else 100, gpu_ns=32 * (j % 5 + 1),
                                     flags=mode, placements=30 if mode else 0, plan_reuse=int(not mode), glyphs=960))
                    stamp += 2000000
    return rows


class Calibration(unittest.TestCase):
    def test_phase_and_clock_boundaries(self):
        result = report.frames(fixture())
        self.assertTrue(result["host_delay_resolved"])
        self.assertEqual(result["cases"]["delay"]["paired_delta_ns"]["work_ns"]["median"], 200000)
        a = result["cases"]["same"]["arms"]["A"]
        self.assertEqual(a["whole_plan_hits"], 192)
        self.assertEqual(a["steady"]["work_ns"], dict(n=192, median=210, p95=210, p99=7887, max=7887))
        self.assertEqual(a["gpu_observed_divisor_ns"], 32)
        self.assertEqual(result["first_draw"]["draw_ns"], 999999)
        self.assertEqual(result["cases"]["diagnostics"]["arms"]["B"]["whole_plan_hits"], 0)

    def test_corrupt_blocks(self):
        rows = fixture()
        for key, value in [("arm", "B"), ("phase", "warmup"), ("start_ns", 0), ("index", 8),
                           ("plan_reuse", 0), ("placements", 30), ("flags", 32), ("gpu_ns", 0),
                           ("glyphs", 959), ("draw_ns", -1)]:
            with self.subTest(key=key), self.assertRaises(ValueError):
                report.frames(rows[:9]+[dict(rows[9], **{key: value})]+rows[10:])
        with self.assertRaises(ValueError):
            report.frames(rows[:-1])

    def test_indistinguishable(self):
        rows = fixture()
        for row in rows:
            if row["case"] == "same" and row["arm"] == "B":
                row["finish_ns"] += 300000
        self.assertFalse(report.frames(rows)["host_delay_resolved"])

    def test_dispatch_quantization(self):
        rows = [dict(count=c, block=b, index=i, gpu_ns=1056 if not i else 1024 * (i + 1))
                for c in (1, 32) for b in range(4) for i in range(64)]
        result = report.compute_samples(rows, 1)["pooled"]
        self.assertEqual(result["following"]["observed_divisor_ns"], 1024)
        self.assertEqual(result["first"]["n"], 6)
        self.assertEqual(result["following"]["n"], 378)
        for invalid in [[], rows[:-1], rows+rows[:1], rows[:128]+rows[192:]]:
            with self.assertRaises(ValueError):
                report.compute_samples(invalid, 1)

    def test_reports(self):
        stats = dict.fromkeys(("min_ns", "p50_ns", "p95_ns", "p99_ns", "max_ns"), 20)
        scene = {"cpu": stats, "gpu": stats}
        run = dict(format="umber-autopsy/2", width=960, height=540, frame_count=1,
                   rounds=4, warmup=2, seed=7, gpu_available=True, gpu_samples=4,
                   clock={"available": False}, full=scene, floor=scene, profile="vk13/full")
        matrix = dict(format="umber-autopsy-compare/2", runs=[run, dict(run, profile="vk11/full")],
                      diffs=[dict(base_profile="vk13/full", candidate_profile="vk11/full")])
        self.assertEqual(report.cli_reports(run, matrix)["clocks_available"], [False]*3)
        bad = copy.deepcopy(matrix)
        bad["runs"][1]["gpu_samples"] = 3
        with self.assertRaises(ValueError):
            report.cli_reports(run, bad)


if __name__ == "__main__":
    unittest.main()
