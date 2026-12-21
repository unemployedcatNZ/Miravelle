# Run the actual Windows world and stop client against a private loopback cluster.
param(
    [ValidateSet('debug','release')] [string]$Preset = 'debug',
    [string]$PgBin,
    [string]$WorldExe = "$PSScriptRoot\..\build\$Preset\bin\MiravelleServer.exe"
)
$ErrorActionPreference = 'Stop'
$WorldExe = (Resolve-Path $WorldExe).Path
$testExe = (Resolve-Path "$PSScriptRoot\..\build\$Preset\bin\miravelle_tests.exe").Path

& "$PSScriptRoot\test-database.ps1" -Preset $Preset -PgBin $PgBin -Workload {
    param($bin, $dbPort, $password, $dir)
    $settings = New-Item -ItemType Directory "$dir\Miravelle"
    Set-Content "$settings\server.ini" "database = $env:MIRAVELLE_TEST_DATABASE connect_timeout=2" -Encoding ASCII
    $socket = [Net.Sockets.UdpClient]::new([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,0))
    $worldPort = $socket.Client.LocalEndPoint.Port
    $socket.Dispose()
    $log = "$dir\logs\server.log"

    function Wait-TestReady($process, [scriptblock]$ready) {
        $deadline = [DateTime]::UtcNow.AddSeconds(30)
        while (!(& $ready)) {
            if ($process.HasExited -or [DateTime]::UtcNow -ge $deadline) { throw "Process failed to become ready in $phase" }
            Start-Sleep -Milliseconds 50
        }
    }
    function Confirm-Progress([string]$expected) {
        $previousPassword = $env:PGPASSWORD
        try {
            $env:PGPASSWORD = $password
            $sql = "SELECT string_agg(xp::text, ',' ORDER BY id), (SELECT count(*) FROM character_sessions) FROM characters"
            $result = & "$bin\psql.exe" -XAt -h 127.0.0.1 -p $dbPort -U test_runner -d postgres -c $sql
            if ($LASTEXITCODE -or $result -ne "$expected|0") { throw "Expected XP $expected and no sessions, got $result" }
        } finally { $env:PGPASSWORD = $previousPassword }
        if (Get-ChildItem "$settings\pending-saves" -Recurse -Filter '*.save') { throw 'Unexpected pending saves' }
        Write-Host "Verified XP $expected and no pending sessions or journals"
    }

    foreach ($phase in 'delay','blocked','outage','recovery') {
        $world = $players = $null
        $down = $false
        try {
            $previousAppData = $env:APPDATA
            try {
                $env:APPDATA = $dir
                $world = Start-Process $WorldExe -ArgumentList "--loopback --dev --port $worldPort" -WorkingDirectory $dir -WindowStyle Hidden -PassThru
            } finally { $env:APPDATA = $previousAppData }
            Wait-TestReady $world { (Test-Path $log) -and (Select-String -Path $log -Quiet -Pattern "Planned shutdown: MiravelleServer.exe --stop $($world.Id)$") }
            if ($phase -eq 'outage') { Confirm-Progress '200,201' }
            if ($phase -eq 'recovery') {
                Confirm-Progress '300,301'
            } else {
                $players = Start-Process $testExe -ArgumentList "--shutdown-players $worldPort $phase" -WorkingDirectory $dir -WindowStyle Hidden -PassThru -RedirectStandardError "$dir\$phase.err"
                Wait-TestReady $players { Test-Path "$dir\$phase.ready" }
            }
            if ($phase -eq 'outage') {
                & "$bin\pg_ctl.exe" -D "$dir\data" -m fast -w stop
                if ($LASTEXITCODE) { throw 'Could not stop the test cluster' }
                $down = $true
            }
            $timer = [Diagnostics.Stopwatch]::StartNew()
            & $WorldExe --stop $world.Id
            $status = $LASTEXITCODE
            if (!$world.WaitForExit(2000) -or $timer.Elapsed.TotalSeconds -gt 20) { throw 'World failed to exit promptly' }
            if ($phase -eq 'blocked') { New-Item -ItemType File "$dir\release" | Out-Null }
            if ($players -and (!$players.WaitForExit(5000) -or $players.ExitCode -ne 0)) { throw 'Player checks failed' }
            $report = Get-Content $log -Raw
            if ($phase -in 'delay','recovery') {
                if ($status -ne 0 -or $report -notmatch 'state=clean pending_saves=0 db_jobs=0') { throw 'Missing clean drain' }
                if ($phase -eq 'delay') {
                    if ($report -notmatch 'state=draining pending_saves=2' -or $timer.Elapsed.TotalSeconds -lt 5) { throw 'Missing delayed saves' }
                    Confirm-Progress '100,101'
                }
            } else {
                if ($status -ne 2 -or $report -notmatch 'state=timeout pending_saves=2 unconfirmed=2 journaled=2') { throw 'Missing timeout report' }
                if (@(Get-ChildItem "$settings\pending-saves" -Recurse -Filter '*.save').Count -ne 2) { throw 'Missing journals' }
            }
            Select-String -Path $log -Pattern 'world_shutdown state=(clean|timeout)' | ForEach-Object { Write-Host "$phase $($_.Line)" }
        } catch {
            Get-Content $log,"$dir\$phase.err" -Tail 20 -ErrorAction SilentlyContinue
            throw
        } finally {
            foreach ($child in $players,$world) {
                if ($child -and !$child.HasExited) { $child.Kill(); $child.WaitForExit() }
            }
            if ($down) { Start-TestCluster }
        }
    }
}
