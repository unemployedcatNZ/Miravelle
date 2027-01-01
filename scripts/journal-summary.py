"""Group journal work by request tick and report clean shutdown times."""
import argparse
import csv
import math
import re
import statistics
import sys
from collections import Counter, defaultdict
from pathlib import Path


def read(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.DictReader(stream))


def summary(folders):
    samples = defaultdict(list)
    failures = Counter()
    for folder in folders:
        client, = read(folder / "clients.csv")
        ticks = {r["tick"]: r for r in read(folder / "ticks.csv")}
        log = folder / "world.log"
        if log.exists():
            clean = re.search(r"world_shutdown state=clean .*elapsed_ms=(\d+)", log.read_text(encoding="utf-8"))
            if not clean:
                raise ValueError(f"{folder}: no clean shutdown")
            samples["shutdown", "elapsed_ms"].append(int(clean[1]))
        attempts = defaultdict(list)
        for row in read(folder / "journal.csv"):
            attempts[row["tick"]].append(row)
        logouts = 0
        for tick, rows in attempts.items():
            kinds = {r["kind"] for r in rows}
            kind = next(iter(kinds)) if len(kinds) == 1 else "mixed"
            elapsed = float(ticks[tick]["tick_ms"])
            samples[kind, "tick_ms"].append(elapsed)
            samples[kind, "overrun_ms"].append(max(0, elapsed - 50))
            samples[kind, "journal_ms_per_tick"].append(sum(float(r["total_ms"]) for r in rows))
            samples[kind, "attempts_per_tick"].append(len(rows))
            for row in rows:
                action = row["kind"]
                logouts += action == "logout" and row["retry"] == "0"
                if row["failed"] != "none":
                    failures[action, row["failed"] + "_ms"] += 1
                    failures[action, "total_ms"] += 1
                for field in ("bytes", "serialize_ms", "write_ms", "flush_ms", "close_ms", "replace_ms", "total_ms", "latency_ms"):
                    if field == "latency_ms" and field not in row:
                        continue
                    value = float(row[field])
                    if value >= 0:  # skipped operations have no duration
                        samples[action, field].append(value)
        if logouts != int(client["players"]):
            raise ValueError(f"{folder}: expected one logout per player. Use -Journal and check the run completed.")
    for (kind, stage), values in sorted(samples.items()):
        values.sort()
        stats = [statistics.median(values), *(values[math.ceil(len(values) * p / 100) - 1] for p in (95, 99)), values[-1]]
        yield [kind, stage, len(values), *(round(x, 5) for x in stats),
               failures[kind, stage]]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folders", nargs="+", type=Path, help="scenario directories containing journal.csv")
    parser.add_argument("-o", "--output", type=Path)
    args = parser.parse_args()
    rows = list(summary(args.folders))
    stream = args.output.open("w", encoding="utf-8", newline="") if args.output else sys.stdout
    try:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["kind", "metric", "samples", "median", "p95", "p99", "max", "failures"])
        writer.writerows(rows)
    finally:
        if args.output:
            stream.close()
