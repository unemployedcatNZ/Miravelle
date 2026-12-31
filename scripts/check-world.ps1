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
    # People's walks are found from the world, so a change to one can leave the other behind. (Slow in a debug build;
    # the tests still check there that every walk exists and is clear.)
    if ($Preset -eq 'release') {
        $routes = Join-Path $dir 'routes'
        & "$bin\MiravelleServer.exe" --world (Join-Path $root 'assets\world\velthymyr.collision') --bake-routes $routes
        if ($LASTEXITCODE) { throw "Some of the walks in people's days can't be made (listed above)." }
        $shipped = Join-Path $root 'assets\data\routes'
        $names = @(Get-ChildItem -LiteralPath $routes, $shipped -Filter *.json | ForEach-Object Name | Sort-Object -Unique)
        foreach ($name in $names) {
            $texts = foreach ($folder in $routes, $shipped) {
                $path = Join-Path $folder $name
                if (Test-Path -LiteralPath $path) { [IO.File]::ReadAllText($path).Replace("`r", '') } else { '' }
            }
            if ($texts[0] -cne $texts[1]) { throw "assets\data\routes\$name is out of date. Bake the routes again (docs/ROUTINES.md)." }
        }
        Write-Host "Walking routes match."
    }
} finally {
    $env:APPDATA = $previous
}
