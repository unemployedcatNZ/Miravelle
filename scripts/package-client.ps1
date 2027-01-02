#Requires -Version 7.2
# Build and verify a standalone Windows client. Only the ZIP and checksum are for testers.
param([string]$PgBin, [switch]$AllowDirty)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'build/release'
$revision = git -C $root rev-parse HEAD
if ($LASTEXITCODE) { throw 'Cannot identify the source revision' }
$changes = git -C $root status --porcelain
if ($LASTEXITCODE) { throw 'Cannot check the working tree' }
if ($changes -and !$AllowDirty) { throw 'Commit changes first or use -AllowDirty for a local test build.' }

# Release builds also run check-world.ps1. Both scripts throw on failure.
& "$PSScriptRoot/build.ps1" -Preset release
$cache = Get-Content "$build/CMakeCache.txt" -Raw
if ($cache -notmatch '(?m)^CMAKE_BUILD_TYPE:STRING=Release\s*$') { throw 'Expected a Release build' }
if ($cache -notmatch '(?m)^CMAKE_PROJECT_VERSION:STATIC=([0-9.]+)\s*$') { throw 'Missing build version' }
$version = $Matches[1]
$header = Get-Content "$root/shared/include/miravelle/shared/net/protocol/Common.h" -Raw
if ($header -notmatch 'constexpr std::uint32_t kProtocolVersion = (\d+);') { throw 'Missing protocol version' }
$protocol = [int]$Matches[1]
$id = "Miravelle-$version-win-x64-p$protocol-$($revision.Substring(0,10))"
if ($changes) { $id += '-dirty' }
$run = [guid]::NewGuid().ToString('N')
$checks = (New-Item -ItemType Directory -Path "$build/package-check-$run").FullName
Write-Host "Private verification output: $checks"
& "$PSScriptRoot/test-database.ps1" -Preset release -PgBin $PgBin -Diagnostics $checks

# Stage from explicit inputs. The build directory can also contain old binaries and private logs.
$temp = Join-Path ([IO.Path]::GetTempPath()) "Miravelle smoke $run"
New-Item -ItemType Directory -Path $temp | Out-Null
try {
    $stage = (New-Item -ItemType Directory -Path "$temp/stage").FullName
    Copy-Item -LiteralPath "$build/bin/Miravelle.exe" -Destination $stage
    $crt = @(Get-ChildItem -Directory -Path "$env:VCToolsRedistDir/x64/Microsoft.VC*.CRT")
    if ($crt.Count -ne 1) { throw 'Expected one x64 MSVC redistributable directory' }
    $imports = dumpbin /nologo /dependents "$stage/Miravelle.exe"
    if ($LASTEXITCODE) { throw 'Cannot inspect runtime imports' }
    foreach ($line in $imports) {
        $dll = $line.Trim()
        if ($dll -notmatch '^(msvcp|vcruntime|concrt)[\w.]+\.dll$') { continue }
        Copy-Item -LiteralPath "$($crt[0].FullName)/$dll" -Destination $stage
    }
    $assets = git -C $root ls-files -- assets/data assets/fonts assets/ui assets/icon/miravelle.bmp
    if ($LASTEXITCODE -or !$assets) { throw 'Cannot list tracked client assets' }
    foreach ($path in $assets) {
        if ($path -cnotmatch '^assets/data/(quests|creatures|items|npcs|routes|routines)/[\w.-]+\.json$' -and
            $path -cnotmatch '^assets/fonts/((Almendra|AlegreyaSans)(\.ttf|-OFL\.txt)|AlegreyaSans(Medium|Bold)\.ttf)$' -and
            $path -cnotmatch '^assets/ui/((glass|quarry|icons|window-order)\.png|window\.jpg|icons\.txt)$' -and
            $path -cne 'assets/icon/miravelle.bmp') { throw "Review unexpected asset: $path" }
        [IO.Directory]::CreateDirectory((Split-Path "$stage/$path")) | Out-Null
        Copy-Item -LiteralPath "$root/$path" -Destination "$stage/$path"
    }
    [IO.Directory]::CreateDirectory("$stage/assets/world") | Out-Null
    Copy-Item -LiteralPath "$build/bin/assets/world/ground.heights" -Destination "$stage/assets/world/ground.heights"
    @"
Miravelle $version (protocol $protocol) - Windows x64, OpenGL 4.6
Extract the entire ZIP to a new writable folder. Open PowerShell there.
Offline: .\Miravelle.exe --offline
Multiplayer: .\Miravelle.exe --login-server HOST:27400
Replace HOST and port with the login address supplied by the operator.
Use a test account. Keep logs private. Quote $id when reporting bugs.
"@ | Set-Content -LiteralPath "$stage/README.txt" -Encoding utf8
    $files = foreach ($file in Get-ChildItem $stage -Recurse -File | Sort-Object FullName) {
        [ordered]@{
            path = [IO.Path]::GetRelativePath($stage, $file.FullName).Replace('\','/')
            sha256 = (Get-FileHash -LiteralPath $file.FullName).Hash
        }
    }
    [ordered]@{
        build = $id
        version = $version
        protocol = $protocol
        commit = $revision
        dirty = [bool]$changes
        files = $files
    } | ConvertTo-Json -Depth 4 | Set-Content "$stage/manifest.json" -Encoding utf8

    $zip = "$temp/$id.zip"
    $unpacked = "$temp/extracted"
    [IO.Compression.ZipFile]::CreateFromDirectory($stage, $zip)
    [IO.Compression.ZipFile]::ExtractToDirectory($zip, $unpacked)
    $manifest = Get-Content "$unpacked/manifest.json" -Raw | ConvertFrom-Json
    if (@(Get-ChildItem $unpacked -File -Recurse).Count -ne $files.Count + 1) { throw 'Unexpected ZIP contents' }
    foreach ($entry in $manifest.files) {
        if ((Get-FileHash -LiteralPath "$unpacked/$($entry.path)").Hash -ne $entry.sha256) {
            throw "Failed integrity check for $($entry.path)"
        }
    }

    # Use an empty working directory and a system-only search path for the child.
    $work = (New-Item -ItemType Directory -Path "$temp/work").FullName
    $oldPath = $env:Path
    try {
        $env:Path = "$env:SystemRoot\System32;$env:SystemRoot"
        $client = Start-Process -FilePath "$unpacked/Miravelle.exe" -WorkingDirectory $work -WindowStyle Hidden -PassThru -ArgumentList '--package-smoke','smoke.png'
    } finally {
        $env:Path = $oldPath
    }
    if (!$client.WaitForExit(120000)) {
        $client.Kill()
        $client.WaitForExit()
        throw 'Packaged client timed out'
    }
    if (Test-Path "$work/logs/client.log") { Copy-Item "$work/logs/client.log" $checks }
    if ($client.ExitCode -ne 0) { throw "Packaged client exited with $($client.ExitCode)" }
    $log = Get-Content "$checks/client.log" -Raw
    $quests = @($assets -like 'assets/data/quests/*').Count
    foreach ($expected in "Miravelle client v$version protocol $protocol","Loaded $quests quests",'Loaded baked ground heights','Scene ready','Playing offline','Screenshot saved') {
        if (!$log.Contains($expected)) { throw "Missing smoke test evidence: $expected" }
    }
    Copy-Item -LiteralPath "$work/smoke.png" -Destination $checks
    if (!$changes) {
        $head = git -C $root rev-parse HEAD
        if ($LASTEXITCODE -or $head -ne $revision) { throw 'Revision changed while building' }
        $pending = git -C $root status --porcelain
        if ($LASTEXITCODE -or $pending) { throw 'Working tree changed while building' }
    }
    $out = (New-Item -ItemType Directory -Path "$root/build/packages/$run").FullName
    "$((Get-FileHash $zip).Hash)  $id.zip" | Set-Content "$out/$id.zip.sha256" -Encoding ascii
    Copy-Item -LiteralPath $zip -Destination $out
    Write-Host "Verified client: $out\$id.zip"
} finally {
    if ((Resolve-Path -LiteralPath $temp).Path -eq $temp -and
        (Split-Path $temp -Leaf) -match '^Miravelle smoke [0-9a-f]{32}$') {
        Remove-Item -LiteralPath $temp -Recurse -Force
    }
}
