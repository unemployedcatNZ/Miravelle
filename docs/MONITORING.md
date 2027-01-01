# World server monitoring

Every five seconds the world server writes a timestamped `world_metrics` line to the console and to `logs/server.log` under the process working directory. The log starts fresh on each launch. Copy it before restarting if you need the history. To follow a Release server started from its bin directory, run this from the repository root.

```powershell
Get-Content ./build/release/bin/logs/server.log -Tail 100 -Wait |
    Select-String 'world_metrics|world_recovered|Save failed'
```

## Diagnose a slowdown

Compare adjacent windows around the reported time. `alerts` lists all triggered conditions. A warning repeats each affected window. The first clear window logs `world_recovered`. These alerts go to the logs only.

| Alert | Trigger | What to inspect |
| --- | --- | --- |
| `tick` | At least 5% of ticks exceeded budget or one took twice the budget or longer | Compare `tick_avg_ms`, `tick_max_ms`, `overruns` and achieved `hz` against 50 ms and 20 Hz at the default rate. Check whether `players` rose at the same time. |
| `rtt` | Peer p95 at least 150 ms | Compare `rtt_p50_ms` and `rtt_p95_ms` with tick time and disconnects. If ticks are healthy, investigate transport and client conditions. |
| `backlog` | Oldest pending save reached five seconds during the window | Check `oldest_s`, `pending_saves` and `db_jobs` across windows. A brief queue spike during autosave is normal. Persistent growth warrants checking database locks and worker throughput. |
| `save` | At least one failed character write | Find the corresponding `Save failed` line. Check that retries occur and pending saves drain. A failed attempt can recover. |

Counters reset each window. `window_s` uses elapsed wall time. `ticks` counts completed updates. Tick durations cover the simulation and network work inside Tick, excluding waits and network servicing between ticks. A stalled world cannot report until it resumes.

- `players` is the current connected character count. RTT percentiles sample smoothed ENet round trips across those peers at window end. Both values are zero in an empty world. Movement acknowledgement can lag even with low RTT.
- `disconnects` counts lost established sessions. `logouts` counts explicit exits and `replacements` counts connections displaced by a resume or another login. Rejected handshakes and server shutdown are excluded.
- `db_jobs` includes queued and running jobs of all kinds. `pending_saves` counts distinct characters awaiting write confirmation, including retry backoff. `oldest_s` measures elapsed time since the earliest outstanding save request. New snapshots and failed attempts do not restart that wait. `db_peak` and `oldest_peak_s` are the highest end-of-tick samples in the window.
- `journal_pending` counts queued, active and completed file operations awaiting acknowledgement. `journal_peak` is the highest end-of-tick count in the window. `journal_oldest_s` measures the oldest outstanding operation. A rising `journal_pressure_total` means the world reached 128 outstanding operations and had to consume the oldest result before accepting another. Check local storage latency, free space and permissions.
- `save_failures` counts failed attempts. `save_retries` counts actual resubmissions after failure. `retries_per_s` divides those retries by elapsed seconds.

## Verify alerts and recovery

Use the [load test prerequisites](LOAD_TEST.md#reproduce-the-test) and run from the repository root.

```powershell
./scripts/build.ps1 -Preset release -LoadTest
./scripts/load-test.ps1 -VerifyMonitoring
```

This mode runs ten local players for 28 seconds. It installs a trigger only in the fresh disposable test database. The first autosave waits six seconds and fails once. The script verifies the backlog and save warnings, a retry, a reconnect, ten saved characters and a clear final window. Inspect `crowded-10/world.log` in the printed results folder. Expect `oldest_peak_s` above five seconds even if the queue has already drained by report time.

To exercise simulation pressure separately, run `./scripts/load-test.ps1 -Players 200 -Layouts crowded -Seconds 40 -Autosave 10` and inspect `crowded-200/world.log`. Whether this triggers a tick warning depends on host speed. Autosave uses simulation time, so allow extra wall time for the save check on an overloaded host. The regression suite checks tick and RTT thresholds with synthetic samples independent of machine speed.
