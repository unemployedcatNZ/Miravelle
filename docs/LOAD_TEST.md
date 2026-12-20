# World server load test (issue #2)

**Start with a cap of 100 concurrent players per world on this hardware.** Players can gather in one place, so use the crowded case for sizing. At 100 in the square, 95% of ticks finished in 19.23 ms and 95% of sampled movement confirmations arrived within 46.44 ms. At 150, six ticks exceeded the 50 ms budget and movement p95 rose to 69.16 ms.

At 200 in the square, the world averaged 17.4 Hz. The server discarded backed-up movement 36 times. A player looking at the 39 ms p95 network RTT could still experience substantial lag, with movement confirmations reaching 1.64 seconds at p95. Spreading 200 players across the island brought movement p95 down to 49.09 ms with no queue drops.

The first place to profile is how the server builds and sends nearby player updates. Doubling the crowd from 50 to 100 increased outbound traffic from 11.2 to 39.85 Mbps. At 200, the crowded world used about one CPU core and sent 129.81 Mbps, compared with 0.41 cores and 36.43 Mbps when dispersed. Check available upload bandwidth before adopting the cap. Repeat on the intended host with sustained traffic and heavier combat before raising it.

## Ten short runs

All 1,050 characters joined and had a save recorded before shutdown. All 104 planned reconnects succeeded. There were no unexpected disconnects or reported save failures. Combat and gathering were active in every run. Combat activity was measured by counting characters swinging a weapon. Attack response time was not independently measured.

Tick, RTT and Move percentiles are in milliseconds. Visible peers is the average number of other players known to each connected character.

| Players | Layout | Visible peers | Hz | Tick p95 | Tick p99 | Over 50 ms | RTT p95 | Move p95 | Move p99 | Queue drops |
|---|---|---|---|---|---|---|---|---|---|---|
| 25 | crowded | 24.0 | 20.0 | 4.28 | 5.44 | 0 | 1.0 | 31.19 | 32.96 | 0 |
| 25 | dispersed | 4.1 | 20.0 | 3.13 | 4.07 | 0 | 2.0 | 31.09 | 32.32 | 0 |
| 50 | crowded | 49.0 | 20.02 | 8.59 | 11.4 | 0 | 2.0 | 38.33 | 39.91 | 0 |
| 50 | dispersed | 8.6 | 20.01 | 5.09 | 7.48 | 0 | 4.0 | 24.62 | 31.63 | 0 |
| 100 | crowded | 98.9 | 20.01 | 19.23 | 22.95 | 0 | 7.0 | 46.44 | 50.91 | 0 |
| 100 | dispersed | 18.7 | 19.97 | 7.58 | 11.79 | 1 | 4.0 | 36.53 | 39.76 | 0 |
| 150 | crowded | 148.9 | 19.98 | 45.07 | 53.66 | 6 | 10.0 | 69.16 | 77.61 | 0 |
| 150 | dispersed | 28.0 | 20.0 | 12.97 | 15.62 | 0 | 8.0 | 43.4 | 46.62 | 0 |
| 200 | crowded | 198.9 | 17.4 | 74.93 | 85.69 | 321 | 39.0 | 1637.34 | 1895.42 | 36 |
| 200 | dispersed | 38.1 | 20.0 | 21.4 | 25.7 | 1 | 8.0 | 49.09 | 54.77 | 0 |

| Players | Layout | Out Mbps | In Mbps | CPU cores | Peak MiB | Moving | Fighting | Gathering | Resumed | Saved |
|---|---|---|---|---|---|---|---|---|---|---|
| 25 | crowded | 3.31 | 0.38 | 0.077 | 18.8 | 22 | 2 | 3 | 2 | 25 |
| 25 | dispersed | 1.64 | 0.38 | 0.06 | 18.7 | 22 | 2 | 3 | 2 | 25 |
| 50 | crowded | 11.2 | 0.76 | 0.127 | 22.2 | 45 | 3 | 5 | 5 | 50 |
| 50 | dispersed | 4.03 | 0.75 | 0.084 | 21.9 | 45 | 3 | 5 | 5 | 50 |
| 100 | crowded | 39.85 | 1.53 | 0.37 | 30.3 | 90 | 5 | 10 | 10 | 100 |
| 100 | dispersed | 11.43 | 1.5 | 0.165 | 29.4 | 90 | 5 | 10 | 10 | 100 |
| 150 | crowded | 85.97 | 2.29 | 0.732 | 38.3 | 135 | 8 | 15 | 15 | 150 |
| 150 | dispersed | 21.99 | 2.26 | 0.286 | 35.3 | 135 | 8 | 15 | 15 | 150 |
| 200 | crowded | 129.81 | 2.89 | 0.997 | 46.1 | 176 | 10 | 20 | 20 | 200 |
| 200 | dispersed | 36.43 | 3.02 | 0.406 | 42.6 | 180 | 10 | 20 | 20 | 200 |

## Confirmation at 100 players

A separate 75-second crowded run used the normal 60-second autosave interval. The server averaged 20.0 Hz. Tick p95 was 22.19 ms and tick p99 was 28.85 ms. Movement confirmation p95 was 49.3 ms and network RTT p95 was 8.0 ms. All 100 characters saved, all ten planned reconnects succeeded and there were no unexpected disconnects or movement queue drops. The server averaged 0.359 CPU cores and 39.74 Mbps outbound, with a peak working set of 30.2 MiB.

## Save journal follow-up (issue #8)

With the journal enabled, a single tick writing all 100 snapshots took 400 ms in a crowded run. The initial fix in issue #8 staggered the first autosave across the second half of the configured interval. Each character then saves at the full interval. Logout and shutdown still save immediately.

A 22-second repeat with 100 players and a 15-second interval recorded 100 saves, 10 successful planned reconnects, no unexpected disconnects and no save failures. Tick p95 across all 446 ticks was 29.14 ms. Two ticks exceeded 50 ms, both before the first autosave. The longest tick was 115.89 ms. These short runs include other activity on the test host and do not isolate disk latency.

## Full-interval autosaves (issue #9)

The world now assigns each persistent character a recurring simulation tick across the whole interval. It chooses a least-used tick and keeps that reservation through reconnects. At 20 Hz the default 60 seconds provides 1,200 slots. Fractional periods round down to a whole tick with a minimum of one. Logout and shutdown journal the latest snapshot immediately. Pending writes retain the existing ordering and retry rules.

These Windows Release traces used 100 crowded players, a 15-second interval and a 22-second workload. The first two runs were recorded during issue #8. All three use the same load-summary window from the first to the last tick at 100 players. The earlier figures above used every tick.

| Schedule | Peak pending characters | Peak DB jobs after initial 5 s | Tick p95 | Slowest tick | Ticks over 50 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Synchronized | 100 | 99 | 60.57 ms | 399.93 ms | 42 |
| Second half (#8) | 2 | 1 | 29.24 ms | 115.89 ms | 2 |
| Full interval (#9) | 1 | 0 | 55.63 ms | 113.99 ms | 32 |

DB jobs are the maximum `db_peak` across complete monitoring windows after the first one. The initial windows included login and peaked at 100, 100 and 86 jobs respectively. An end-of-tick sample of zero means the worker had already drained by the sample. Pending characters include work awaiting confirmation on the simulation thread.

All 100 characters saved before shutdown and all ten reconnects succeeded in each run. Every complete 300-tick window in the new run contained 100 scheduled saves, with at most one per tick. The queue was smaller, but p95 was worse than the earlier half-interval run. Journal writes still flush on the simulation thread and these local tests do not isolate host contention.

A 40-second repeat used the same settings. All 473 rolling windows of 300 ticks contained exactly 100 autosaves. Pending saves and post-login worker jobs both peaked at one. All characters saved, all reconnects succeeded and no unexpected disconnects occurred. Tick p95 was 46.34 ms, but 30 ticks exceeded budget. The longest tick (308.78 ms) included a single autosave. Profiling journal flush latency separately from simulation time would help explain these stalls.

## Reproduce the test

Run these commands from the repository root in PowerShell. Use a Release build with PostgreSQL 15 or newer, Python 3 and UDP port 27699 free. The script prints a timestamped output folder. Substitute that folder on the last line.

```powershell
./scripts/build.ps1 -Preset release -LoadTest
./scripts/load-test.ps1
python scripts/load-summary.py build/load/<run-folder>
```

For a longer run with the normal one-minute save interval, use `./scripts/load-test.ps1 -Players 100 -Layouts crowded -Seconds 75 -Autosave 60`. The script accepts a list of player counts and either or both layouts. Pass `-PgBin` if PostgreSQL is installed outside Program Files. Run one matrix at a time.

## What ran

- The Windows Release build ran on an Intel Core i7-7700 with eight logical processors. A dedicated world process ran the regular WorldServer loop, the exported collision and resource maps, NPCs, combat, interest management and persistence. A second process ran independent encrypted ENet clients. Both ran on the same machine as the disposable PostgreSQL cluster.
- Each scenario used a fresh database. The driver seeded test characters and issued one-use tickets, bypassing password verification and the login UI. It checked the number of saved characters **before** ending the scenario. The test world listened only on loopback. No changes were made to live accounts or the default server cap.
- Each row covers one 22-second run with an autosave scheduled at 15 seconds of simulation time. The test targets 30 movement commands per second per character. About 10% gather at trees and 5% pursue pigs. The other characters follow circular routes, either around the village square or in six groups inland. Roughly 10% disconnect deliberately and return with a resume token. Actor counts are peaks and can occur on different ticks.
- The sample video was a separate 36-second crowded run with 50 simulated characters and one observing game client. The camera moved through the actual rendered world. Introductory labels were added in editing. The recording overhead is excluded from the benchmark.

## Reading the data

- **Tick** measures wall time in `WorldServer::Tick`, including simulation and outgoing updates. The 20 Hz target allows 50 ms per tick. Network servicing between ticks and measurement overhead are outside that duration, so also check achieved Hz. Tick and server resource statistics span the first to last tick at the target count, including intervening reconnects.
- **Save queue** uses the same first-to-last full-player window as tick time. `peak_pending` counts characters awaiting confirmation, including retries. `peak_db_jobs` samples queued and running database jobs of all kinds at tick end, matching [world monitoring](MONITORING.md). `peak_autosaves` counts the most scheduled snapshots taken in one tick, excluding retries and final saves. The last two fields are blank for older traces.
- **RTT** is the client's smoothed ENet round trip, sampled when a new movement sequence is confirmed. **Move** measures elapsed time from sending the latest command acknowledged by a player-state packet until processing that acknowledgement, including client polling. These samples include the join ramp. They exclude commands that never receive an acknowledgement. Each queue drop is an occasion on which the server discarded over two seconds of queued movement for one character.
- **CPU** is world process user plus kernel time divided by elapsed time, in logical cores. **Peak MiB** is the largest sampled process working set. **Out/In** are aggregate server UDP payload rates including ENet overhead, excluding IP/UDP headers. The driver and database compete for host resources but are excluded from the process counters.
- Results describe short local runs. They do not establish sustained capacity, WAN latency or player experience on other machines. The driver sends one command per movement packet and skips rendering and most client-side snapshot processing. Normal clients also resend unconfirmed inputs. Timing under overload includes contention on this host.
- Each scenario produces `clients.csv`, `latency.csv`, `ticks.csv` and process logs. Use the [summary CSV](load-results.csv) for all percentiles, activity peaks, errors and sample counts. Percentiles use the nearest rank. The preliminary dispersed runs that spawned characters offshore were discarded.
