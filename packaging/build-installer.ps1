param(
    [string]$IsccExecutable = "iscc.exe",
    [string]$StageDirectory = (Join-Path $PSScriptRoot "stage/MaidWhisper")
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repositoryRoot = Split-Path -Parent $PSScriptRoot
$cmakeFile = Join-Path $repositoryRoot "client/CMakeLists.txt"
$installerScript = Join-Path $PSScriptRoot "MaidWhisper.iss"
$stagePath = [System.IO.Path]::GetFullPath($StageDirectory)

if (-not (Test-Path -LiteralPath (Join-Path $stagePath "MaidWhisperClient.exe") -PathType Leaf)) {
    throw "Staged MaidWhisper runtime was not found: $stagePath"
}

$cmakeContent = Get-Content -LiteralPath $cmakeFile -Raw
$versionMatch = [regex]::Match($cmakeContent, 'set\(MAIDWHISPER_VERSION\s+"([^"]+)"\)')
if (-not $versionMatch.Success) {
    throw "MAIDWHISPER_VERSION was not found in client/CMakeLists.txt."
}

$version = $versionMatch.Groups[1].Value
& $IsccExecutable "/DMyAppVersion=$version" "/DMyStageDirectory=$stagePath" $installerScript
if ($LASTEXITCODE -ne 0) {
    throw "Inno Setup compiler failed with exit code $LASTEXITCODE."
}

Write-Host "MaidWhisper installer generated for version: $version"
