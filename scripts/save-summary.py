"""Summarise one or more load-test.ps1 -SaveProfile scenario directories."""
import argparse
import csv
from contextlib import nullcontext
import math
import statistics
import sys
from pathlib import Path


def read(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.DictReader(stream))


def distribution(values):
    values.sort()
    return [len(values), round(statistics.median(values), 4),
            *(round(values[math.ceil(len(values) * p / 100) - 1], 4) for p in (95, 99, 100))]


def summarise(folder):
    client, = read(folder / "clients.csv")
    drain, = read(folder / "drain.csv")
    saves = read(folder / "saves.csv")
    players = int(client["players"])
    log = (folder / "world.log").read_text(errors="replace")
    drops = log.count("of movement at once")
    if "world_shutdown state=clean" not in log:
        raise ValueError(f"{folder}: missing clean shutdown")
    if (int(client["lost"]) or int(client["joined"]) != players or int(client["saved"]) != players
            or client["planned"] != client["resumed"] or any(s["success"] != "1" for s in saves)):
        raise ValueError(f"{folder}: incomplete run or failed writes")
    ticks = {int(r["tick"]): r for r in read(folder / "ticks.csv")}
    logout_ticks = {int(r["tick"]) for r in read(folder / "journal.csv") if r["kind"] == "logout"}
    if not logout_ticks:
        raise ValueError(f"{folder}: no logout burst")
    for kind in ("autosave", "logout"):
        rows = [s for s in saves if s["kind"] == kind]
        if len(rows) < players or (kind == "logout" and len(rows) != players):
            raise ValueError(f"{folder}: incomplete {kind} sample")
        row = [folder.parent.name, folder.name, drain["profile"], drain["bank_slots"], drain["quests"], kind]
        for field in ("ahead", "wait_ms", "write_ms"):
            stats = distribution([float(s[field]) for s in rows])
            row.extend(stats if field == "ahead" else stats[1:])
        if kind == "logout":
            first = min(float(s["posted_ms"]) for s in rows)
            last = max(sum(float(s[k]) for k in ("posted_ms", "wait_ms", "write_ms")) for s in rows)
            # The client may spend additional time servicing disconnections before it sees the marker.
            begin = ticks[min(logout_ticks)]
            end = ticks[max(int(s["reply_tick"]) for s in rows)]
            if int(end["pending"]) or int(end["online"]):
                raise ValueError(f"{folder}: world did not drain")
            world_ms = (float(end["sec"]) - float(begin["sec"])) * 1000 + float(begin["tick_ms"])
            row.extend([len(logout_ticks), round(last - first, 3), round(world_ms, 2), drain["drain_ms"]])
        else:
            row.extend(["", "", "", ""])
        row.append(drops)
        yield row


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folders", nargs="+", type=Path)
    parser.add_argument("-o", "--output", type=Path)
    args = parser.parse_args()
    results = [row for folder in args.folders for row in summarise(folder)]
    with (args.output.open("w", newline="", encoding="utf-8") if args.output else
          nullcontext(sys.stdout)) as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["run", "scenario", "profile", "bank_slots", "quests", "kind", "samples",
                         *(f"{metric}_{p}" for metric in ("ahead", "wait_ms", "write_ms")
                           for p in ("median", "p95", "p99", "max")),
                         "logout_ticks", "db_drain_ms", "world_drain_ms", "driver_drain_ms", "run_movement_drops"])
        writer.writerows(results)
