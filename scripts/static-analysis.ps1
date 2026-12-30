#Requires -Version 7.2
param(
    [ValidateRange(1, 32)] [int]$Jobs = 4,
    [string]$ClangTidy
)
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    & "$PSScriptRoot/build.ps1" -Preset release -ConfigureOnly
    if (!$ClangTidy) {
        $ClangTidy = Join-Path $env:VSINSTALLDIR 'VC/Tools/Llvm/x64/bin/clang-tidy.exe'
        if (!(Test-Path -LiteralPath $ClangTidy)) {
            $ClangTidy = (Get-Command clang-tidy.exe -ErrorAction Stop).Source
        }
    }
    & $ClangTidy --version
    if ($LASTEXITCODE) { throw 'Could not run clang-tidy' }
    python "$PSScriptRoot/static-analysis.py" --tidy $ClangTidy --jobs $Jobs
    if ($LASTEXITCODE) { throw 'C++ static analysis failed. See the diagnostics above.' }
} finally {
    Pop-Location
}
