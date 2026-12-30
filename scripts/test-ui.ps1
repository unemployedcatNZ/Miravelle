#Requires -Version 7.4
# Compare a fresh render with the reviewed PNGs. Never modify the references here.
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    & "$PSScriptRoot/build.ps1" -Preset release -ConfigureOnly
    cmake --build --preset release --target miravelle_ui_preview
    if ($LASTEXITCODE) { throw 'Failed to build UI preview' }

    # Pin the same software rasterizer on developer machines and Windows CI.
    # It is loaded only by the preview copy, never by the game in bin/.
    $dir = (New-Item -ItemType Directory -Force build/ui-check).FullName
    $archive = "$dir/mesa3d-26.3.3-release-msvc.7z"
    if (!(Test-Path $archive)) {
        Invoke-WebRequest 'https://github.com/pal1000/mesa-dist-win/releases/download/26.3.3/mesa3d-26.3.3-release-msvc.7z' -OutFile $archive
    }
    if ((Get-FileHash $archive).Hash -ne '13e1eac06eae95235d9fc539479e76249aae620073db2a9f3724c25a4d92f48c') {
        throw 'Invalid Mesa archive'
    }
    $run = (New-Item -ItemType Directory -Path "$dir/$([guid]::NewGuid().ToString('N'))").FullName
    Write-Host "UI check: $run"
    tar.exe -xf $archive -C $run x64/opengl32.dll x64/libgallium_wgl.dll
    if ($LASTEXITCODE) { throw 'Could not extract Mesa' }
    $work = "$run/x64"
    Copy-Item build/release/bin/miravelle_ui_preview.exe $work
    Copy-Item -LiteralPath tests/ui-baselines -Destination "$work/reference" -Recurse
    $environment = @{
        GALLIUM_DRIVER = 'llvmpipe'
        LP_NATIVE_VECTOR_WIDTH = '128'
        MESA_SHADER_CACHE_DISABLE = 'true'
    }
    $preview = "$work/miravelle_ui_preview.exe"
    $process = Start-Process $preview -WorkingDirectory $work -ArgumentList '--software' -Environment $environment `
        -WindowStyle Hidden -PassThru -RedirectStandardOutput "$run/render.log" -RedirectStandardError "$run/error.log"
    if (!$process.WaitForExit(240000)) {
        $process.Kill()
        $process.WaitForExit()
        throw 'Preview timed out'
    }
    Get-Content "$run/render.log","$run/error.log"
    if ($process.ExitCode) { throw "Preview failed ($($process.ExitCode))" }

    Set-Location -LiteralPath $work
    & $preview --compare
    if ($LASTEXITCODE) { throw "Review reference, ui-preview and difference in $work" }
} finally {
    Pop-Location
}
