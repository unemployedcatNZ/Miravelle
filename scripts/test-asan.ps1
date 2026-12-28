# Run in PowerShell 7 so redirected native stderr is captured alongside stdout.
#Requires -Version 7.2
param([string]$PgBin)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$output = Join-Path $root 'build/asan'
$logs = Join-Path $output 'diagnostics'
New-Item -ItemType Directory -Force -Path $logs | Out-Null
$previousOptions = $env:ASAN_OPTIONS
$previousSymbolizer = $env:ASAN_SYMBOLIZER_PATH
Push-Location $root
try {
    & "$PSScriptRoot/build.ps1" -Preset asan *>&1 | Tee-Object -FilePath "$logs/build.log"
    $bin = Join-Path $output 'bin'
    foreach ($file in 'miravelle_tests.pdb','clang_rt.asan_dynamic-x86_64.dll','llvm-symbolizer.exe') {
        if (!(Test-Path -LiteralPath "$bin/$file")) { throw "Missing ASan build output: $file" }
    }
    $env:ASAN_OPTIONS = 'halt_on_error=1:symbolize=1'
    $env:ASAN_SYMBOLIZER_PATH = Join-Path $bin 'llvm-symbolizer.exe'
    # Do not pipe pg_ctl through Tee-Object. PostgreSQL can inherit its output pipe.
    & "$PSScriptRoot/test-database.ps1" -Preset asan -PgBin $PgBin -Diagnostics $logs
} finally {
    $env:ASAN_OPTIONS = $previousOptions
    $env:ASAN_SYMBOLIZER_PATH = $previousSymbolizer
    Pop-Location
}
