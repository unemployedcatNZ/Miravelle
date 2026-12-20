# PostgreSQL outage and recovery tests

Run from PowerShell after building the matching test executable. The full isolated suite and Windows CI include the outage scenario. For the four interruptions alone, use the following command.

```powershell
./scripts/test-database.ps1 -Preset release -OutagesOnly
```

The runner creates a new cluster in a unique temporary directory, bound to a random loopback port. Pass `-PgBin` for a custom PostgreSQL installation. The login and world test servers use loopback UDP ports 27597 and 27598. Leave both ports free. The runner ignores `server.ini` and never controls the installed PostgreSQL service.

## What the test verifies

A separate database session locks the target table. The test waits for the server's conflicting lock request in `pg_locks` before signalling the PowerShell runner. The runner uses `pg_ctl -m fast` to abort open transactions and stop the temporary cluster. It restarts that same data directory only when the test requests recovery. The login and world server objects stay alive across their respective outages. Simulation ticks are driven explicitly so the test can inspect the database before a retry.

| Interrupted operation | Expected behaviour |
| --- | --- |
| Account lookup | The login client receives a refusal with no characters. The same connection can authenticate after restart and obtain a play ticket. |
| Character load | The bank read stalls after inventory has loaded. The world rejects the partial character without sending welcome or progress. A new ticket loads the complete character. |
| Autosave | The bank write stalls after the character and inventory writes. The player stays connected, deposits logs, moves and advances a quest and XP while the database is offline. A newer autosave replaces the pending snapshot. An independent read after recovery must show the new state. |
| Logout | The character leaves while the final write is blocked. Before retry, the previous committed snapshot must still be intact. After retry, the database and a fresh world connection must agree on inventory, bank, XP, quest stage and position. |

The test uses the real network, login, world, database worker and persistence code. It uses flat terrain near a teller and developer messages to grant deterministic items, XP and quest changes. The deposit and movement use normal game messages. Connection errors and failed save attempts are expected during the test. Look for the final `[ OK ] PostgreSQL restarts` line and a zero exit code.

## Character deletion checks

The regular database suite races admission and deletion using two PostgreSQL connections. It also tests two logins to the same account, rejection during reconnect grace and failed logout, successful deletion after commit, outstanding ticket invalidation and a fresh world taking over after the previous database session ends.

The outage scenario additionally attempts deletion after the interrupted autosave recovers and immediately after restarting PostgreSQL during logout, before retry. Both must be rejected. The database foreign key from `character_sessions` to `characters` enforces the check even if both services act at once.

## Remaining loss windows

- The world holds unsaved progress and pending retries in memory. A world process crash can lose all changes since the last committed snapshot. The default autosave period is 60 seconds of simulation time. Overload, queueing and outages can extend the wall-clock interval.
- Failed saves retry after 1, 2, 4, 8, 16 and then 30 seconds of simulation time. Shutdown allows ten seconds for retry processing. If writes remain unconfirmed, ending the process can discard them. Keep the world running through recovery and inspect [save metrics](MONITORING.md) until pending saves drain and failures stop.
- Ticket redemption can consume a ticket before character loading fails. Request a fresh ticket after recovery. The test covers one authoritative world process and a PostgreSQL fast shutdown. It does not cover a host crash, a network partition, a lost commit acknowledgement or concurrent writers in separate world processes.
