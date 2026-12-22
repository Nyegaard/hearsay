# Builds Hearsay (VST3 + Standalone) in Release. Output: build\Hearsay_artefacts\Release
# -Juce <folder>: use a JUCE 8 checkout you already have instead of downloading one
param([string]$Juce = '', [int]$Jobs = 4)
$ErrorActionPreference = 'Stop'
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
}
$extra = @()
if ($Juce) { $extra += "-DFETCHCONTENT_SOURCE_DIR_JUCE=$((Resolve-Path $Juce).Path)" }
& $cmake -S $PSScriptRoot -B "$PSScriptRoot\build" -A x64 @extra
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& $cmake --build "$PSScriptRoot\build" --config Release --parallel $Jobs --target Hearsay_VST3 Hearsay_Standalone LifeTest ShotTest
exit $LASTEXITCODE
