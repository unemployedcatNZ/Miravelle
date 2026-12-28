# Export from the actual game into a new build folder. Never overwrite the reference files.
param([ValidateSet('debug','release','asan')] [string]$Preset = 'debug')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$bin = Join-Path $root "build\$Preset\bin"
$dir = Join-Path $root "build\$Preset\world-check-$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Path $dir | Out-Null
$previous = $env:APPDATA
try {
    $env:APPDATA = $dir
    $export = Join-Path $dir 'velthymyr.collision'
    $process = Start-Process -FilePath "$bin\Miravelle.exe" -WorkingDirectory $bin -WindowStyle Hidden -Wait -PassThru -ArgumentList @('--export-collision', ('"' + $export + '"'))
    if ($process.ExitCode) { throw "World export failed ($($process.ExitCode))" }
    foreach ($name in 'velthymyr.collision','velthymyr.trees') {
        $actual = Get-FileHash -LiteralPath (Join-Path $dir $name)
        $expected = Get-FileHash -LiteralPath (Join-Path "$root\assets\world" $name)
        if ($actual.Hash -ne $expected.Hash) {
            throw "$name differs from the client export in $dir. Review and re-export the world before shipping."
        }
    }
    Write-Host "Collision and resource exports match."
} finally {
    $env:APPDATA = $previous
}
