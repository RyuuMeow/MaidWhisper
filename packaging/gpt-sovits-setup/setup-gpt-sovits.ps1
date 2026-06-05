param(
    [string]$InstallDirectory = (Join-Path $env:LOCALAPPDATA "MaidWhisper/GPT-SoVITS"),
    [string]$PackageUrl,
    [string]$ArchivePath,
    [string]$ProvisionFilePath,
    [string]$StartupDevice,
    [string]$StartupIsHalf,
    [switch]$ForceDownload,
    [switch]$KeepArchive
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Resolve-FullPath([string]$Path) {
    return [System.IO.Path]::GetFullPath($Path)
}

function Find-ApiEntryPoint([string]$RootPath, [string]$FileName) {
    $matches = @(Get-ChildItem -LiteralPath $RootPath -Filter $FileName -File -Recurse -ErrorAction SilentlyContinue)
    if ($matches.Count -eq 0) {
        return $null
    }

    $rootMatch = $matches | Where-Object { $_.DirectoryName -eq $RootPath } | Select-Object -First 1
    if ($null -ne $rootMatch) {
        return $rootMatch
    }

    return $matches | Select-Object -First 1
}

function Find-PythonExecutable([string]$RootPath) {
    $candidatePaths = @(
        (Join-Path $RootPath "runtime/python.exe"),
        (Join-Path $RootPath "runtime/pythonw.exe"),
        (Join-Path $RootPath "python.exe")
    )

    foreach ($candidatePath in $candidatePaths) {
        if (Test-Path -LiteralPath $candidatePath -PathType Leaf) {
            return $candidatePath
        }
    }

    $recursiveMatch = Get-ChildItem -LiteralPath $RootPath -Filter "python.exe" -File -Recurse -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($null -eq $recursiveMatch) {
        return $null
    }

    return $recursiveMatch.FullName
}

function Invoke-ArchiveExtraction([string]$SourceArchive, [string]$DestinationPath) {
    $sevenZip = Get-Command "7z.exe" -ErrorAction SilentlyContinue
    if ($null -ne $sevenZip) {
        & $sevenZip.Source x "-o$DestinationPath" -y $SourceArchive
        if ($LASTEXITCODE -ne 0) {
            throw "7-Zip extraction failed with exit code $LASTEXITCODE."
        }
        return
    }

    $tar = Get-Command "tar.exe" -ErrorAction SilentlyContinue
    if ($null -ne $tar) {
        & $tar.Source -xf $SourceArchive -C $DestinationPath
        if ($LASTEXITCODE -ne 0) {
            throw "tar extraction failed with exit code $LASTEXITCODE."
        }
        return
    }

    throw "Cannot extract the GPT-SoVITS package. Install 7-Zip or provide tar.exe."
}

function Write-Launcher(
    [string]$LauncherPath,
    [string]$RootPath,
    [string]$PythonPath,
    [string]$ApiEntryPoint,
    [string]$ApiConfigPath,
    [string]$ApiConfigTemplatePath,
    [string]$ApiHost,
    [int]$ApiPort
) {
    $lines = @(
        "@echo off",
        "setlocal",
        "copy /Y `"$ApiConfigTemplatePath`" `"$ApiConfigPath`" >nul",
        "if errorlevel 1 exit /b %errorlevel%",
        "cd /d `"$RootPath`"",
        "`"$PythonPath`" `"$ApiEntryPoint`" -a $ApiHost -p $ApiPort -c `"$ApiConfigPath`""
    )
    Set-Content -LiteralPath $LauncherPath -Value $lines -Encoding ASCII
}

function Read-FlatYamlSection([string]$ConfigPath, [string]$SectionName) {
    $lines = Get-Content -LiteralPath $ConfigPath -Encoding UTF8
    $section = [ordered]@{}
    $inSection = $false

    foreach ($line in $lines) {
        if ($line -match "^$([regex]::Escape($SectionName)):\s*$") {
            $inSection = $true
            continue
        }

        if ($inSection -and $line -match "^\S") {
            break
        }

        if (-not $inSection) {
            continue
        }

        if ($line -match "^\s{2}([^:#]+):\s*(.*)\s*$") {
            $key = $matches[1].Trim()
            $value = $matches[2].Trim()
            $section[$key] = $value
        }
    }

    return $section
}

function Require-YamlValue([System.Collections.Specialized.OrderedDictionary]$Section, [string]$Key, [string]$SectionName) {
    if (-not $Section.Contains($Key) -or [string]::IsNullOrWhiteSpace([string]$Section[$Key])) {
        throw "Missing '$Key' in GPT-SoVITS config section '$SectionName'."
    }

    return [string]$Section[$Key]
}

function Write-MaidWhisperApiConfig(
    [string]$SourceConfigPath,
    [string]$TargetConfigPath,
    [string]$StartupProfile,
    [string]$StartupDevice,
    [string]$StartupIsHalf
) {
    $startup = Read-FlatYamlSection $SourceConfigPath $StartupProfile
    if ($startup.Count -eq 0) {
        throw "GPT-SoVITS startup profile was not found in config: $StartupProfile"
    }

    $device = ""
    if (-not [string]::IsNullOrWhiteSpace($StartupDevice)) {
        $device = $StartupDevice.Trim()
    }
    if ([string]::IsNullOrWhiteSpace($device)) {
        $device = Require-YamlValue $startup "device" $StartupProfile
    }

    $isHalf = ""
    if (-not [string]::IsNullOrWhiteSpace($StartupIsHalf)) {
        $isHalf = $StartupIsHalf.Trim().ToLowerInvariant()
    }
    if ([string]::IsNullOrWhiteSpace($isHalf)) {
        $isHalf = Require-YamlValue $startup "is_half" $StartupProfile
    }

    $lines = @(
        "custom:",
        "  bert_base_path: $(Require-YamlValue $startup "bert_base_path" $StartupProfile)",
        "  cnhuhbert_base_path: $(Require-YamlValue $startup "cnhuhbert_base_path" $StartupProfile)",
        "  device: $device",
        "  is_half: $isHalf",
        "  t2s_weights_path: $(Require-YamlValue $startup "t2s_weights_path" $StartupProfile)",
        "  version: $(Require-YamlValue $startup "version" $StartupProfile)",
        "  vits_weights_path: $(Require-YamlValue $startup "vits_weights_path" $StartupProfile)",
        ""
    )

    $sourceLines = Get-Content -LiteralPath $SourceConfigPath -Encoding UTF8
    $bSkipCustom = $false
    foreach ($line in $sourceLines) {
        if ($line -match "^custom:\s*$") {
            $bSkipCustom = $true
            continue
        }

        if ($bSkipCustom -and $line -match "^\S") {
            $bSkipCustom = $false
        }

        if (-not $bSkipCustom) {
            $lines += $line
        }
    }

    Set-Content -LiteralPath $TargetConfigPath -Value $lines -Encoding UTF8
}

function Test-TorchCudaRuntimeSupport([string]$PythonExecutable) {
    $probeScript = @'
import json
result = {
    "cudaAvailable": False,
    "cudaSupported": False,
    "deviceName": "",
    "capability": "",
    "requiredArch": "",
    "archList": [],
    "torchVersion": "",
    "cudaVersion": "",
    "cudaSmokeTest": False,
    "error": "",
}
try:
    import torch
    result["torchVersion"] = str(getattr(torch, "__version__", ""))
    result["cudaVersion"] = str(getattr(torch.version, "cuda", ""))
    result["cudaAvailable"] = bool(torch.cuda.is_available())
    if result["cudaAvailable"]:
        capability = torch.cuda.get_device_capability(0)
        result["deviceName"] = str(torch.cuda.get_device_name(0))
        result["capability"] = f"{capability[0]}.{capability[1]}"
        result["requiredArch"] = f"sm_{capability[0]}{capability[1]}"
        arch_list = list(torch.cuda.get_arch_list())
        result["archList"] = arch_list
        result["cudaSupported"] = (
            result["requiredArch"] in arch_list
            or f"compute_{capability[0]}{capability[1]}" in arch_list
        )
        try:
            value = torch.ones((1,), device="cuda")
            result["cudaSmokeTest"] = bool(float(value.cpu()[0]) == 1.0)
            result["cudaSupported"] = bool(result["cudaSupported"] or result["cudaSmokeTest"])
        except Exception as cuda_error:
            result["error"] = str(cuda_error)
except Exception as error:
    result["error"] = str(error)
print(json.dumps(result, ensure_ascii=False))
'@

    try {
        $encodedProbeScript = [Convert]::ToBase64String([System.Text.Encoding]::UTF8.GetBytes($probeScript))
        $probeCommand = "import base64; exec(base64.b64decode('$encodedProbeScript').decode('utf-8'))"
        $probeResult = & $PythonExecutable -c $probeCommand 2>&1
        $probeOutput = $probeResult | Select-Object -Last 1
        if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($probeOutput)) {
            $errorSummary = ($probeResult | Select-Object -First 4) -join " "
            if ([string]::IsNullOrWhiteSpace($errorSummary)) {
                $errorSummary = "No probe output."
            }
            return [pscustomobject]@{
                bCudaAvailable = $false
                bCudaSupported = $false
                Summary = "PyTorch CUDA probe failed: $errorSummary"
            }
        }

        $probe = $probeOutput | ConvertFrom-Json
        $summary = if ($probe.cudaAvailable) {
            "GPU=$($probe.deviceName), capability=$($probe.capability), required=$($probe.requiredArch), torch=$($probe.torchVersion), cuda=$($probe.cudaVersion)"
        }
        else {
            "No CUDA device available to the packaged runtime."
        }

        if ($probe.cudaAvailable -and -not $probe.cudaSupported) {
            $summary = "$summary, supported_arch=$($probe.archList -join ',')"
        }

        return [pscustomobject]@{
            bCudaAvailable = [bool]$probe.cudaAvailable
            bCudaSupported = [bool]$probe.cudaSupported
            bCudaSmokeTest = [bool]$probe.cudaSmokeTest
            Summary = $summary
        }
    }
    catch {
        return [pscustomobject]@{
            bCudaAvailable = $false
            bCudaSupported = $false
            Summary = "PyTorch CUDA probe failed: $($_.Exception.Message)"
        }
    }
}

function Resolve-MaidWhisperStartupRuntime(
    [string]$PythonExecutable,
    [string]$RequestedDevice,
    [string]$RequestedIsHalf
) {
    $device = ""
    if (-not [string]::IsNullOrWhiteSpace($RequestedDevice)) {
        $device = $RequestedDevice.Trim().ToLowerInvariant()
    }

    $isHalf = ""
    if (-not [string]::IsNullOrWhiteSpace($RequestedIsHalf)) {
        $isHalf = $RequestedIsHalf.Trim().ToLowerInvariant()
    }

    if ([string]::IsNullOrWhiteSpace($device) -or $device -eq "auto") {
        $probe = Test-TorchCudaRuntimeSupport $PythonExecutable
        if ($probe.bCudaSupported) {
            $resolvedIsHalf = if ([string]::IsNullOrWhiteSpace($isHalf) -or $isHalf -eq "auto") { "true" } else { $isHalf }
            return [pscustomobject]@{
                Device = "cuda"
                IsHalf = $resolvedIsHalf
                Summary = "Selected CUDA startup runtime. $($probe.Summary)"
            }
        }

        return [pscustomobject]@{
            Device = "cpu"
            IsHalf = "false"
            Summary = "Selected CPU startup runtime because packaged CUDA is unavailable or incompatible. $($probe.Summary)"
        }
    }

    if ([string]::IsNullOrWhiteSpace($isHalf) -or $isHalf -eq "auto") {
        $isHalf = if ($device -eq "cuda") { "true" } else { "false" }
    }

    return [pscustomobject]@{
        Device = $device
        IsHalf = $isHalf
        Summary = "Selected configured startup runtime."
    }
}

$configPath = Join-Path $PSScriptRoot "gpt-sovits-setup.json"
if (-not (Test-Path -LiteralPath $configPath -PathType Leaf)) {
    throw "GPT-SoVITS setup configuration was not found: $configPath"
}

$config = Get-Content -LiteralPath $configPath -Raw | ConvertFrom-Json
$targetPath = Resolve-FullPath $InstallDirectory
$resolvedProvisionFilePath = $ProvisionFilePath.Trim()
if ([string]::IsNullOrWhiteSpace($resolvedProvisionFilePath)) {
    $dataRoot = $env:MAIDWHISPER_DATA_DIR
    if ([string]::IsNullOrWhiteSpace($dataRoot)) {
        $dataRoot = Join-Path $env:LOCALAPPDATA "MaidWhisper/MaidWhisper"
    }

    $resolvedProvisionFilePath = Join-Path $dataRoot "provisioning/gpt-sovits.json"
}

$resolvedPackageUrl = $PackageUrl.Trim()
if ([string]::IsNullOrWhiteSpace($resolvedPackageUrl)) {
    $resolvedPackageUrl = [string]$config.packageUrl
}

$packageRootDirectoryName = [string]$config.packageRootDirectoryName
if ([string]::IsNullOrWhiteSpace($packageRootDirectoryName)) {
    $packageRootDirectoryName = [System.IO.Path]::GetFileNameWithoutExtension([string]$config.archiveFileName)
}

Write-Host ""
Write-Host "MaidWhisper GPT-SoVITS Setup"
Write-Host "Target: $targetPath"
Write-Host "Source: $($config.officialDocumentationUrl)"
Write-Host ""

New-Item -ItemType Directory -Path $targetPath -Force | Out-Null
$preferredPackageRoot = Join-Path $targetPath $packageRootDirectoryName
$apiEntry = if (Test-Path -LiteralPath $preferredPackageRoot -PathType Container) {
    Find-ApiEntryPoint $preferredPackageRoot ([string]$config.apiEntryPoint)
}
else {
    $null
}
if ($null -eq $apiEntry) {
    $apiEntry = Find-ApiEntryPoint $targetPath ([string]$config.apiEntryPoint)
}
$downloadedArchive = $false
$archiveToExtract = $null

if ($null -eq $apiEntry -or $ForceDownload -or -not (Test-Path -LiteralPath $preferredPackageRoot -PathType Container)) {
    if (-not [string]::IsNullOrWhiteSpace($ArchivePath)) {
        $archiveToExtract = Resolve-FullPath $ArchivePath
        if (-not (Test-Path -LiteralPath $archiveToExtract -PathType Leaf)) {
            throw "GPT-SoVITS archive was not found: $archiveToExtract"
        }
    }
    else {
        $archiveToExtract = Join-Path ([System.IO.Path]::GetTempPath()) ([string]$config.archiveFileName)
        if ($ForceDownload -or -not (Test-Path -LiteralPath $archiveToExtract -PathType Leaf)) {
            Write-Host "Downloading the official GPT-SoVITS Windows package..."
            $ProgressPreference = "SilentlyContinue"
            Invoke-WebRequest -Uri $resolvedPackageUrl -OutFile $archiveToExtract -UseBasicParsing
            $downloadedArchive = $true
        }
        else {
            Write-Host "Reusing downloaded archive: $archiveToExtract"
        }
    }

    Write-Host "Extracting GPT-SoVITS. This can take a while..."
    Invoke-ArchiveExtraction $archiveToExtract $targetPath
    $apiEntry = if (Test-Path -LiteralPath $preferredPackageRoot -PathType Container) {
        Find-ApiEntryPoint $preferredPackageRoot ([string]$config.apiEntryPoint)
    }
    else {
        $null
    }
    if ($null -eq $apiEntry) {
        $apiEntry = Find-ApiEntryPoint $targetPath ([string]$config.apiEntryPoint)
    }
}

if ($null -eq $apiEntry) {
    throw "GPT-SoVITS API entry point was not found after extraction: $($config.apiEntryPoint)"
}

$gptSovitsRoot = $apiEntry.DirectoryName
$pythonExecutable = Find-PythonExecutable $gptSovitsRoot
if ([string]::IsNullOrWhiteSpace($pythonExecutable)) {
    throw "GPT-SoVITS portable Python runtime was not found under: $gptSovitsRoot"
}

$apiConfigPath = Join-Path $gptSovitsRoot ([string]$config.apiConfigPath)
if (-not (Test-Path -LiteralPath $apiConfigPath -PathType Leaf)) {
    throw "GPT-SoVITS API config was not found: $apiConfigPath"
}

$maidWhisperApiConfigFileName = [string]$config.maidWhisperApiConfigFileName
if ([string]::IsNullOrWhiteSpace($maidWhisperApiConfigFileName)) {
    $maidWhisperApiConfigFileName = "MaidWhisper-tts-infer.yaml"
}

$startupProfile = [string]$config.maidWhisperStartupProfile
if ([string]::IsNullOrWhiteSpace($startupProfile)) {
    $startupProfile = "default_v2"
}

$requestedStartupDevice = [string]$config.maidWhisperStartupDevice
if (-not [string]::IsNullOrWhiteSpace($StartupDevice)) {
    $requestedStartupDevice = $StartupDevice
}

$requestedStartupIsHalf = [string]$config.maidWhisperStartupIsHalf
if (-not [string]::IsNullOrWhiteSpace($StartupIsHalf)) {
    $requestedStartupIsHalf = $StartupIsHalf
}

$startupRuntime = Resolve-MaidWhisperStartupRuntime `
    -PythonExecutable $pythonExecutable `
    -RequestedDevice $requestedStartupDevice `
    -RequestedIsHalf $requestedStartupIsHalf
Write-Host $startupRuntime.Summary

$maidWhisperApiConfigPath = Join-Path $targetPath $maidWhisperApiConfigFileName
$maidWhisperApiConfigTemplatePath = Join-Path $targetPath (
    [System.IO.Path]::GetFileNameWithoutExtension($maidWhisperApiConfigFileName) +
    ".startup-template" +
    [System.IO.Path]::GetExtension($maidWhisperApiConfigFileName)
)
Write-MaidWhisperApiConfig `
    -SourceConfigPath $apiConfigPath `
    -TargetConfigPath $maidWhisperApiConfigTemplatePath `
    -StartupProfile $startupProfile `
    -StartupDevice $startupRuntime.Device `
    -StartupIsHalf $startupRuntime.IsHalf
Copy-Item -LiteralPath $maidWhisperApiConfigTemplatePath -Destination $maidWhisperApiConfigPath -Force

$launcherPath = Join-Path $targetPath "MaidWhisper-GPT-SoVITS.cmd"
Write-Launcher `
    -LauncherPath $launcherPath `
    -RootPath $gptSovitsRoot `
    -PythonPath $pythonExecutable `
    -ApiEntryPoint $apiEntry.FullName `
    -ApiConfigPath $maidWhisperApiConfigPath `
    -ApiConfigTemplatePath $maidWhisperApiConfigTemplatePath `
    -ApiHost ([string]$config.apiHost) `
    -ApiPort ([int]$config.apiPort)

$apiUrl = "http://$($config.apiHost):$($config.apiPort)"
$resultPath = Join-Path $targetPath "MaidWhisper-GPT-SoVITS-Setup.txt"
$resultLines = @(
    "GPT-SoVITS setup completed.",
    "",
    "Select this launch script in MaidWhisper Settings:",
    $launcherPath,
    "",
    "MaidWhisper API startup config:",
    $maidWhisperApiConfigPath,
    "",
    "MaidWhisper clean startup template:",
    $maidWhisperApiConfigTemplatePath,
    "",
    "Startup runtime:",
    "device=$($startupRuntime.Device), is_half=$($startupRuntime.IsHalf)",
    $startupRuntime.Summary,
    "",
    "GPT-SoVITS API URL:",
    $apiUrl
)
Set-Content -LiteralPath $resultPath -Value $resultLines -Encoding UTF8

$provisionPath = Resolve-FullPath $resolvedProvisionFilePath
$provisionDirectory = Split-Path -Parent $provisionPath
New-Item -ItemType Directory -Path $provisionDirectory -Force | Out-Null
$provisionResult = [ordered]@{
    schemaVersion = 1
    status = "pending"
    launchScriptPath = $launcherPath
    apiUrl = $apiUrl
}
$provisionResult | ConvertTo-Json | Set-Content -LiteralPath $provisionPath -Encoding UTF8

if ($downloadedArchive -and -not $KeepArchive) {
    Remove-Item -LiteralPath $archiveToExtract -Force
}

Write-Host ""
Write-Host "GPT-SoVITS setup completed."
Write-Host "Launch script: $launcherPath"
Write-Host "API URL: $apiUrl"
Write-Host "MaidWhisper provision result: $provisionPath"
Write-Host ""
Write-Host "MaidWhisper will import this GPT-SoVITS configuration automatically on its next launch."
