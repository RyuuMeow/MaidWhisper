param(
    [Parameter(Mandatory = $true)]
    [string]$ClientExecutable,

    [Parameter(Mandatory = $true)]
    [string]$QtBinDirectory,

    [Parameter(Mandatory = $true)]
    [string]$PythonRuntimeDirectory,

    [string]$OutputDirectory = (Join-Path $PSScriptRoot "stage/MaidWhisper")
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Resolve-RequiredFile([string]$Path, [string]$Description) {
    $resolved = Resolve-Path -LiteralPath $Path -ErrorAction SilentlyContinue
    if ($null -eq $resolved -or -not (Test-Path -LiteralPath $resolved.Path -PathType Leaf)) {
        throw "$Description was not found: $Path"
    }

    return $resolved.Path
}

function Resolve-RequiredDirectory([string]$Path, [string]$Description) {
    $resolved = Resolve-Path -LiteralPath $Path -ErrorAction SilentlyContinue
    if ($null -eq $resolved -or -not (Test-Path -LiteralPath $resolved.Path -PathType Container)) {
        throw "$Description was not found: $Path"
    }

    return $resolved.Path
}

function Copy-DirectoryWithRobocopy([string]$Source, [string]$Destination) {
    New-Item -ItemType Directory -Path $Destination -Force | Out-Null
    & robocopy $Source $Destination /E /XD __pycache__ .idea /XF *.pyc | Out-Host
    if ($LASTEXITCODE -gt 7) {
        throw "robocopy failed with exit code $LASTEXITCODE."
    }
}

$repositoryRoot = Split-Path -Parent $PSScriptRoot
$clientSource = Resolve-RequiredFile $ClientExecutable "MaidWhisper Client executable"
$qtBinSource = Resolve-RequiredDirectory $QtBinDirectory "Qt bin directory"
$pythonSource = Resolve-RequiredDirectory $PythonRuntimeDirectory "Python runtime directory"
$serverSource = Resolve-RequiredDirectory (Join-Path $repositoryRoot "server") "MaidWhisper Server directory"
$serverEntryPoint = Resolve-RequiredFile (Join-Path $serverSource "run_server.py") "MaidWhisper Server entry point"
$setupWizardSource = Resolve-RequiredFile (Join-Path $repositoryRoot "SetupWizard.bat") "GPT-SoVITS setup wizard"
$setupToolsSource = Resolve-RequiredDirectory (Join-Path $PSScriptRoot "gpt-sovits-setup") "GPT-SoVITS setup tools"
$windeployqt = Resolve-RequiredFile (Join-Path $qtBinSource "windeployqt.exe") "windeployqt"

$outputPath = [System.IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $outputPath) {
    $existingItems = @(Get-ChildItem -LiteralPath $outputPath -Force)
    if ($existingItems.Count -gt 0) {
        throw "Output directory is not empty. Remove or archive it before staging: $outputPath"
    }
}

New-Item -ItemType Directory -Path $outputPath -Force | Out-Null
$runtimePath = Join-Path $outputPath "runtime"
$serverTarget = Join-Path $runtimePath "server"
$pythonTarget = Join-Path $runtimePath "python"
$setupToolsTarget = Join-Path $outputPath "tools/gpt-sovits-setup"
New-Item -ItemType Directory -Path $serverTarget -Force | Out-Null

$clientTarget = Join-Path $outputPath "MaidWhisperClient.exe"
Copy-Item -LiteralPath $clientSource -Destination $clientTarget
Copy-Item -LiteralPath $setupWizardSource -Destination (Join-Path $outputPath "SetupWizard.bat")
Copy-Item -LiteralPath $serverEntryPoint -Destination (Join-Path $serverTarget "run_server.py")

$serverRequirements = Join-Path $serverSource "requirements.txt"
if (Test-Path -LiteralPath $serverRequirements -PathType Leaf) {
    Copy-Item -LiteralPath $serverRequirements -Destination (Join-Path $serverTarget "requirements.txt")
}

Copy-DirectoryWithRobocopy (Join-Path $serverSource "src") (Join-Path $serverTarget "src")
Copy-DirectoryWithRobocopy $pythonSource $pythonTarget
Copy-DirectoryWithRobocopy $setupToolsSource $setupToolsTarget

& $windeployqt --release --no-translations $clientTarget
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed with exit code $LASTEXITCODE."
}

$requiredStageFiles = @(
    $clientTarget,
    (Join-Path $serverTarget "run_server.py"),
    (Join-Path $serverTarget "src/bridges/gpt_sovits_bridge.py"),
    (Join-Path $pythonTarget "python.exe"),
    (Join-Path $outputPath "SetupWizard.bat"),
    (Join-Path $setupToolsTarget "setup-gpt-sovits.ps1"),
    (Join-Path $setupToolsTarget "gpt-sovits-setup.json"),
    (Join-Path $outputPath "platforms/qwindows.dll")
)

foreach ($requiredStageFile in $requiredStageFiles) {
    if (-not (Test-Path -LiteralPath $requiredStageFile -PathType Leaf)) {
        throw "Staged runtime is missing required file: $requiredStageFile"
    }
}

$manifest = @(
    "MaidWhisper staged runtime"
    "Client: $clientSource"
    "Qt bin: $qtBinSource"
    "Python runtime: $pythonSource"
    "Server: $serverSource"
    "GPT-SoVITS setup tools: $setupToolsSource"
)
Set-Content -LiteralPath (Join-Path $outputPath "STAGE-MANIFEST.txt") -Value $manifest -Encoding UTF8

Write-Host "MaidWhisper runtime staged at: $outputPath"
