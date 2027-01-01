# PostgreSQL outage and recovery tests

Run from PowerShell after building the matching test executable. The full isolated suite and Windows CI include the outage scenario. For the character list checks, full-queue crash and five database interruptions alone, use the following command.

```powershell
./scripts/test-database.ps1 -Preset release -OutagesOnly
```

The runner creates a new cluster in a unique temporary directory, bound to a random loopback port. Pass `-PgBin` for a custom PostgreSQL installation. The login and world test servers use loopback UDP ports 27594, 27597 and 27598. Leave these ports free. The runner ignores `server.ini` and never controls the installed PostgreSQL service.

The full-queue test first commits three removal decisions and leaves their files unconfirmed. It also publishes a character snapshot, stages an interrupted temporary file and fills the writer with outstanding work. The parent kills only that test process. Restart must recover the published generation, release its claim and produce three reports with one suspension. A separate forced logout crash interrupts database processing after publication.

## Character save ordering

[WorldServer](../server/src/WorldServer.cpp) supplies the character's current state and handles live reconnects. [CharacterPersistence](../server/src/CharacterPersistence.h) reserves an autosave slot per admitted character. A reconnect keeps the session, sequence and schedule. Each tick polls worker replies before collecting due snapshots and submitting writes.

Every new snapshot enters the [journal writer](SAVE_JOURNAL.md) even during database retry backoff. The simulation may continue while the file is pending. The server can submit a character write only after it receives the matching durable publication result. At most one write per character is in flight on the shared database worker. The store owns serialization and the last confirmed state. An older successful reply leaves the replacement queued. Only confirmation of the latest snapshot clears its journal. A failed write retries the newest state.

A fresh login requires a new database claim and no pending save or release for that character. An unused claim queues a release without creating a snapshot. On shutdown the world supplies final snapshots including disconnected players in grace, then services disconnects while the component drains writes and late claim releases.

Run `./scripts/test-database.ps1 -Preset release` for the [component tests](../tests/CharacterPersistenceTests.cpp). They use the real worker, PostgreSQL and journal without starting a game server. The outage-only command skips these tests.

## What the test verifies

The runner first makes each character selection query fail independently by temporarily renaming the XP or equipment item column in the disposable cluster. Authentication, creation and deletion still work. The test checks their results separately from the failed refresh, restores the column and requests a fresh list on the same connection. It also verifies a genuinely empty account and rejects partial previews.

For the five interruptions, a separate database session locks the target table. The test waits for the server's conflicting lock request in `pg_locks` before signalling the PowerShell runner. The runner uses `pg_ctl -m fast` to abort open transactions and stop the temporary cluster. It restarts that same data directory only when the test requests recovery. The first four interruptions keep the affected process alive. Simulation ticks are driven explicitly so the test can inspect the database before a retry.

| Interrupted operation | Expected behaviour |
| --- | --- |
| Account lookup | The login client receives a refusal with no characters. The same connection can authenticate after restart and obtain a play ticket. |
| Character load | The bank read stalls after inventory has loaded. The world rejects the partial character without sending welcome or progress. A new ticket loads the complete character. |
| Autosave | The bank write stalls after the character and inventory writes. The player stays connected, deposits logs, moves and advances a quest and XP while the database is offline. A newer autosave replaces the pending snapshot. An independent read after recovery must show the new state. |
| Logout | The character leaves while the changed inventory write is blocked. Before retry, the previous committed snapshot must still be intact. After retry, the database and a fresh world connection must agree on inventory, bank, XP, quest stage and position. |
| Crash during logout | After another failed logout, the runner forcibly ends the test process while PostgreSQL is down. A fresh process checks refusal on damaged data, recovery after repair, repeated restarts with newer progress and deletion. |

The test uses the real network, login, world, database worker and persistence code. It uses flat terrain near a teller and developer messages to grant deterministic items, XP and quest changes. The deposit and movement use normal game messages. Connection errors and failed save attempts are expected during the test. Look for the final `[ OK ] Forced logout crash` line and a zero exit code.

## Incremental world saves (issue #11)

Each character session keeps one immutable snapshot from its last confirmed write on the database worker.
The first save writes all components so new characters, legacy item IDs and quest data reconciled at login
have a complete database baseline. Later saves compare persistent values with that exact snapshot.

- Inventory, equipment, toolbelt and bank are compared separately by slot. A changed container is validated
  and replaced as a unit, including when its final item disappears.
- Skills and quests are matched by ID. Only changed rows are upserted. Comparisons include unlocks, XP,
  quest stage, completion order, objective IDs, flags and counts. Display text is excluded.
  Resetting a quest persists the reset. As with full saves, retiring a content definition preserves its database history.
- Position, yaw, character XP and coins are compared independently. A cleared position writes three nulls.
  A completely unchanged autosave only begins the transaction, advances the session sequence and commits.
  The character timestamp updates on a scalar change, full save or final logout.
- The worker advances the baseline only after a successful commit of the submitted version. Newer edits and reversions
  are evaluated against that version on the next write. A failed or unconfirmed transaction discards the baseline
  because the server may have lost the reply after commit. A subsequent save reconciles the complete state.
  The final snapshot retains the session history until logout commits, even after the player leaves the world.

The journal always contains a complete recovery snapshot. Replay and standalone saves still use full writes.
The database schema and journal format are unchanged. See the [load comparison](SAVE_QUEUE.md) for the measured effect.

## Character save batching (issue #10)

Run `./scripts/test-database.ps1 -Preset release` after building the Release tests. The regular suite prints two `Save benchmark` lines and checks request counts. It saves one claimed character with empty containers, then with 28 bag slots, 480 bank slots, eight equipment slots and three tool slots occupied. The full fixture uses synthetic items so each bank slot can hold a distinct stack. Both fixtures include the same four skill and 42 quest definitions.

| Character | Requests before → after | Median before → after | p95 before → after |
| --- | ---: | ---: | ---: |
| Empty | 54 → 10 | 8.570 → 1.993 ms | 9.963 → 3.127 ms |
| Full | 573 → 14 | 76.144 → 13.031 ms | 90.438 → 20.995 ms |

Each Windows Release run used fresh local PostgreSQL, one warm-up and 21 measured saves per fixture. Times cover `store::SaveCharacter` including validation, sequence advancement and transaction commit. They exclude the world queue and local journal. Request counts include BEGIN and COMMIT. A final logout adds one release request. Timings depend on host load, so tests enforce request limits only.

Each populated table gets one parameterized insert. The four item containers still validate and remove old rows before insertion, including when the replacement is empty. Skills and quests update by ID. To test rollback, a constraint rejects the quest write after the earlier changes. The test checks that the full character and session sequence survived, retries the same sequence with only the last bag and bank slots occupied, then clears both on logout.

## Character deletion checks

The regular database suite races admission and deletion using two PostgreSQL connections. It also tests two logins to the same account, rejection during reconnect grace and failed logout, successful deletion after commit, outstanding ticket invalidation and a fresh world taking over after the previous database session ends.

The outage scenario additionally attempts deletion after the interrupted autosave recovers and immediately after restarting PostgreSQL during logout, before retry. Both must be rejected. The database foreign key from `character_sessions` to `characters` enforces the check even if both services act at once.

## Planned world shutdown

1. Leave PostgreSQL running. Find the target world's `Planned shutdown` line in its console or `logs/server.log` under its working directory. Use the PID printed for this run.
2. From a second PowerShell window in the same Windows session and account, run the printed command with the matching server binary. Replace the example PID below.

   ```powershell
   .\build\release\bin\MiravelleServer.exe --stop 1234
   $LASTEXITCODE
   ```

3. Wait for the command to finish. Check its status before stopping PostgreSQL, updating binaries or starting a replacement world. The login service is independent.

| Exit | Meaning and action |
| --- | --- |
| 0 | The world exited after confirming saves and completing database work. Maintenance can proceed. |
| 1 | Invalid PID, signal failure, unexpected exit or no confirmation within 60 seconds. Check the process and log. The command never kills the world. |
| 2 | The world exited with unfinished work. Copy the log before restarting, since startup truncates it. Preserve the journal and follow the recovery steps below with the same build and content before upgrading. |

At the next tick boundary the world stops gameplay and admissions, sends connected players a shutdown notice and snapshots persistent characters, including those in reconnect grace. After attempting to journal the final snapshots it allows ten seconds for database work and retries. A blocked database worker cannot extend this wait indefinitely. Disk writes and process startup or cleanup are outside this budget.

Look for `world_shutdown` in the log. During draining, `pending_saves` counts characters awaiting a save or session release, and `db_jobs` counts outstanding database work. A clean drain reports zero for both. On timeout, `unpublished` counts snapshots that have no matching durable acknowledgement. Compare `unconfirmed` snapshots with `journaled` snapshots. If fewer were journaled, check the per-character errors immediately. Recovery cannot guarantee the latest changes for those characters. A database timeout can also leave a session release or other job unfinished even with no missing snapshots.

Ctrl+C and Ctrl+Break request the same drain from the running console. Closing the console, logging off or shutting down Windows can interrupt it. The close handler waits at most four seconds and Windows may terminate the process sooner. Use the stop command before a reboot.

Run `./scripts/test-shutdown.ps1 -Preset release` after a Release build. It uses a temporary profile, a loopback world, two ticket-backed players and a disposable PostgreSQL cluster. It checks notices, refusal of a late connection, a five-second lock, a lock held through timeout, a database outage and recovery of both characters after restart.

## Recovering a world on schema 12

The Windows world stores a file per pending character in `%APPDATA%\Miravelle\pending-saves\<journal_id>`. Keep this directory private to the service account on persistent storage. Each replacement is flushed to a temporary file and renamed over the previous snapshot before the database write is queued. The world ignores incomplete `.tmp` files. The `world.lock` marker remains between runs.

1. Restore PostgreSQL availability and ensure the previous world has stopped. Start the same world build with the same content and Windows profile. When moving hosts, transfer the entire journal directory while the world is stopped.
2. The world checks the checksum and snapshot format, then applies each save only if the database still holds its character session and the sequence is newer. The sequence and character changes commit together. A confirmed logout or deleted character has no matching claim. Replaying its file leaves the database unchanged.
3. A missing journal with outstanding sessions, a damaged snapshot, incompatible content or a failed transaction stops startup. Preserve the files, check the logged path, restore the matching journal or content and retry. Avoid manually deleting claims or making an empty marker to bypass recovery.

## Remaining loss windows

- A crash can lose changes since the latest snapshot reached disk. If local storage fails, new snapshots remain in memory until a retry succeeds. Check the log for disk errors before stopping the world. Each persistent character gets a recurring save tick across the full interval, which defaults to 60 seconds of simulation time. The first save falls within one interval of admission. Reconnecting keeps the original deadline. Overload, queueing and outages can extend the wall-clock interval.
- Failed saves retry after 1, 2, 4, 8, 16 and then 30 seconds of simulation time. Shutdown allows ten seconds for retry processing. Journaled writes left unconfirmed at shutdown are retried at startup. Keep the world running through recovery and inspect [save metrics](MONITORING.md) until pending saves drain and failures stop.
- Ticket redemption can consume a ticket before character loading fails. Request a fresh ticket after recovery. The test covers one authoritative world process and a PostgreSQL fast shutdown. It does not cover a host crash, a network partition, a real lost commit acknowledgement or concurrent writers in separate world processes.
