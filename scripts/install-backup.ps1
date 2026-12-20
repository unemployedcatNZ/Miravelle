# Run as the Windows account that owns the server settings. Never stores a password in Task Scheduler.
param(
    [ValidateRange(1,3650)][int]$RetentionDays = 14,
    [ValidateRange(0,23)][int]$Hour = 3,
    [string]$PgBin,
    [string]$Settings = "$env:APPDATA\Miravelle\server.ini",
    [string]$Destination = "$env:LOCALAPPDATA\Miravelle\Backups",
    [switch]$TestOnce
)
$ErrorActionPreference = 'Stop'
$scriptFile = Join-Path $PSScriptRoot 'backup-database.ps1'
$exe = "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe"
$arguments = '-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "{0}" -Settings "{1}" -Destination "{2}" -RetentionDays {3}' -f $scriptFile,([IO.Path]::GetFullPath($Settings)),([IO.Path]::GetFullPath($Destination)),$RetentionDays
if ($PgBin) { $arguments += ' -PgBin "{0}"' -f ([IO.Path]::GetFullPath($PgBin)) }
$action = New-ScheduledTaskAction -Execute $exe -Argument $arguments
$principal = New-ScheduledTaskPrincipal -UserId ([Security.Principal.WindowsIdentity]::GetCurrent().Name) -LogonType Interactive -RunLevel Limited
$options = New-ScheduledTaskSettingsSet -StartWhenAvailable -MultipleInstances IgnoreNew -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries
if (!$TestOnce) {
    $trigger = New-ScheduledTaskTrigger -Daily -At ([DateTime]::Today.AddHours($Hour))
    Register-ScheduledTask -TaskName 'Miravelle PostgreSQL backup' -Action $action -Trigger $trigger -Principal $principal -Settings $options
    return
}
# A demand-start task has no recurring trigger. Remove only the task created for this rehearsal.
$name = 'Miravelle backup test ' + [guid]::NewGuid().ToString('N')
$null = Register-ScheduledTask -TaskName $name -Action $action -Principal $principal -Settings $options
try {
    $before = (Get-ScheduledTaskInfo -TaskName $name).LastRunTime
    Start-ScheduledTask -TaskName $name
    $deadline = [DateTime]::UtcNow.AddMinutes(3)
    do {
        Start-Sleep -Milliseconds 500
        $result = Get-ScheduledTaskInfo -TaskName $name
        if ([DateTime]::UtcNow -gt $deadline) { throw 'Scheduled backup timed out' }
    } while ($result.LastRunTime -eq $before -or (Get-ScheduledTask -TaskName $name).State -in 'Queued','Running')
    if ($result.LastTaskResult -ne 0) { throw "Scheduled backup failed with result $($result.LastTaskResult)" }
    Write-Host "Task Scheduler completed $name"
} finally {
    if ((Get-ScheduledTask -TaskName $name).State -in 'Queued','Running') { Stop-ScheduledTask -TaskName $name }
    Unregister-ScheduledTask -TaskName $name -Confirm:$false
}
