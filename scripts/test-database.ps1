# Run all tests against a fresh loopback-only PostgreSQL cluster. Never uses server.ini.
param(
    [ValidateSet('debug','release')] [string]$Preset = 'debug',
    [string]$PgBin,
    [scriptblock]$Workload
)
$ErrorActionPreference = 'Stop'
if (!$PgBin) {
    $PgBin = (Get-ChildItem "$env:ProgramFiles\PostgreSQL\*\bin\initdb.exe" |
        Sort-Object FullName -Descending | Select-Object -First 1).DirectoryName
}
$test = Join-Path $PSScriptRoot "..\build\$Preset\bin\miravelle_tests.exe"
if (!$Workload -and !(Test-Path $test)) { throw "Build $Preset first" }
$root = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
$dir = Join-Path $root ("miravelle-" + [guid]::NewGuid().ToString('N'))
$data = Join-Path $dir 'data'
$previous = $env:MIRAVELLE_TEST_DATABASE
$started = $false
New-Item -ItemType Directory -Path $dir | Out-Null
try {
    $secret = [guid]::NewGuid().ToString('N')
    $file = Join-Path $dir 'pw'
    Set-Content -LiteralPath $file -Value $secret -Encoding ASCII
    & "$PgBin\initdb.exe" -D $data -U test_runner --auth=scram-sha-256 --encoding=UTF8 --locale=C "--pwfile=$file"
    if ($LASTEXITCODE) { throw "initdb failed" }
    $listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
    $listener.Start()
    $port = $listener.LocalEndpoint.Port
    $listener.Stop()
    & "$PgBin\pg_ctl.exe" -D $data -l "$dir\postgres.log" -o "-h 127.0.0.1 -p $port" -w start
    if ($LASTEXITCODE) { throw "PostgreSQL startup failed. See $dir\postgres.log" }
    $started = $true
    $env:MIRAVELLE_TEST_DATABASE = "host=127.0.0.1 port=$port dbname=postgres user=test_runner password=$secret"
    if ($Workload) {
        & $Workload $PgBin $port $secret
    } else {
        & $test
        if ($LASTEXITCODE) { throw "Tests failed" }
    }
} finally {
    $env:MIRAVELLE_TEST_DATABASE = $previous
    if ($started) {
        & "$PgBin\pg_ctl.exe" -D $data -m fast -w stop
        if ($LASTEXITCODE) { throw "Could not stop test cluster at $dir" }
    }
    if ((Resolve-Path -LiteralPath $dir).Path -eq $dir -and
        (Split-Path $dir -Leaf) -match '^miravelle-[0-9a-f]{32}$' -and
        !(Test-Path "$data\postmaster.pid")) {
        Remove-Item -LiteralPath $dir -Recurse -Force
    }
}
