# PostgreSQL backup and restore

Run from the Miravelle repository root in PowerShell as the Windows user who runs the server. Use the PostgreSQL tools matching the source server. Scripts look under Program Files by default. Pass `-PgBin 'C:\Program Files\PostgreSQL\18\bin'` to select a version.

## Rehearse safely

Build `miravelle_tests` first. The following commands use a new temporary cluster on loopback. The first runs the backup directly. The second registers and runs a temporary Windows task, then unregisters it. Neither enables a recurring schedule or uses the live connection.

```powershell
./scripts/test-restore.ps1 -Preset release
./scripts/test-restore.ps1 -Preset release -Scheduled
```

The rehearsal creates an account and character, takes a custom-format dump, drops the synthetic source and restores into a different empty database. It verifies the SHA-256 digest and checks password acceptance and rejection, character selection, one-use ticket handling, position, XP, inventory, bank contents, a completed quest and an active quest with five kills. Existing login tickets are excluded. After a successful check the rehearsal also changes a bank item in the disposable synthetic copy and verifies that the checker rejects it and identifies the bad row. It also simulates a missing bank table, checks failure logging and tests retention. Windows CI runs the direct rehearsal with the Debug binary.

## Enable backups when ready

```powershell
# Take a backup now and check it in a disposable cluster.
$archive = ./scripts/backup-database.ps1
./scripts/test-restore.ps1 -Archive $archive -Preset release

# Optional recurring task, 03:00 local time, 14 days of history.
./scripts/install-backup.ps1 -Hour 3 -RetentionDays 14
```

- The backup reads only the `database` entry in `%APPDATA%\Miravelle\server.ini`. It accepts the README's simple unquoted local host, port, dbname, user and password fields. The password is passed to PostgreSQL tools through the process environment. Keep the settings file private.
- Use a dedicated folder for each database. The default is `%LOCALAPPDATA%\Miravelle\Backups`. On creation the script restricts access to the current Windows account and SYSTEM. It rejects inherited or broader permissions. Archives contain sensitive account and player data. They are compressed and **unencrypted**. Keep an encrypted copy and matching manifest off the host. Secure the login and world identity keys separately. The database archive does not include these keys, global PostgreSQL roles or server configuration.
- The task uses the current user's interactive session. Keep that account signed in, the computer available and the checkout at its original trusted path. Missed runs are set to start when available. Overlapping tasks are ignored. When changing branches or upgrading the scripts, review the checked-out code before the next run.
- Each completed `.dump` has a matching `.dump.json` with UTC start and finish, schema version, byte size and SHA-256 digest. A new dump must pass a table-of-contents check before publication. Only then can the script remove matching archive and manifest pairs whose archive modification time is older than the retention period and whose digest matches. Inspect partial files or unmatched pairs manually.

## Check status and failures

```powershell
Get-ScheduledTaskInfo -TaskName 'Miravelle PostgreSQL backup'
Get-Content "$env:LOCALAPPDATA\Miravelle\Backups\backup.log" -Tail 10
```

Check daily for a current `OK` entry, a matching archive pair and a zero task result. Errors return a nonzero exit status. The log records the failed stage when writable. Check the Task Scheduler history if there is no log. Check space, permissions, the PostgreSQL service, credentials and tool version. Rerun manually and rehearse the new archive before relying on it. There is no external notification. Remove the recurring task with `Unregister-ScheduledTask -TaskName 'Miravelle PostgreSQL backup'`.

## Recover into a new database

1. Stop both game servers and preserve the original database and logs. Select a known-good pair from before the incident. Use only trusted archives. The digest checks for accidental corruption and does not authenticate the source.
2. Run `./scripts/test-restore.ps1 -Archive $archive` with the selected dump path. This mode verifies the digest, restores to a disposable cluster, counts accounts and loads each character through the game code. It needs no player password. Check counts against your records. If the checker reports an incompatible item, stop and follow the [item repair guide](ITEM_MIGRATIONS.md) before switching servers. The rehearsal discards the temporary restore.
3. Provision the target PostgreSQL server and application role if needed. As an operator with permission to create databases, create a new, unused database and restore as the application role. Substitute the correct host, port, role and fresh database name. Stop on any error.

```powershell
createdb -h 127.0.0.1 -p 5432 -U postgres -O miravelle -T template0 miravelle_recovered
if ($LASTEXITCODE) { throw 'Database creation failed' }
pg_restore -h 127.0.0.1 -p 5432 -U miravelle -d miravelle_recovered --single-transaction --exit-on-error --no-owner --no-privileges $archive
if ($LASTEXITCODE) { throw 'Restore failed' }
```

4. Keep public access paused. Change only the application database setting to the recovered name, preserve the server keys and start both servers. Check a known test account, its inventory and quest state, then log out and back in to check saving. If checks fail, stop the servers, preserve the failed restore and revert the connection setting before investigating.
5. Confirm the backup task now covers the recovered database. Take a fresh backup and record the recovery point, verification time and when players could reconnect.

## Recovery measurements

A Windows Release rehearsal on PostgreSQL 18 used one synthetic account and one character. The scheduled archive was 26,537 bytes. Its conservative recovery point was **2026-12-20 11:23:34 UTC**, when the dump started. Checksum verification, database creation and restore took **1.547 s**. Including application checks took **2.338 s**. This excludes provisioning, downtime coordination and service restart. A larger database needs its own timing.

Each dump represents one database snapshot near the start of the dump. There is no continuous transaction log archive. With successful daily runs, up to roughly 24 hours of committed changes can be lost. Missed runs extend that window. The [local save journal](DATABASE_OUTAGES.md) is outside the dump. A restored database inherits the source journal ID and session claims. Keep rehearsal copies isolated from the live journal. Before opening an independent clone to players, assign it a fresh journal ID and clear copied sessions on the clone only. For disaster recovery, preserve both the original journal and the dump. A journal can replay only against a matching session in the restored database. It cannot reconstruct all changes since a backup.