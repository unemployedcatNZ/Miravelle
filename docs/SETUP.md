# Build and run on Windows

Choose **offline** to check a scene, **guest** for disposable multiplayer, or **account** to test login and saving. All examples start in PowerShell at the repository root. If you already have the tester ZIP, go to [Playing Miravelle](PLAY.md).

## Tools

- Windows 10 or 11 x64 and a graphics driver supporting OpenGL 4.6 for the client and world export check.
- Visual Studio 2022 or newer, or Build Tools, with **Desktop development with C++**, CMake, Ninja and vcpkg. The project uses C++20 and CMake 3.25 or newer.
- PowerShell 7.4 or newer covers the build, test and UI scripts. Use `pwsh`. VS Code and the C/C++ extension are optional.
- PostgreSQL 15 or newer with command-line tools for persistent multiplayer and database tests. Offline and guest modes do not need a running database.
- Python 3.10 or newer for static analysis, performance summaries and the documentation index.

## Build

```powershell
./scripts/build.ps1
```

The default preset is Debug. The script loads the Visual Studio environment and vcpkg installs the dependencies in [the manifest](../vcpkg.json). Allow time for the first download and compilation. Check for `Build succeeded` and the three game executables under `build/debug/bin`.

| Goal | PowerShell command |
|---|---|
| Refresh CMake configuration only | `./scripts/build.ps1 -Preset release -ConfigureOnly` |
| Build Debug and check the tracked world exports | `./scripts/build.ps1 -CheckWorld` |
| Build Release and verify world exports | `./scripts/build.ps1 -Preset release` |
| Recreate Debug output from scratch | `./scripts/build.ps1 -Clean` removes that preset's build directory first |

Release writes to `build/release/bin`. Use the same preset for the whole session. Stop any running copy of a binary before rebuilding it.

## Offline

```powershell
.\build\debug\bin\Miravelle.exe --offline
```

The game starts directly in the world. Try moving to Kyron at the gate. This mode cannot verify account creation, network behaviour or persistent saves.

## Guest multiplayer

Open two terminals at the repository root. In the first, start a local world and wait for it to listen.

```powershell
.\build\debug\bin\MiravelleServer.exe --dev --no-database --loopback
```

In the second, launch a guest. Repeat in another terminal with a different name to check movement and visibility.

```powershell
.\build\debug\bin\Miravelle.exe --guest --server 127.0.0.1:27500 --name Aldric
```

This skips the login server. Guests are unsaved. The world still creates or loads its identity key. Keep `--dev` confined to trusted development sessions. Stop this world before starting another on the same port.

## Account multiplayer

Set up [the database](#the-database) once. In three terminals at the repository root, run one command per terminal in order. Wait for each server to finish startup before proceeding.

```powershell
.\build\debug\bin\MiravelleServer.exe --loopback
.\build\debug\bin\MiravelleLogin.exe
.\build\debug\bin\Miravelle.exe --login-server 127.0.0.1:27400
```

The world flag restricts only the world listener. The login server has a separate UDP listener. Keep development services behind your local firewall. Sign up or sign in, create a character and follow the [multiplayer smoke test](PLAY.md#multiplayer-smoke-test). For another machine, configure the [advertised world address](OPERATIONS.md#network-endpoints).

Use the server's printed `--stop` command in another terminal when finished. Wait for saves to drain before stopping PostgreSQL. See [planned shutdown](DATABASE_OUTAGES.md#planned-world-shutdown).

## The database

Accounts and characters live in PostgreSQL. The servers find it, and keep their identity keys, in a settings file
outside the repository: `%APPDATA%\Miravelle\server.ini`. Never commit it.

```ini
# The database the servers use
database = host=localhost port=5432 dbname=miravelle user=miravelle password=...
```

For a fresh local installation, run these lines in `psql` as the PostgreSQL administrator. The `\password` prompt sets the role password without putting it in the command. Substitute the same password for `...` in the settings file. Keep existing keys and settings when editing an existing installation.

```sql
CREATE ROLE miravelle LOGIN;
\password miravelle
CREATE DATABASE miravelle OWNER miravelle;
```

The servers create and update their tables themselves when they start. They also add `login_key` and `world_key`
to `server.ini` the first time; those keys prove to players that the servers are genuine, so keep them secret and keep
them the same.

**Schema compatibility.** Use a dedicated empty schema for a new database. Both servers check the schema
before accepting connections. They serialize upgrades so they can start together. A failed upgrade rolls back
in full. An existing installation needs exactly one integer row in `schema_version` and a layout matching
the recorded version. Version zero is reserved for an otherwise empty schema.

If startup reports an incompatible version, check the connection in `server.ini` and the versions in the log.
For a newer database, install matching login and world binaries. For an incomplete restore or a rollback,
recover a [compatible backup](BACKUPS.md) into a separate database and verify it before switching.
Never lower the version number or delete the version table to bypass the check.


## Build and run in VS Code

- **Build:** `Ctrl+Shift+B` (Debug build)
- **Run or debug:** open the Run and Debug panel (`Ctrl+Shift+D`) and pick:
  - **Client**: opens the game window
  - **Login server**: starts the login server
  - **Server**: starts the world server (as a developer server)
  - **Servers + Client**: all three at once

The [launch configurations](../.vscode/launch.json) run from `build/debug/bin`. The compound launch starts a developer world and requires database settings. Use the terminal commands above for a guest-only world.

## First-run problems

| Symptom | Next check |
|---|---|
| Compiler or CMake missing | Check the C++ workload and CMake tools. Run the build script from a fresh PowerShell window. |
| World export fails during Release | Check OpenGL support and [compare both world files](DEVELOPMENT.md#world-exports). |
| No database setting | Check the Windows account and `%APPDATA%\Miravelle\server.ini`. For disposable play use both guest world flags. |
| Account works but entry fails | Check world startup, the advertised host, protocol and exports in [operations](OPERATIONS.md). |
| Edits do not appear | Check which [data directory](QUESTS.md#trying-out-a-change) the executable reads. |

Continue with [testing](TESTING.md) or [development commands](DEVELOPMENT.md).
