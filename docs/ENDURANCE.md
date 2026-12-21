# Multiplayer endurance

## Results

**Keep the 100-player cap.** With 200 players crowded together, the server discarded
1,561 movement queues after they exceeded two seconds. At the same player count spread across
the island, it discarded none. Both 100-player runs also missed the 100 ms movement p95 target.
The cap limits exposure to overload. It does not guarantee the target under sustained load.

| Players | Layout | Hz | Tick p95 / p99 ms | Movement p95 / p99 ms | Movement queues dropped |
| ---: | --- | ---: | ---: | ---: | ---: |
| 100 | Crowded | 17.99 | 67.91 / 177.98 | 683.9 / 711.8 | 0 |
| 100 | Dispersed | 19.84 | 18.89 / 56.31 | 455.2 / 481.3 | 0 |
| 200 | Crowded | 17.30 | 94.61 / 141.10 | 1,868.4 / 2,050.4 | 1,561 |
| 200 | Dispersed | 19.95 | 23.20 / 31.09 | 50.1 / 57.5 | 0 |

**Persistence held across all four trials.** All 600 characters autosaved before logout and matched
their final snapshots after shutdown. All 60 gatherers retained logs. All 180 planned reconnects
succeeded, with no unexpected disconnects, failed saves, remaining session claims or pending journals.

| Players | Layout | Play journal p95 ms | Peak pending in play | Peak pending at logout | World drain ms | Private MiB, early → late |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 100 | Crowded | 47.45 | 1 | 100 | 642.94 | 21.70 → 21.74 |
| 100 | Dispersed | 12.79 | 1 | 100 | 761.98 | 19.84 → 19.81 |
| 200 | Crowded | 6.71 | 1 | 200 | 1,172.21 | 38.74 → 38.71 |
| 200 | Dispersed | 4.72 | 1 | 200 | 1,003.27 | 34.06 → 34.03 |

Early and late memory are median private commit during seconds 30–60 and 120–150.
No trial showed sustained growth after the first 30 seconds. The database worker initially peaked
at 95–200 jobs during login. After the first window it had at most one outstanding job at tick end
until logout. The slowest movement occurred without a sustained database backlog.

**Where to investigate next.** In the crowded 200-player run, movement p95 increased from
1,035 ms in the first window to 1,990 ms at 60–90 seconds. Even when simulation recovered to
19.51 Hz in the final window, movement p95 was still 1,152 ms. Profile pending movement age and
snapshot delivery together. Crowded players had about 199 visible peers each versus 38 dispersed
when at least 95% of players were connected. These runs cannot isolate the cause. In particular,
the dispersed 100-player trial had worse movement latency and slower journal writes than the
dispersed 200-player trial. Repeat on separate server and client machines before changing capacity.

## Environment and workload

Windows 11 Home build 26300, Intel Core i7-7700 at 3.60 GHz (4 cores, 8 logical processors), 16 GB RAM,
KIOXIA KBG40ZNV256G NVMe storage. The Release world, encrypted loopback clients and disposable PostgreSQL 18
cluster shared this machine. Each trial used a fresh database and a separate disabled-login account and
ticket for each character. The 200-player limit applies only to the load driver. The normal cap stays at 100.

Each scenario ran for 150 seconds of driver time with a 30-second simulation autosave interval.
The driver targets 30 input commands per second per player. Most follow circular paths,
5% pursue pigs and 10% chop trees. The crowded layout concentrates movers around the village.
The dispersed layout splits movers into six groups. Fighters and gatherers use their activity sites in both.
Characters use the [populated save profile](SAVE_QUEUE.md), including eight bank stacks and twelve completed quests.

Every 45 seconds starting at 20 seconds, the same 10% of clients disconnect and resume with a token
over a ten-second window. The driver avoids starting a reconnect in the last ten seconds.
At the end, all clients request logout in one pass. The driver waits for confirmation and checks session release.
After the world shuts down, a fresh database connection reloads each character and compares position, yaw
and the entire encoded progress message against the server's immutable final save snapshot.
Position tolerance is 0.001 world units and yaw tolerance is 0.0001 radians. The test also requires persisted
logs from gathering, zero pending sessions, no remaining recovery snapshots and a clean shutdown.

## Repeat the run

Use the [load test prerequisites](LOAD_TEST.md) and run from the repository root in PowerShell.
The first two commands reproduce the published matrix. Substitute the printed results directory on the last line.

```powershell
./scripts/build.ps1 -Preset release -LoadTest
./scripts/load-test.ps1 -Endurance -Seconds 150 -Autosave 30
python scripts/endurance-summary.py build/load/<timestamp> -o endurance.csv
```

For 15 minutes per scenario with the normal 60-second autosave period, use
`./scripts/load-test.ps1 -Endurance`. Select one scenario with `-Players 200 -Layouts crowded`.
Allow at least two minutes and two autosave periods. The maximum is two hours per scenario.
Scenarios run sequentially on loopback port 27699. Keep the host idle and allow space for raw latency traces.

## Reading the time series

The [CSV](endurance-results-52.csv) contains one play summary, consecutive 30-second windows and
a logout row per scenario. Change the window size with `--window`. Tick and movement samples include
the admission ramp and reconnects. Tick timestamps use the end of the tick, aligned to driver start
using the Windows uptime counter. The last window includes any delay before the first logout tick.
The logout row runs from the first logout journal tick through the last logout save reply.
Database jobs are grouped by reply tick and file publications by write tick.

- Tick duration measures world work. Movement latency measures time until the client processes a new
  authoritative sequence acknowledgement. Missing acknowledgements and sequences outside the 256-command
  history do not contribute. The log records discarded movement queues separately.
- Percentiles use nearest rank. Samples are rounded to 0.01 ms for ticks, 0.1 ms for movement
  and 0.001 ms for journal and database operations. An empty percentile means no samples.
- RSS is the world process working set. Private memory is Windows private commit. Both are in MiB.
  Compare medians after warm-up. Logout includes retained snapshots for the verification step.
- Database depth is sampled both at tick end (running plus queued jobs) and at save submission
  (jobs ahead). Pending saves count characters awaiting confirmation. Journal duration includes
  serialization and write-through replacement. Flush is one part of that duration.
- Driver drain includes servicing disconnected clients. World drain measures the simulation's logout
  and confirmation interval. Play summary and window rows overlap and must not be added together.

## Limits

These trials are longer than the earlier 22-second capacity runs but cannot establish long-term memory
stability or internet performance. Simulation time falls behind wall time under overload, reducing the
number of autosaves. Host contention, file flushes and client polling all affect the measured latency.
The persistence check tests what the world saved. It cannot detect an action the world never accepted.
