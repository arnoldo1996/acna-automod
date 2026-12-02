[CmdletBinding()]
param([switch]$Clean, [switch]$Tests)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$buildDir = Join-Path $root "build"

function Find-CMake {
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $candidates = @(
        "C:\Program Files\Microsoft Visual Studio\2022\*\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe",
        "C:\Program Files (x86)\Microsoft Visual Studio\2022\*\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    ) | ForEach-Object { Get-ChildItem $_ -ErrorAction SilentlyContinue } | Select-Object -First 1
    if ($candidates) { return $candidates.FullName }
    throw "CMake not found. Install CMake or the VS2022 C++ workload."
}

$cmake = Find-CMake

if ($Clean -and (Test-Path $buildDir)) {
    Remove-Item -Recurse -Force $buildDir
}

Write-Host "Configuring ACNA AUTOMOD..."
& $cmake -S $root -B $buildDir -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) { throw "Configure failed." }

Write-Host "Building VST3 + Standalone..."
& $cmake --build $buildDir --config Release --target ACNA_AUTOMOD_VST3 ACNA_AUTOMOD_Standalone -- /m
if ($LASTEXITCODE -ne 0) { throw "Build failed." }

if ($Tests) {
    Write-Host "Building and running tests..."
    & $cmake --build $buildDir --config Release --target AUTOMOD_TESTS -- /m
    if ($LASTEXITCODE -ne 0) { throw "Test build failed." }
    $testExe = Join-Path $buildDir "AUTOMOD_TESTS_artefacts\Release\AUTOMOD_TESTS.exe"
    if (Test-Path $testExe) {
        & $testExe
        if ($LASTEXITCODE -ne 0) { throw "Tests failed." }
    }
}

$dist = Join-Path $root "dist"
New-Item -ItemType Directory -Force -Path $dist | Out-Null

$vst3 = Join-Path $buildDir "ACNA_AUTOMOD_artefacts\Release\VST3\ACNA AUTOMOD.vst3"
if (Test-Path $vst3) {
    Remove-Item -Recurse -Force (Join-Path $dist "ACNA AUTOMOD.vst3") -ErrorAction SilentlyContinue
    Copy-Item -Recurse $vst3 $dist
    Write-Host "VST3 -> dist\ACNA AUTOMOD.vst3"
}

$exe = Join-Path $buildDir "ACNA_AUTOMOD_artefacts\Release\Standalone\ACNA AUTOMOD.exe"
if (Test-Path $exe) {
    Copy-Item $exe $dist -Force
    Write-Host "Standalone -> dist\ACNA AUTOMOD.exe"
}

Write-Host "Done." -ForegroundColor Green
