"""Summarise a load-test.ps1 result directory. Uses only the Python standard library."""
import csv
import math
import statistics
import sys
from pathlib import Path


def read_csv(path):
    with path.open(encoding="utf-8-sig") as stream:
        for row in csv.DictReader(stream):
            yield {key: float(value) for key, value in row.items()}


def percentiles(rows, key, prefix):
    values = sorted(row[key] for row in rows)
    return {f"{prefix}_p{p}": round(values[math.ceil(len(values) * p / 100) - 1], 2)
            for p in (50, 95, 99)}


def summarise(folder):
    clients = next(read_csv(folder / "clients.csv"))
    n = int(clients["players"])
    ticks = list(read_csv(folder / "ticks.csv"))
    # Exclude the initial login ramp and final teardown, keeping reconnects and autosaves.
    first = next(i for i, row in enumerate(ticks) if row["online"] >= n)
    last = max(i for i, row in enumerate(ticks) if row["online"] >= n)
    rows = ticks[first:last + 1]
    elapsed = rows[-1]["sec"] - rows[0]["sec"]
    samples = list(read_csv(folder / "latency.csv"))
    result = {"layout": folder.name.split("-")[0], **{k: int(v) for k, v in clients.items() if k != "seconds"}}
    result.update(seconds=round(elapsed, 2), hz=round((len(rows)-1) / elapsed, 2),
                  **percentiles(rows, "tick_ms", "tick"), over50=sum(r["tick_ms"] > 50 for r in rows),
                  **percentiles(samples, "rtt_ms", "rtt"), **percentiles(samples, "move_ms", "move"))
    for key in ("sent", "received"):
        delta = (int(rows[-1][key]) - int(rows[0][key])) % (2**32)
        result[key + "_mbps"] = round(delta * 8 / elapsed / 1e6, 2)
    result["cpu_cores"] = round((rows[-1]["cpu_sec"] - rows[0]["cpu_sec"]) / elapsed, 3)
    result["peak_mib"] = round(max(r["rss_mib"] for r in rows), 1)
    result["neighbors"] = round(statistics.mean(r["visible"] / max(1, r["online"]) for r in rows), 1)
    for key in ("moving", "fighting", "gathering", "pending", "failures"):
        result["peak_" + key] = int(max(r[key] for r in rows))
    result["tick_max"] = round(max(r["tick_ms"] for r in rows), 2)
    # Older runs include pending character counts but no per-tick worker samples.
    for key in ("autosaves", "db_jobs"):
        result["peak_" + key] = int(max(r[key] for r in rows)) if key in rows[0] else None
    log = (folder / "world.log").read_text(errors="replace")
    result["queue_drops"] = log.count("of movement at once")
    result["sea_resets"] = log.count("fell into the sea")
    result["samples"] = len(samples)
    for stage in ("simulation", "visibility", "assembly", "delivery"):
        key = stage + "_ms"
        if key in rows[0]:
            result.update(percentiles(rows, key, stage))
    if "attacks_sent" in clients:
        attacks = list(read_csv(folder / "attacks.csv"))
        result["attack_samples"] = len(attacks)
        result["attack_unconfirmed"] = result["attacks_sent"] - len(attacks)
        if attacks:
            result.update(percentiles(attacks, "attack_ms", "attack"))
        else:
            result.update(attack_p50=None, attack_p95=None, attack_p99=None)
    return result


if __name__ == "__main__":
    root = Path(sys.argv[1])
    folders = sorted(p.parent for p in root.glob("*/clients.csv"))
    results = sorted((summarise(f) for f in folders), key=lambda r: (r["players"], r["layout"]))
    if not results:
        sys.exit("No completed scenarios")
    writer = csv.DictWriter(sys.stdout, fieldnames=dict.fromkeys(key for row in results for key in row), lineterminator="\n")
    writer.writeheader()
    writer.writerows(results)
