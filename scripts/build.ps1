<#
.SYNOPSIS
    Builds Miravelle (client + server).

.DESCRIPTION
    Finds the Visual Studio C++ compiler, loads its environment, points CMake at vcpkg,
    then configures and builds. Works from any terminal; VS Code's build tasks call this.

.EXAMPLE
    ./scripts/build.ps1                 # Debug build
    ./scripts/build.ps1 -Preset release # Release build
    ./scripts/build.ps1 -Preset release -ConfigureOnly # Refresh the compilation database for analysis
    ./scripts/build.ps1 -Preset release -LoadTest # Build the local world load test only
    ./scripts/build.ps1 -Clean          # Wipe the build folder first
#>
param(
    [ValidateSet('debug', 'release', 'asan')]
    [string]$Preset = 'debug',
    [switch]$LoadTest,
    [switch]$CheckWorld,
    [switch]$ConfigureOnly,
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

# 1. Load the Visual Studio C++ build environment (cl.exe, cmake, ninja) if it isn't already loaded.
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) {
        throw 'Visual Studio (or Build Tools) with the C++ workload is required, but was not found.'
    }
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vsPath) {
        throw 'Visual Studio was found, but the "Desktop development with C++" workload is not installed.'
    }
    Write-Host "Using Visual Studio at $vsPath" -ForegroundColor DarkGray
    Import-Module (Join-Path $vsPath 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
    Enter-VsDevShell -VsInstallPath $vsPath -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null
}

# 2. Point CMake at vcpkg (use the one bundled with Visual Studio unless one is already set).
if (-not $env:VCPKG_ROOT -or -not (Test-Path (Join-Path $env:VCPKG_ROOT 'scripts\buildsystems\vcpkg.cmake'))) {
    $env:VCPKG_ROOT = Join-Path $env:VSINSTALLDIR 'VC\vcpkg'
}
Write-Host "Using vcpkg at $env:VCPKG_ROOT" -ForegroundColor DarkGray

$buildDir = Join-Path $root "build\$Preset"
if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "Removing $buildDir" -ForegroundColor Yellow
    Remove-Item -Recurse -Force $buildDir
}

# 3. Configure (only when needed) and build.
if ($ConfigureOnly -or -not (Test-Path (Join-Path $buildDir 'CMakeCache.txt'))) {
    cmake --preset $Preset
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)" }
}
if ($ConfigureOnly) { return }

if ($LoadTest) {
    cmake --build --preset $Preset --target miravelle_load
    if ($LASTEXITCODE -ne 0) { throw "Load test build failed ($LASTEXITCODE)" }
    Write-Host "Load driver built in $buildDir\bin"
    return
}
cmake --build --preset $Preset
if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)" }

if ($CheckWorld -or $Preset -eq 'release') {
    & (Join-Path $PSScriptRoot 'check-world.ps1') -Preset $Preset
}

Write-Host "Build succeeded: $buildDir\bin" -ForegroundColor Green
