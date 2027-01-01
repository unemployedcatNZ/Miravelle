# Windows closed alpha releases

## Build a candidate

Use a clean checkout of the intended commit, the Windows x64 [build prerequisites](SETUP.md#tools), PowerShell 7.2+, Visual Studio with x64 C++ redistributables, PostgreSQL tools and an interactive desktop with OpenGL 4.6. From the repository root run

```powershell
./scripts/package-client.ps1
```

Use `-PgBin 'C:\path\to\PostgreSQL\bin'` for a custom PostgreSQL installation. Use `-AllowDirty` only for local rehearsals. Any builds with pending changes carry a `-dirty` suffix. Rebuild from a clean commit before distribution.

The script builds Release, compares fresh collision and tree exports to the references and runs the full test suite and outage checks on a disposable database. It stages the client, imported MSVC runtime libraries, tracked game data including routes and routines, the [generated ground grid](DEVELOPMENT.md#water-and-grass-heights), fonts and licences, icon and tester instructions. The manifest records the Git revision, game and protocol versions and SHA-256 hashes of the payload files. Release reads the packaged data even on development machines. The extracted ZIP must log `Loaded baked ground heights` to pass. Falling back to terrain sampling fails the packaging check.

The script extracts the archive under the Windows temporary directory, verifies its files and runs an offline session from an empty working directory with a system-only PATH. It checks the logged versions, quest count, scene startup and screenshot. Private evidence stays under `build/release/package-check-<run>/`. A successful run writes the ZIP and SHA-256 sidecar to `build/packages/<run>/`. Share only these two files through a trusted channel. Keep the build tree, logs, server files, credentials, keys and database backups private.

## Clean-PC check before distribution

The local test can still use system-installed DLLs. Repeat this check on a fresh x64 Windows installation with a compatible graphics driver, a standard user account, no checkout, developer tools, PostgreSQL or separately installed Visual C++ runtime.

1. Transfer just the ZIP and checksum. Compare `Get-FileHash .\<name>.zip` with the trusted SHA-256. Extract everything to a new writable folder with spaces in its name.
2. Open PowerShell there. Run `.\Miravelle.exe --offline`. Check for missing DLLs, readable fonts, terrain and NPC dialogue. Move around, change a setting, exit and relaunch to check persistence.
3. Run `.\Miravelle.exe --login-server HOST:27400` with the supplied staging address. Using a test account, enter the world, verify an NPC interaction, log out and reconnect to confirm saved progress.
4. Record the build ID, checksum, Windows version, GPU and driver, date, tester and results for offline and multiplayer. Hold distribution on any failure. Review diagnostics before sharing them.

## Deploy and upgrade

1. Archive the previous client ZIP, server pair, matching data and world exports, and record the current database schema. Rehearse the new server pair on a restored copy first. Protocol equality alone does not ensure world or content compatibility.
2. Pause admissions, stop login and use the [planned world shutdown](DATABASE_OUTAGES.md#planned-world-shutdown). Verify saves drained and resolve pending journal entries before proceeding. Take and verify a [pre-upgrade backup](BACKUPS.md) while writes are stopped.
3. Deploy `MiravelleServer.exe`, `MiravelleLogin.exe`, the required runtime libraries and matching `assets/data` and `assets/world` from the same revision into a fresh private server directory. Preserve the service account, private `%APPDATA%\Miravelle\server.ini`, keys and journal. Keep one world per database.
4. Start the matching servers with admissions restricted. Both validate and migrate the schema at startup. Verify the expected schema in `schema_version` (15 for this revision), protocol, world and login logs. Run the staging login and save check before reopening. Give testers the verified ZIP and login endpoint. Extract upgrades side by side and keep the old folder until verified.

## Roll back

For a client-only problem, relaunch the previous folder only if its protocol and content match the running servers. Otherwise stop admissions and drain saves as above. Preserve the failed state and journal. Restore the previous server pair and matching assets. Reuse the database only after verifying compatibility with those binaries. Never edit the version row to force a downgrade.

If incompatible, restore the verified pre-upgrade backup to a separate database, verify it and point the private configuration at that database. Keep newer journals isolated from the restored state. Reconcile any writes since the backup before reopening or obtain explicit approval for the loss of that progress. Verify login, world entry, save and reconnect using the previous client before resuming service.
