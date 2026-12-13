#!/usr/bin/env pwsh

param(
    [string]$CMakeToolchainFile,   # kept for backwards compatibility; CMakePresets.json defines the toolchain
    [string]$RevisionNumber = "",
    [switch]$RunTests,
    [switch]$Release,
    [switch]$Help
)

$ErrorActionPreference = "Stop"

if ($Help) {
    Write-Host "Usage: .\build.ps1 [-RunTests] [-Release] [-RevisionNumber <rev>] [-Help]"
    exit 0
}

# Fail on non-zero exit codes of native commands (cmake, ctest).
function Invoke-Native {
    param([string]$Command, [string[]]$Arguments)
    & $Command @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Command $($Arguments -join ' ') failed with exit code $LASTEXITCODE"
    }
}

$BuildType  = if ($Release) { "Release" } else { "Debug" }
$Preset     = if ($Release) { "release" } else { "debug" }
$BuildTests = if ($RunTests) { "ON" } else { "OFF" }

Push-Location -Path "$PSScriptRoot/.."
try {
    $configureArgs = @("--preset", $Preset, "-DBUILD_TEST=$BuildTests")
    if ($RevisionNumber) { $configureArgs += "-DREVISION_NUMBER=$RevisionNumber" }

    Write-Host "INFO: Configuring preset '$Preset' (tests: $BuildTests)"
    Invoke-Native cmake $configureArgs
    Invoke-Native cmake @("--build", "--preset", $Preset, "--parallel")

    if ($RunTests) {
        Write-Host "INFO: Running tests"
        Invoke-Native ctest @("--preset", $Preset)
    }

    Write-Host "INFO: Build ($BuildType) complete"
}
finally {
    Pop-Location
}
