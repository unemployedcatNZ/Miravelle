# Miravelle

Miravelle is a 3D fantasy MMORPG in development for Windows. Begin at the castle gates on Velthymyr, learn to gather and fight, then follow the story across the sea. The game uses a custom C++20 engine, an authoritative multiplayer world and PostgreSQL character storage.

**[Play the game](docs/PLAY.md) · [Build from source](docs/SETUP.md) · [Browse the documentation](docs/README.md) · [See the roadmap](docs/FEATURES.md)**

## First run from source

Install the [Windows build tools](docs/SETUP.md#tools). In PowerShell at the repository root, build Debug and enter the world offline.

```powershell
./scripts/build.ps1
.\build\debug\bin\Miravelle.exe --offline
```

Right-click Kyron outside the castle gate to begin *Report for Duty*. Open the quest journal with **Q** and the world map with **M**. Offline play does not save a multiplayer character.

| To try… | Follow… |
|---|---|
| Two players on one PC without PostgreSQL | [Guest multiplayer](docs/SETUP.md#guest-multiplayer) |
| Login, character creation, saves and reconnects | [Account multiplayer](docs/SETUP.md#account-multiplayer) |
| A new dialogue line, item or quest | [Authoring guide](docs/QUESTS.md) and [content index](docs/CONTENT.md) |
| A server change | [Architecture](docs/ARCHITECTURE.md), [protocol](docs/PROTOCOL.md) and [testing](docs/TESTING.md) |
| A tester ZIP or a server upgrade | [Release checklist](docs/RELEASE.md) and [operations](docs/OPERATIONS.md) |

## Repository map

| Directory | Responsibility |
|---|---|
| [engine](engine/) | Window, input, rendering and engine services |
| [shared](shared/) | Game rules, content, networking, movement and collision |
| [client](client/) | `Miravelle.exe`, world construction, models, sound, UI and network sessions |
| [server](server/) | `MiravelleLogin.exe`, `MiravelleServer.exe`, database access and save recovery |
| [assets](assets/) | Fonts, definitions and exported world files |
| [tests](tests/) | Game rules, real multiplayer sessions, recovery checks, UI references and load driver |
| [scripts](scripts/) and [cmake](cmake/) | Build, analysis, testing, packaging and operations |
| [docs](docs/) | Guides, reference material and benchmark reports |

## Before sharing a change

Run the [checks for the affected code](docs/TESTING.md#choose-a-check). The database test wrapper creates a temporary cluster. Direct database tests empty tables. Keep real character data, credentials, identity keys and raw logs private.

For feedback, include the game build, steps, expected result and actual result. After a crash, restart once and export **Previous session** in [Diagnostics](docs/PLAY.md#reporting-a-client-problem).
