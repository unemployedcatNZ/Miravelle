"""Checks for the client benchmark report. No client or GPU required."""
import csv
import json
import runpy
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

benchmark = runpy.run_path(str(Path(__file__).with_name("client-benchmark.py")))


class BenchmarkTest(unittest.TestCase):
    def test_land_setup(self):
        check = benchmark["check_land_setup"]
        samples = {key: dict(count=1) for key in
                   ("land_setup", "minimap_capture", "navigation_init", "map_heights")}
        report = dict(samples_ms=samples, marks_ms=dict(loading_present=10, burned_present=20))
        check(report, "burned")
        with self.assertRaisesRegex(ValueError, "waypoint"):
            check(report, "waypoint")
        report["marks_ms"]["waypoint_route"] = 18
        check(report, "waypoint")
        for key in samples:
            samples[key]["count"] = 2
            with self.assertRaisesRegex(ValueError, key):
                check(report, "island")
            samples[key]["count"] = 1
        for value in samples.values():
            value["count"] = 2
        check(report, "transition")
        for key in samples:
            if key != "map_heights":
                samples[key]["count"] = 3
        check(report, "logout")

    def test_paired_runner(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            out = root / "report"
            executables = [root / "before" / "Miravelle.exe", root / "after" / "Miravelle.exe"]
            for i, exe in enumerate(executables):
                (exe.parent / "assets").mkdir(parents=True)
                exe.write_bytes(b"client")
                (exe.parent / "assets" / "test").write_bytes(bytes(i))
            order = []

            def launch(command, cwd, **options):
                order.append(Path(command[0]))
                self.assertIn("--offline", command)
                marks = dict(scene_ready=100, first_control=200, island_present=200)
                samples = {k: dict(count=120, total=2000, p50=15, p95=20, p99=21, over_50=0)
                           for k in ("frame", "gpu_render", "render_thread", "update", "navigation_init")}
                data = dict(version=1, complete=True, peak_bytes=1024, skipped_gpu_queries=0,
                            width=1280, height=720, samples_ms=samples, marks_ms=marks)
                (cwd / "client-profile.json").write_text(json.dumps(data), encoding="utf-8")

            args = ["test", "--client", str(executables[1]), "--baseline", str(executables[0]),
                    "--scenarios", "island", "--repeats", "10", "--seconds", "2", "--out", str(out)]
            with patch("sys.argv", args), patch("subprocess.run", launch), patch("builtins.print"):
                benchmark["main"]()
            self.assertEqual(order, executables * 11)
            report = json.loads((out / "summary.json").read_text(encoding="utf-8"))
            self.assertEqual(report["installed_delta_bytes"], 1)
            self.assertFalse(report["scenarios"]["island"]["island_target_met"])
            with (out / "runs.csv").open(encoding="utf-8") as f:
                runs = list(csv.DictReader(f))
            self.assertEqual(len(runs), 22)
            self.assertEqual(runs[-1]["navigation_init_count"], "120")

    def test_comparison(self):
        builds = ["baseline", "candidate"]
        rows = []
        for i in range(11):
            for label in builds:
                value = 1000 if not i else 80 if label == "candidate" else 100
                rows.append(dict(scenario="island", build=label, run=i, resolution="1280x720",
                                 metrics=dict(scene_ms=value, control_ms=value, peak_MiB=300)))
        result = benchmark["summary"](rows, builds)["island"]
        self.assertEqual(result["candidate"]["first"]["scene_ms"], 1000)
        self.assertEqual(result["candidate"]["repeat"]["scene_ms"]["median"], 80)
        self.assertAlmostEqual(result["change_percent"]["scene_ms"], -20)
        self.assertTrue(result["island_target_met"])
        self.assertNotIn("island_target_met", benchmark["summary"](rows[:4], builds)["island"])
        rows[-1]["resolution"] = "800x600"
        with self.assertRaises(ValueError):
            benchmark["summary"](rows, builds)

    def test_transition(self):
        report = dict(version=1, complete=False, peak_bytes=1048576, skipped_gpu_queries=1,
                      marks_ms=dict(scene_ready=100, first_control=200, island_present=200, transition_start=500, mainland_present=750),
                      samples_ms={k: dict(count=50, total=550, p50=10, p95=15, p99=60, over_50=1)
                                  for k in ("frame", "gpu_render", "render_thread", "update")})
        with self.assertRaises(ValueError):
            benchmark["metrics"](report, "transition")
        report["complete"] = True
        values = benchmark["metrics"](report, "transition")
        self.assertEqual(values["transition_ms"], 250)
        self.assertEqual(values["peak_MiB"], 1)
        self.assertEqual(values["stalls"], 1)
        self.assertEqual(values["gpu_render_p99_ms"], 60)
        report["samples_ms"]["ground_upload"] = dict(total=2, count=1)
        report["samples_ms"]["ground_sampling"] = dict(total=2700, count=1)
        self.assertEqual(benchmark["metrics"](report, "transition")["ground_total_ms"], 2702)
        report["samples_ms"]["ground_load"] = dict(total=10, count=1)
        self.assertEqual(benchmark["metrics"](report, "transition")["ground_total_ms"], 2712)
        del report["samples_ms"]["ground_sampling"]
        self.assertEqual(benchmark["metrics"](report, "transition")["ground_total_ms"], 12)
        report["marks_ms"]["island_present"] = 600
        with self.assertRaises(ValueError):
            benchmark["metrics"](report, "transition")


if __name__ == "__main__":
    unittest.main()
