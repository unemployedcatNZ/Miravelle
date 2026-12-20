# With no archive, create a synthetic source. An existing archive is always restored to a new temporary cluster.
param(
    [ValidateSet('debug','release')][string]$Preset = 'release',
    [string]$PgBin,
    [string]$Archive,
    [switch]$Scheduled
)
$ErrorActionPreference = 'Stop'
$tools = $PSScriptRoot
$probe = Join-Path $tools "..\build\$Preset\bin\miravelle_tests.exe"
if (!(Test-Path $probe)) { throw "Build the $Preset tests first" }
if ($Archive -and $Scheduled) { throw 'Use -Scheduled with the synthetic source only' }
$fixture = !$Archive
if (!$fixture) { $Archive = (Resolve-Path -LiteralPath $Archive).Path }
& "$tools\test-database.ps1" -Preset $Preset -PgBin $PgBin -Workload {
    param($bin,$dbPort,$password,$dir)
    $oldPassword = $env:PGPASSWORD
    $env:PGPASSWORD = $password
    $argsDb = @('-w','-h','127.0.0.1','-p',"$dbPort",'-U','test_runner')
    $conn = "host=127.0.0.1 port=$dbPort user=test_runner password=$password"
    try {
        if ($fixture) {
            & "$bin\createdb.exe" @argsDb backup_source
            if ($LASTEXITCODE) { throw 'Source creation failed' }
            $env:MIRAVELLE_TEST_DATABASE = "$conn dbname=backup_source"
            & $probe --backup-seed
            if ($LASTEXITCODE) { throw 'Seed failed' }
            $ini = Join-Path $dir 'fixture.ini'
            $dest = Join-Path $dir 'backups'
            Set-Content -LiteralPath $ini -Value "database = $conn dbname=backup_source" -Encoding ascii
            if ($Scheduled) {
                & "$tools\install-backup.ps1" -TestOnce -Settings $ini -Destination $dest -PgBin $bin
            } else {
                $null = & "$tools\backup-database.ps1" -Settings $ini -Destination $dest -PgBin $bin
            }
            $archives = @(Get-ChildItem -LiteralPath $dest -Filter '*.dump')
            if ($archives.Count -ne 1) { throw 'Expected one completed backup' }
            $Archive = $archives[0].FullName
            # Exercise retention in this fixture folder only. A failed validation must preserve all good backups.
            $expired = Join-Path $dest 'miravelle-20000101T000000000Z.dump'
            Copy-Item -LiteralPath $Archive -Destination $expired
            Copy-Item -LiteralPath "$Archive.json" -Destination "$expired.json"
            [IO.File]::SetLastWriteTimeUtc($expired,[DateTime]::UtcNow.AddDays(-15))
            $sql = @('-X','-v','ON_ERROR_STOP=1','-d','backup_source','-c')
            $null = & "$bin\psql.exe" @argsDb @sql 'ALTER TABLE character_bank RENAME TO missing_bank'
            if ($LASTEXITCODE) { throw 'Failed to prepare validation test' }
            $failed = $false
            try {
                $null = & "$tools\backup-database.ps1" -Settings $ini -Destination $dest -PgBin $bin
            } catch {
                $failed = $_.Exception.Message -like '*failed during validate.*'
            }
            if (!$failed -or (Get-Content "$dest\backup.log" -Tail 1) -notmatch 'FAILED stage=validate' -or
                !(Test-Path $expired) -or (Get-ChildItem $dest -Filter '*.partial') -or
                @(Get-ChildItem $dest -Filter '*.dump').Count -ne 2) { throw 'Failed backup was not handled safely' }
            $null = & "$bin\psql.exe" @argsDb @sql 'ALTER TABLE missing_bank RENAME TO character_bank'
            if ($LASTEXITCODE) { throw 'Failed to reset validation test' }
            $null = & "$tools\backup-database.ps1" -Settings $ini -Destination $dest -PgBin $bin
            if ((Test-Path $expired) -or (Test-Path "$expired.json") -or !(Test-Path $Archive)) {
                throw 'Retention check failed'
            }
            Write-Host '[ OK ] Failed backup logged, incomplete archive discarded, retention checked'
            # Prove the verifier cannot read the original.
            & "$bin\dropdb.exe" @argsDb backup_source
            if ($LASTEXITCODE) { throw 'Could not remove the disposable source' }
        }
        $elapsed = [Diagnostics.Stopwatch]::StartNew()
        $meta = Get-Content -LiteralPath "$Archive.json" -Raw | ConvertFrom-Json
        if ((Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash -ne $meta.sha256) { throw 'Archive checksum mismatch' }
        & "$bin\createdb.exe" @argsDb backup_restore
        if ($LASTEXITCODE) { throw 'Restore database creation failed' }
        & "$bin\pg_restore.exe" @argsDb --no-owner --no-privileges --single-transaction --exit-on-error -d backup_restore $Archive
        if ($LASTEXITCODE) { throw 'Restore failed' }
        $restoreMs = $elapsed.ElapsedMilliseconds
        $env:MIRAVELLE_TEST_DATABASE = "$conn dbname=backup_restore"
        & $probe --restore-check
        if ($LASTEXITCODE) { throw 'Application verification failed' }
        if ($fixture) {
            & $probe --backup-check
            if ($LASTEXITCODE) { throw 'Synthetic account verification failed' }
        }
        $elapsed.Stop()
        if ($fixture) {
            # Only the disposable synthetic restore is changed. The archive stays untouched.
            $null = & "$bin\psql.exe" @argsDb -X -v ON_ERROR_STOP=1 -d backup_restore -c "UPDATE character_bank SET item='retired_fixture_item'"
            if ($LASTEXITCODE) { throw 'Could not prepare incompatible restore fixture' }
            $diagnostic = & $probe --restore-check
            if ($LASTEXITCODE -ne 1 -or !($diagnostic -match 'character_bank.*retired_fixture_item')) {
                throw 'Restore check missed the incompatible bank item or did not identify the affected row'
            }
            Write-Host '[ OK ] Restore check rejected an incompatible bank item and identified its row'
        }
        $point = ([DateTimeOffset]$meta.startedUtc).UtcDateTime.ToString('o')
        Write-Host "Recovery point bound (UTC) $point, bytes $($meta.bytes), restore $restoreMs ms, verified $($elapsed.ElapsedMilliseconds) ms"
    } finally {
        $env:PGPASSWORD = $oldPassword
    }
}
