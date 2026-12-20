# Logical backups for the local Windows server. No database password on the command line.
param(
    [string]$Settings = "$env:APPDATA\Miravelle\server.ini",
    [string]$Destination = "$env:LOCALAPPDATA\Miravelle\Backups",
    [ValidateRange(1,3650)][int]$RetentionDays = 14,
    [string]$PgBin
)
$ErrorActionPreference = 'Stop'
$previousPassword = $env:PGPASSWORD
$previousTimeout = $env:PGCONNECT_TIMEOUT
$stage = 'storage'
$lock = $null
$partial = $null
$log = $null
try {
    $Destination = [IO.Path]::GetFullPath($Destination)
    $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User
    $system = [Security.Principal.SecurityIdentifier]::new('S-1-5-18')
    if (!(Test-Path -LiteralPath $Destination)) {
        $null = New-Item -ItemType Directory -Path $Destination
        $acl = Get-Acl -LiteralPath $Destination
        $acl.SetOwner($sid)
        $acl.SetAccessRuleProtection($true, $false)
        foreach ($who in $sid,$system) {
            $acl.AddAccessRule([Security.AccessControl.FileSystemAccessRule]::new(
                $who, 'FullControl', 'ContainerInherit,ObjectInherit', 'None', 'Allow'))
        }
        Set-Acl -LiteralPath $Destination -AclObject $acl
    }
    $folder = Get-Item -LiteralPath $Destination
    $acl = Get-Acl -LiteralPath $Destination
    if (!$folder.PSIsContainer -or ($folder.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        !$acl.AreAccessRulesProtected -or $acl.GetOwner([Security.Principal.SecurityIdentifier]).Value -ne $sid.Value) {
        throw 'Use a new, dedicated backup directory owned by this user'
    }
    foreach ($rule in $acl.GetAccessRules($true,$true,[Security.Principal.SecurityIdentifier])) {
        if ($rule.AccessControlType -eq 'Allow' -and $rule.IdentityReference.Value -notin @($sid.Value,$system.Value)) {
            throw 'Backup folder allows other users'
        }
    }
    $log = Join-Path $Destination 'backup.log'
    $stage = 'lock'
    $lock = [IO.File]::Open((Join-Path $Destination 'backup.lock'),'OpenOrCreate','ReadWrite','None')
    $stage = 'configuration'
    if (!$PgBin) {
        $PgBin = (Get-ChildItem "$env:ProgramFiles\PostgreSQL\*\bin\pg_dump.exe" |
            Sort-Object FullName -Descending | Select-Object -First 1).DirectoryName
    }
    $line = Get-Content -LiteralPath $Settings -Encoding UTF8 | Where-Object { $_ -cmatch '^\s*database\s*=' } | Select-Object -Last 1
    # Support the local, unquoted keyword format documented in README. Reject other endpoints.
    $fields = @{}
    foreach ($part in (($line -replace '^\s*database\s*=', '').Trim() -split '\s+')) {
        if ($part -cnotmatch "^(host|port|dbname|user|password)=([^'\\\s]+)$" -or $fields.ContainsKey($Matches[1])) {
            throw 'Unsupported database setting'
        }
        $fields[$Matches[1]] = $Matches[2]
    }
    if ($fields.Count -ne 5 -or $fields.host -notin 'localhost','127.0.0.1' -or
        $fields.port -notmatch '^\d{1,5}$' -or $fields.dbname -notmatch '^\w+$' -or $fields.user -notmatch '^\w+$') {
        throw 'Expected local PostgreSQL settings'
    }
    $env:PGPASSWORD = $fields.password
    $env:PGCONNECT_TIMEOUT = '10'
    $dbArgs = @('-w','-h',$fields.host,'-p',$fields.port,'-U',$fields.user,'-d',$fields.dbname)
    $stage = 'preflight'
    $schema = & "$PgBin\psql.exe" @dbArgs -X -At -v ON_ERROR_STOP=1 -c 'SELECT version FROM public.schema_version'
    if ($LASTEXITCODE -or "$schema" -notmatch '^\d+$') { throw 'Missing Miravelle schema' }
    $start = [DateTime]::UtcNow
    $name = 'miravelle-' + $start.ToString('yyyyMMddTHHmmssfffZ') + '.dump'
    $final = Join-Path $Destination $name
    $partial = "$final.partial"
    $stage = 'dump'
    & "$PgBin\pg_dump.exe" @dbArgs --format=custom --exclude-table-data=public.login_tickets --lock-wait-timeout=30s --file $partial
    if ($LASTEXITCODE) { throw 'pg_dump failed' }
    $stage = 'validate'
    $toc = & "$PgBin\pg_restore.exe" --list $partial
    if ($LASTEXITCODE) { throw 'Invalid archive' }
    foreach ($table in 'accounts','characters','character_items','character_bank','character_quests','schema_version') {
        if (!($toc -match " TABLE DATA public $table ")) { throw "Missing $table" }
    }
    $meta = [ordered]@{
        startedUtc = $start.ToString('o')
        finishedUtc = [DateTime]::UtcNow.ToString('o')
        schemaVersion = [int]$schema
        sha256 = (Get-FileHash -LiteralPath $partial -Algorithm SHA256).Hash
        bytes = (Get-Item -LiteralPath $partial).Length
    }
    $stage = 'publish'
    $meta | ConvertTo-Json | Set-Content -LiteralPath "$final.json" -Encoding UTF8
    [IO.File]::Move($partial,$final)
    $stage = 'retention'
    $cutoff = $start.AddDays(-$RetentionDays)
    foreach ($old in Get-ChildItem -LiteralPath $Destination -File -Filter 'miravelle-*.dump') {
        if ($old.Name -notmatch '^miravelle-\d{8}T\d{9}Z\.dump$' -or $old.LastWriteTimeUtc -ge $cutoff) { continue }
        $info = $old.FullName + '.json'
        if (!(Test-Path -LiteralPath $info -PathType Leaf)) { continue }
        $manifest = Get-Content -LiteralPath $info -Raw | ConvertFrom-Json
        if ($manifest.sha256 -eq (Get-FileHash -LiteralPath $old.FullName).Hash) {
            Remove-Item -LiteralPath $old.FullName,$info
        }
    }
    Add-Content -LiteralPath $log -Value "$([DateTime]::UtcNow.ToString('o')) OK $name bytes=$($meta.bytes)"
    Write-Output $final
} catch {
    if ($log) { Add-Content -LiteralPath $log -Value "$([DateTime]::UtcNow.ToString('o')) FAILED stage=$stage" }
    throw "Miravelle backup failed during $stage. Check the backup directory, server.ini and PostgreSQL tools."
} finally {
    $env:PGPASSWORD = $previousPassword
    $env:PGCONNECT_TIMEOUT = $previousTimeout
    if ($partial -and (Test-Path -LiteralPath $partial)) { Remove-Item -LiteralPath $partial }
    if ($lock) { $lock.Dispose() }
}
