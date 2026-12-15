# Miravelle

A 3D fantasy MMORPG on a custom C++ engine. In Miravelle, your decisions change how the world reacts to you.

## Project layout

| Folder    | What it is |
|-----------|------------|
| `engine/` | Our custom engine: window, rendering, input |
| `shared/` | Code used by both client and server: logging, version, and later network messages and game rules |
| `client/` | The game players download (`Miravelle.exe`) |
| `server/` | The authoritative world server (`MiravelleServer.exe`) |
| `cmake/`  | Shared build settings |
| `scripts/`| Build helpers |

## Requirements

- Windows 10/11
- Visual Studio 2022 or newer (or the Build Tools) with the **Desktop development with C++** workload. Only its compiler is used; development happens in VS Code.
- VS Code with the **C/C++** extension (`ms-vscode.cpptools`)

Libraries (SDL3, glad, spdlog) are installed automatically by vcpkg on the first build.

## Build and run in VS Code

- **Build:** `Ctrl+Shift+B` (Debug build)
- **Run or debug:** open the Run and Debug panel (`Ctrl+Shift+D`) and pick:
  - **Client**: opens the game window
  - **Server**: starts the world server
  - **Server + Client**: both at once

## Tests

`build/debug/bin/miravelle_tests.exe` runs the automated tests (currently character movement and collision).

## Build from a terminal

```powershell
./scripts/build.ps1                  # Debug
./scripts/build.ps1 -Preset release  # Release
./scripts/build.ps1 -Clean           # wipe and rebuild
```

The programs are written to `build/<debug|release>/bin/`. Logs go to a `logs/` folder next to them.
