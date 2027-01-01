"""Repeatable local Release client benchmarks. See docs/CLIENT_BENCHMARK.md."""
import argparse
import csv
import hashlib
import json
import statistics
import subprocess
from pathlib import Path

SCENARIOS = {
    "menu": [],
    "island": ["--offline"],
    "mainland": ["--offline", "--quest", "the_king_across_the_sea", "complete", "--spawn", "1060", "-30"],
    "burned": ["--offline", "--quest", "the_hero_returns", "complete"],
    "transition": ["--offline", "--benchmark-transition"],
    "logout": ["--offline", "--benchmark-logout"],
    "waypoint": ["--offline", "--quest", "the_hero_returns", "complete",
                 "--waypoint", "-7", "-65", "--moveto", "-7", "-65", "--map"],
}


def describe(exe):
    assets = exe.parent / "assets"
    if not exe.is_file() or not assets.is_dir():
        raise ValueError(f"Expected a client and adjacent assets at {exe}")
    files = [exe, *exe.parent.glob("*.dll"), *assets.rglob("*")]
    return {"sha256": hashlib.sha256(exe.read_bytes()).hexdigest(),
            "installed_bytes": sum(p.stat().st_size for p in files if p.is_file())}


def check_land_setup(report, scenario):
    marks, samples = report["marks_ms"], report["samples_ms"]
    changes = {"transition": 2, "logout": 3}.get(scenario, 1)
    for name in ("land_setup", "minimap_capture", "navigation_init", "map_heights"):
        expected = min(changes, 2) if name == "map_heights" else changes
        actual = samples.get(name, {}).get("count", 0)
        if actual != expected:
            raise ValueError(f"{scenario} expected {expected} {name} samples, got {actual}")
    if scenario in ("burned", "waypoint") and not marks["loading_present"] < marks["burned_present"]:
        raise ValueError("Expected the loading screen before first burn")
    if scenario == "waypoint" and "waypoint_route" not in marks:
        raise ValueError("Missing launch waypoint or route")


def metrics(report, scenario):
    if report["version"] != 1 or not report["complete"]:
        raise ValueError("Client stopped before the benchmark completed")
    marks, samples = report["marks_ms"], report["samples_ms"]
    screen = {"transition": "mainland", "logout": "menu", "waypoint": "burned"}.get(scenario, scenario)
    values = {"scene_ms": marks["scene_ready"], "present_ms": marks[screen + "_present"],
              "peak_MiB": report["peak_bytes"] / 2**20, "skipped_gpu": report["skipped_gpu_queries"]}
    if scenario != "menu":
        values["control_ms"] = marks["first_control"]
    if scenario == "logout" and not marks["mainland_present"] < marks["menu_present"]:
        raise ValueError("Expected logout after mainland arrival")
    if scenario in ("transition", "logout"):
        if not marks["island_present"] < marks["transition_start"] <= marks["mainland_present"]:
            raise ValueError("Expected island, crossing and mainland in that order")
        values["transition_ms"] = marks["mainland_present"] - marks["transition_start"]
    for key in ("frame", "gpu_render", "render_thread", "update"):
        for stat in ("p50", "p95", "p99"):
            values[f"{key}_{stat}_ms"] = samples[key][stat]
    values["frames"] = samples["frame"]["count"]
    values["route_ms"] = samples["frame"]["total"]
    values["stalls"] = samples["frame"]["over_50"]
    for key in ("island_build", "mainland_build", "chunk_split", "mesh_upload", "ground_load", "ground_sampling",
                "ground_upload", "map_heights", "map_upload", "minimap_capture", "navigation_init", "land_setup"):
        if key in samples:
            values[key + "_ms"] = samples[key]["total"]
            values[key + "_count"] = samples[key]["count"]
    # Comparable across the serial baseline, a baked load and a failed read followed by fallback.
    if "ground_upload" in samples:
        values["ground_total_ms"] = sum(values.get(key + "_ms", 0) for key in
                                        ("ground_load", "ground_sampling", "ground_upload"))
    return values


def summary(rows, builds):
    result = {}
    for scenario in sorted({r["scenario"] for r in rows}):
        group = [r for r in rows if r["scenario"] == scenario]
        if len({r["resolution"] for r in group}) > 1:
            raise ValueError(f"Resolution mismatch for {scenario}")
        info = result[scenario] = {}
        for label in builds:
            runs = [r for r in group if r["build"] == label]
            totals = {}
            for key in sorted({k for r in runs for k in r["metrics"]}):
                values = [r["metrics"][key] for r in runs[1:] if key in r["metrics"]]
                if values:
                    totals[key] = {"median": statistics.median(values), "min": min(values), "max": max(values)}
            info[label] = {"first": runs[0]["metrics"], "repeat": totals, "resolution": runs[0]["resolution"]}
        if "baseline" in builds:
            old, new = info["baseline"]["repeat"], info["candidate"]["repeat"]
            delta = info["change_percent"] = {
                k: 100 * (new[k]["median"] / v["median"] - 1)
                for k, v in old.items() if k in new and v["median"] > 0}
            if scenario == "island" and all(sum(r["build"] == b for r in group) >= 11 for b in builds):
                info["island_target_met"] = (delta["scene_ms"] <= -20 + 1e-9 and delta["peak_MiB"] <= 0
                                             and delta["control_ms"] < 0)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--client", type=Path, default=Path("build/release/bin/Miravelle.exe"))
    parser.add_argument("--baseline", type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--scenarios", nargs="+", choices=SCENARIOS,
                        default=["menu", "island", "mainland", "burned", "transition"])
    parser.add_argument("--check-land-setup", action="store_true", help="verify candidate land setup counts")
    parser.add_argument("--repeats", type=int, default=10, help="additional runs after the first")
    parser.add_argument("--seconds", type=int, default=90)
    args = parser.parse_args()
    if args.repeats < 0 or not 2 <= args.seconds <= 600 or len(set(args.scenarios)) != len(args.scenarios):
        parser.error("Use unique scenarios, 2-600 seconds and nonnegative repeats")
    if "logout" in args.scenarios and args.seconds < 3:
        parser.error("Logout requires at least three seconds")
    builds = {"candidate": args.client.resolve()}
    if args.baseline:
        builds = {"baseline": args.baseline.resolve(), **builds}
    manifest = {key: describe(exe) for key, exe in builds.items()}
    args.out.mkdir(parents=True, exist_ok=False)
    rows = []
    for scenario in args.scenarios:
        for i in range(args.repeats + 1):
            for label, exe in builds.items():
                work = args.out / f"{scenario}-{i:02}-{label}"
                work.mkdir()
                print(work, flush=True)
                command = [str(exe), *SCENARIOS[scenario], "--time", "12", "--weather", "clear",
                           "--benchmark-seconds", str(args.seconds)]
                subprocess.run(command, cwd=work, check=True, timeout=args.seconds + 180)
                data = json.loads((work / "client-profile.json").read_text(encoding="utf-8"))
                if args.check_land_setup and label == "candidate":
                    check_land_setup(data, scenario)
                rows.append({"scenario": scenario, "build": label, "run": i,
                             "resolution": f"{data['width']}x{data['height']}", "metrics": metrics(data, scenario)})
                if rows[-1]["metrics"]["route_ms"] + 1 < args.seconds * 1000:
                    raise ValueError(f"Frame samples do not cover the route in {work}")
    results = {"builds": manifest, "seconds": args.seconds, "repeats": args.repeats,
               "scenarios": summary(rows, builds)}
    if args.baseline:
        results["installed_delta_bytes"] = manifest["candidate"]["installed_bytes"] - manifest["baseline"]["installed_bytes"]
    (args.out / "summary.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    with (args.out / "runs.csv").open("w", newline="", encoding="utf-8") as output:
        fields = sorted({key for row in rows for key in row["metrics"]})
        writer = csv.DictWriter(output, ["scenario", "build", "run", "resolution", *fields])
        writer.writeheader()
        for row in rows:
            writer.writerow({**{k: row[k] for k in ("scenario", "build", "run", "resolution")}, **row["metrics"]})
    for scenario, report in results["scenarios"].items():
        for label in builds:
            series = report[label]
            values = {k: v["median"] for k, v in series["repeat"].items()} or series["first"]
            kind = "repeat median" if args.repeats else "single run"
            print(f"{scenario} {label} ({kind})  scene {values['scene_ms']:.0f} ms  "
                  f"present {values['present_ms']:.0f} ms  frame p95 {values['frame_p95_ms']:.2f} ms  "
                  f"peak {values['peak_MiB']:.0f} MiB")
        if "island_target_met" in report:
            print("Island milestone", "met" if report["island_target_met"] else "missed")
    print(args.out / "summary.json")


if __name__ == "__main__":
    main()
