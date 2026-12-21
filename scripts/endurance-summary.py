"""Summarize -Endurance traces in driver-relative windows, separating the logout burst."""
import argparse
import csv
import math
import statistics
import sys
from collections import Counter, defaultdict
from contextlib import nullcontext
from pathlib import Path


def read(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        yield from csv.DictReader(stream)


def percentiles(histogram, name):
    count = sum(histogram.values())
    result = {name + "_samples": count}
    ordered = sorted(histogram.items())
    for p in (50, 95, 99):
        rank = math.ceil(count * p / 100)
        value = ""
        for sample, occurrences in ordered:
            rank -= occurrences
            if rank <= 0:
                value = sample
                break
        result[f"{name}_p{p}_ms"] = value
    return result


def summarise(folder, width):
    verify, = read(folder / "verified.csv")
    clients, = read(folder / "clients.csv")
    drain, = read(folder / "drain.csv")
    offset = float((folder / "driver-offset").read_text())
    players = int(clients["players"])
    duration = int(verify["duration_s"])
    if (int(verify["verified"]) != players or int(clients["joined"]) != players
            or int(clients["saved"]) != players or int(verify["sessions"]) or int(verify["pending"])
            or int(clients["lost"]) or int(clients["resumed"]) != int(clients["planned"])):
        raise ValueError(f"{folder}: incomplete run")
    ticks = list(read(folder / "ticks.csv"))
    journal = list(read(folder / "journal.csv"))
    saves = list(read(folder / "saves.csv"))
    events = list(read(folder / "connections.csv"))
    log = (folder / "world.log").read_text(errors="replace")
    if ("world_shutdown state=clean" not in log or any(row["failed"] != "none" for row in journal)
            or any(row["success"] != "1" for row in saves)
            or sum(row["kind"] == "logout" for row in saves) != players):
        raise ValueError(f"{folder}: incomplete or failed saves")
    first_logout = min(int(r["tick"]) for r in journal if r["kind"] == "logout")
    last_reply = max(int(r["reply_tick"]) for r in saves if r["kind"] == "logout")
    # Use tick IDs for publication and reply metrics so a slow logout never enters play percentiles.
    by_tick = {int(r["tick"]): r for r in ticks}
    windows = defaultdict(list)
    movements = defaultdict(Counter)
    actions = defaultdict(Counter)
    publications = defaultdict(list)
    jobs = defaultdict(list)

    def bucket(sec):
        return min(int(sec // width), (duration - 1) // width)

    for tick_id, tick in by_tick.items():
        sec = float(tick["sec"]) - offset
        if tick_id >= first_logout:
            if tick_id <= last_reply:
                windows["logout"].append(tick)
        elif sec >= 0:
            windows[bucket(sec)].append(tick)
            windows["play"].append(tick)
        else:
            continue
        tick["duration"] = float(tick["tick_ms"])
    # Bound memory even for multi-million-row movement traces.
    for r in read(folder / "latency.csv"):
        movements[bucket(float(r["sec"]))][round(float(r["move_ms"]), 1)] += 1
    for r in events:
        actions[bucket(float(r["sec"]))][r["event"]] += 1
    for key in list(movements):
        movements["play"].update(movements[key])
    for key in list(actions):
        actions["play"].update(actions[key])
    for rows, field, output in ((journal, "tick", publications), (saves, "reply_tick", jobs)):
        for r in rows:
            tick_id = int(r[field])
            sec = float(by_tick[tick_id]["sec"]) - offset
            if tick_id >= first_logout:
                output["logout"].append(r)
            elif sec >= 0:
                output[bucket(sec)].append(r)
                output["play"].append(r)

    if (not movements["play"] or not int(clients["attacks_sent"]) or not int(verify["gatherers"])
            or not any(int(t["fighting"]) for t in windows["play"])
            or not any(int(t["gathering"]) for t in windows["play"])
            or actions["play"]["planned"] != int(clients["planned"]) or actions["play"]["lost"]
            or actions["play"]["resumed"] != int(clients["resumed"]) or not actions["play"]["resumed"]):
        raise ValueError(f"{folder}: missing workload evidence")
    for key in ["play", *range(math.ceil(duration / width)), "logout"]:
        group = windows[key]
        if not group:
            raise ValueError(f"{folder}: missing ticks in {key}")
        window = f"{key * width}-{min(duration, (key + 1) * width)}" if isinstance(key, int) else key
        row = dict(scenario=folder.name, window_s=window, duration_s=duration, autosave_s=verify["autosave_s"])
        for field in ("rss_mib", "private_mib"):
            values = [float(t[field]) for t in group]
            row[field + "_median"] = round(statistics.median(values), 2)
            row[field + "_peak"] = round(max(values), 2)
        elapsed = float(group[-1]["sec"]) - float(group[0]["sec"])
        row["hz"] = round((len(group) - 1) / elapsed, 2) if key != "logout" and elapsed > 0 else ""
        row.update(percentiles(Counter(round(t["duration"], 2) for t in group), "tick"))
        row["over_50_ms"] = sum(t["duration"] > 50 for t in group)
        row.update(percentiles(movements[key], "move"))
        for field in ("online", "moving", "fighting", "gathering", "db_jobs", "pending", "failures"):
            row[field + "_peak"] = max(int(t[field]) for t in group)
        row["pending_end"] = group[-1]["pending"]
        for event in ("planned", "resumed", "lost"):
            row[event] = actions[key][event]
        row["jobs_ahead_peak"] = max((int(r["ahead"]) for r in jobs[key]), default="")
        for source, field, name in ((publications, "total_ms", "journal"), (publications, "flush_ms", "flush"),
                                    (jobs, "wait_ms", "wait"), (jobs, "write_ms", "write")):
            row.update(percentiles(Counter(round(float(r[field]), 3) for r in source[key]), name))
        row["run_movement_drops"] = log.count("of movement at once") if key == "play" else ""
        row["verified"] = verify["verified"] if key == "logout" else ""
        row["with_logs"] = verify["gatherers"] if key == "logout" else ""
        row["world_drain_ms"] = round(elapsed * 1000 + group[0]["duration"], 2) if key == "logout" else ""
        row["driver_drain_ms"] = drain["drain_ms"] if key == "logout" else ""
        yield row


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--window", type=int, default=30)
    parser.add_argument("-o", "--output", type=Path)
    args = parser.parse_args()
    folders = sorted(p.parent for p in args.root.glob("*/world.log"))
    if not folders or args.window <= 0:
        parser.error("Supply a completed run and a positive window length")
    results = [row for folder in folders for row in summarise(folder, args.window)]
    with (args.output.open("w", newline="", encoding="utf-8") if args.output else nullcontext(sys.stdout)) as stream:
        writer = csv.DictWriter(stream, fieldnames=results[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(results)
