# Run from the project root with a Release miravelle_load build. Results are unique per run.
param(
    [ValidateRange(10,200)] [int[]]$Players = @(25,50,100,150,200),
    [ValidateSet('crowded','dispersed')] [string[]]$Layouts = @('crowded','dispersed'),
    [ValidateRange(10,120)] [int]$Autosave = 15,
    [ValidateRange(15,7200)] [int]$Seconds = 22,
    [switch]$Endurance,
    [switch]$Journal,
    [ValidateSet('empty','populated')] [string]$SaveProfile,
    [switch]$VerifyMonitoring,
    [string]$PgBin
)
$ErrorActionPreference = 'Stop'
$worldMode = 'world'
$driver = 'drive'
if ($Endurance) {
    if ($SaveProfile -or $Journal -or $VerifyMonitoring) { throw 'Run endurance separately from other probes' }
    if (!$PSBoundParameters.ContainsKey('Players')) { $Players = @(100,200) }
    if (!$PSBoundParameters.ContainsKey('Seconds')) { $Seconds = 900 }
    if (!$PSBoundParameters.ContainsKey('Autosave')) { $Autosave = 60 }
    if ($Seconds -lt 120 -or $Seconds -lt 2 * $Autosave) { throw 'Allow at least 120 seconds and two autosave intervals' }
    $driver = 'endurance'
}
if ($SaveProfile) {
    if ($VerifyMonitoring -or $Journal) { throw 'Run save profiles separately from other probes' }
    $driver = "burst-$SaveProfile"
}
if ($Journal) {
    if ($VerifyMonitoring) { throw 'Use a separate run for journal profiling' }
    $driver = 'burst'
}
if ($VerifyMonitoring) {
    $worldMode = 'slow-save'
    $Players = @(10)
    $Layouts = @('crowded')
    $Autosave = 10
    $Seconds = 28
}
if (!$Endurance -and $Seconds -gt 240) { throw 'Use -Endurance for longer runs' }
if ($Seconds -lt $Autosave + 5) { throw 'Allow at least five seconds after autosave' }
$exe = (Resolve-Path "$PSScriptRoot\..\build\release\bin\miravelle_load.exe").Path
$results = Join-Path (Split-Path $PSScriptRoot) ("build\load\" + (Get-Date -Format 'yyyyMMdd-HHmmss'))
Write-Host "Results in $results"
& "$PSScriptRoot\test-database.ps1" -Preset release -PgBin $PgBin -Workload {
    param($bin,$dbPort,$password)
    foreach ($n in $Players) {
        foreach ($layout in $Layouts) {
            $dbName = "mvload_$layout$n"
            $folder = Join-Path $results "$layout-$n"
            New-Item -ItemType Directory -Path $folder | Out-Null
            $oldPassword = $env:PGPASSWORD
            $oldConnection = $env:MIRAVELLE_LOAD_DATABASE
            try {
                $env:PGPASSWORD = $password
                & "$bin\createdb.exe" -h 127.0.0.1 -p $dbPort -U test_runner $dbName
                if ($LASTEXITCODE) { throw 'Cannot create isolated load database' }
                $env:PGPASSWORD = $oldPassword
                $env:MIRAVELLE_LOAD_DATABASE = "host=127.0.0.1 port=$dbPort dbname=$dbName user=test_runner password=$password"
                Write-Host "$layout $n players, $Seconds seconds"
                $world = Start-Process $exe -WorkingDirectory $folder -WindowStyle Hidden -PassThru -ArgumentList "$worldMode $n $layout $Autosave $Seconds $driver" -RedirectStandardOutput "$folder\world.log" -RedirectStandardError "$folder\world.err"
                try {
                    for ($i=0; $i -lt 150 -and !(Test-Path "$folder\ready"); $i++) {
                        if ($world.HasExited) { throw "World stopped. See $folder\world.err" }
                        Start-Sleep -Milliseconds 100
                    }
                    if (!(Test-Path "$folder\ready")) { throw 'World startup timed out' }
                    $bots = Start-Process $exe -WorkingDirectory $folder -WindowStyle Hidden -PassThru -Wait -ArgumentList "$driver $n $layout $Seconds" -RedirectStandardOutput "$folder\clients.log" -RedirectStandardError "$folder\clients.err"
                    if (Test-Path "$folder\clients.csv") { Get-Content "$folder\clients.csv" }
                    if ($bots.ExitCode) { throw "Client run failed. See $folder\clients.err" }
                } finally {
                    Set-Content -LiteralPath "$folder\stop" -Value done
                    if (!$world.WaitForExit(60000)) { throw 'Test world failed to drain' }
                }
                if ($world.ExitCode) { throw "World failed. See $folder\world.err" }
                if ($Endurance) { Get-Content "$folder\verified.csv" }
                if ($VerifyMonitoring) {
                    $log = Get-Content "$folder\world.log"
                    $metrics = $log | Where-Object { $_ -match 'world_metrics ' }
                    foreach ($pattern in @('alerts=\S*backlog', 'alerts=\S*save', 'save_failures=1\b',
                                          'save_retries=1\b', 'retries_per_s=0\.(?!00)\d{2}\b', 'db_peak=[1-9]',
                                          'players=10\b', '(disconnects|replacements)=1\b')) {
                        if (!($metrics -match $pattern)) { throw "Missing $pattern in $folder\world.log" }
                    }
                    if (!($log -match 'world_recovered previous_alerts=.*save') -or
                        !($metrics[-1] -match 'alerts=none .*db_jobs=0 .*pending_saves=0 ')) {
                        throw "Monitoring did not recover. See $folder\world.log"
                    }
                    Write-Host "Verified backlog, failed save, retry and recovery in $folder\world.log"
                }
            } finally {
                $env:PGPASSWORD = $oldPassword
                $env:MIRAVELLE_LOAD_DATABASE = $oldConnection
            }
        }
    }
}
