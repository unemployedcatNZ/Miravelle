# Run all tests against a fresh loopback-only PostgreSQL cluster. Never uses server.ini.
param(
    [ValidateSet('debug','release','asan')] [string]$Preset = 'debug',
    [string]$PgBin,
    [string]$Diagnostics,
    [switch]$OutagesOnly,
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
    function Start-TestCluster {
        & "$PgBin\pg_ctl.exe" -D $data -l "$dir\postgres.log" -o "-h 127.0.0.1 -p $port" -w start
        if ($LASTEXITCODE) { throw "PostgreSQL startup failed. See $dir\postgres.log" }
    }
    Start-TestCluster
    $started = $true
    $env:MIRAVELLE_TEST_DATABASE = "host=127.0.0.1 port=$port dbname=postgres user=test_runner password=$secret"
    if ($Workload) {
        & $Workload $PgBin $port $secret $dir
    } else {
        if (!$OutagesOnly) {
            if ($Diagnostics) {
                & $test --require-all 2>&1 | Tee-Object -FilePath "$Diagnostics/tests.log"
            } else {
                & $test --require-all
            }
            if ($LASTEXITCODE) { throw "Tests failed" }
        }

        # Only this parent process controls pg_ctl, always against the cluster created above.
        # The test signals once it has observed the intended query blocked on a table lock.
        $env:MIRAVELLE_TEST_DATABASE = "host=127.0.0.1 port=$port dbname=postgres user=test_runner password=$secret connect_timeout=2"
        $probe = Start-Process -FilePath $test -ArgumentList '--queue-crash' -WorkingDirectory $dir -PassThru -WindowStyle Hidden -RedirectStandardOutput "$dir\queue.log" -RedirectStandardError "$dir\queue.err"
        function Wait-OutageSignal([string]$name) {
            $deadline = [DateTime]::UtcNow.AddSeconds(60)
            while (!(Test-Path -LiteralPath "$dir\$name")) {
                if ($probe.HasExited) { throw "Outage test exited before $name" }
                if ([DateTime]::UtcNow -ge $deadline) { throw "Timed out waiting for $name" }
                Start-Sleep -Milliseconds 50
            }
        }
        try {
            Wait-OutageSignal "full.stop"
            Write-Host "Interrupting a full journal queue in the disposable cluster"
            $probe.Kill()
            $probe.WaitForExit()
            $probe = Start-Process -FilePath $test -ArgumentList '--outages' -WorkingDirectory $dir -PassThru -WindowStyle Hidden -RedirectStandardOutput "$dir\out.log" -RedirectStandardError "$dir\err.log"
            foreach ($phase in 'login','load','autosave','logout','crash') {
                Wait-OutageSignal "$phase.stop"
                Write-Host "Interrupting $phase in the disposable cluster"
                & "$PgBin\pg_ctl.exe" -D $data -m fast -w stop
                if ($LASTEXITCODE) { throw "Could not stop test cluster" }
                $started = $false
                New-Item -ItemType File -Path "$dir\$phase.down" | Out-Null
                Wait-OutageSignal "$phase.start"
                if ($phase -eq 'crash') {
                    # Kill only the synthetic test process, while its disposable cluster is down.
                    $probe.Kill()
                    $probe.WaitForExit()
                }
                Start-TestCluster
                $started = $true
                if ($phase -eq 'crash') {
                    $probe = Start-Process -FilePath $test -ArgumentList '--recover' -WorkingDirectory $dir -PassThru -WindowStyle Hidden -RedirectStandardOutput "$dir\recover.log" -RedirectStandardError "$dir\recover.err"
                    break
                }
                New-Item -ItemType File -Path "$dir\$phase.up" | Out-Null
            }
            if (!$probe.WaitForExit(60000) -or $probe.ExitCode -ne 0) { throw "Outage tests failed" }
        } finally {
            if (!$probe.HasExited) { $probe.Kill(); $probe.WaitForExit() }
            if ($Diagnostics) {
                $files = @{ 'queue.log'='queue.log'; 'queue.err'='queue-stderr.log'; 'out.log'='outages.log'; 'err.log'='outages-stderr.log'; 'recover.log'='recovery.log'; 'recover.err'='recovery-stderr.log' }
                foreach ($name in $files.Keys) {
                    if (Test-Path "$dir/$name") {
                        Copy-Item -LiteralPath "$dir/$name" -Destination (Join-Path $Diagnostics $files[$name])
                    }
                }
            }
            if ($probe.ExitCode -eq 0) {
                Get-Content "$dir\recover.log" -Tail 1
            } else {
                Get-Content "$dir\queue.log","$dir\queue.err","$dir\out.log","$dir\err.log","$dir\recover.log","$dir\recover.err" -ErrorAction SilentlyContinue
            }
        }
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
