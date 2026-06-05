# MaidWhisper Runtime Layout

## 1. Purpose

This document defines the distributable Windows runtime layout and the writable user-data boundary.

The application must not depend on its launch working directory. Repository-relative search remains only as a development fallback.

## 2. Installed Runtime Layout

Recommended installed layout:

```text
MaidWhisper/
  MaidWhisperClient.exe
  Qt6Core.dll
  Qt6Gui.dll
  Qt6Network.dll
  Qt6Widgets.dll
  platforms/
    qwindows.dll
  runtime/
    python/
      python.exe
      ...
    server/
      run_server.py
      src/
        ai/
        api/
        bridges/
        utils/
  SetupWizard.bat
  tools/
    gpt-sovits-setup/
      setup-gpt-sovits.ps1
      gpt-sovits-setup.json
```

Rules:

- `MaidWhisperClient.exe` is the desktop entry point.
- Qt runtime DLLs and plugins are deployed beside the executable through `windeployqt`.
- The bundled Python runtime lives under `runtime/python/`.
- The MaidWhisper Python server lives under `runtime/server/`.
- GPT-SoVITS itself remains external and is configured through its launcher script and API URL.
- `SetupWizard.bat` optionally provisions the official GPT-SoVITS Windows integrated package without coupling it to the main installer payload. The default setup package is the official v2Pro `nvidia50` Windows package for v2Pro/v2ProPlus voice weight and RTX 50-series runtime compatibility.

## 3. Writable User Data

Writable data belongs under Qt `AppLocalDataLocation`.

Expected Windows layout:

```text
%LOCALAPPDATA%/
  MaidWhisper/
    MaidWhisper/
      models/
      cache/
        audio/
      provisioning/
        gpt-sovits.json
```

Qt derives the concrete root from the configured organization and application names.

Rules:

- Imported character models, metadata, voices, and subtitles live under `models/`.
- Generated segment audio lives under `cache/audio/`.
- The installed application directory stays read-only.
- Removing the application does not silently delete user models.

Settings remain under Qt `AppConfigLocation`:

```text
settings.json
```

LLM API keys remain in Windows Credential Manager and never enter normal JSON files.

## 4. Runtime Resolution Order

`Core::RuntimePaths` centralizes resolution.

### Models

```text
MAIDWHISPER_MODELS_DIR
  -> AppLocalDataLocation/models
```

### Generated Audio Cache

```text
MAIDWHISPER_DATA_DIR/cache/audio
  -> AppLocalDataLocation/cache/audio
```

### Python Executable

```text
MAIDWHISPER_PYTHON
  -> <app>/runtime/python/python.exe
  -> <app>/python/python.exe
  -> python from PATH
```

### MaidWhisper Server

```text
MAIDWHISPER_SERVER_DIR/run_server.py
  -> <app>/runtime/server/run_server.py
  -> <app>/server/run_server.py
  -> repository upward-search fallback
```

The GPT-SoVITS bridge script is resolved relative to the selected MaidWhisper Server script:

```text
<server>/src/bridges/gpt_sovits_bridge.py
```

## 5. Development Overrides

Environment overrides are intended for development, portable experiments, and packaging verification:

| Variable | Purpose |
| --- | --- |
| `MAIDWHISPER_DATA_DIR` | Override writable application data root |
| `MAIDWHISPER_MODELS_DIR` | Override model library only |
| `MAIDWHISPER_SERVER_DIR` | Override directory containing `run_server.py` |
| `MAIDWHISPER_PYTHON` | Override Python executable path |

Example:

```powershell
$env:MAIDWHISPER_DATA_DIR = "$PWD/.runtime-data"
$env:MAIDWHISPER_SERVER_DIR = "$PWD/server"
$env:MAIDWHISPER_PYTHON = "python"
```

## 6. GPT-SoVITS Provisioning

MaidWhisper can work with an existing GPT-SoVITS installation by selecting a `.bat` or `.cmd` launcher in Settings.

For users who do not already have GPT-SoVITS:

```text
SetupWizard.bat
  -> tools/gpt-sovits-setup/setup-gpt-sovits.ps1
  -> official GPT-SoVITS Windows integrated package
  -> %LOCALAPPDATA%/MaidWhisper/GPT-SoVITS/
  -> MaidWhisper-GPT-SoVITS.cmd
  -> AppLocalDataLocation/provisioning/gpt-sovits.json
```

The download URL, API entry point, API config path, host, and port are stored in `gpt-sovits-setup.json` so upstream package changes can be updated without mixing provision data into the script.

The setup wizard generates a clean `MaidWhisper-tts-infer.startup-template.yaml` beside the GPT-SoVITS installation and points the generated launcher at `MaidWhisper-tts-infer.yaml`. Before each API start, the launcher copies the clean template over the active config. GPT-SoVITS may persist runtime weight switches into the active config, so this template reset prevents an incompatible or half-switched character `.pth`/`.ckpt` pair from blocking the next managed API startup. Per-character weights are still switched after readiness through the HTTP bridge.

The official portable package is treated as a compatibility-first backend. During setup, MaidWhisper probes the bundled PyTorch runtime and compares the detected GPU capability with `torch.cuda.get_arch_list()`. Compatible GPUs use CUDA startup settings; unsupported GPUs automatically fall back to CPU startup settings. GPU acceleration for unsupported newer GPUs should use a user-selected GPT-SoVITS launcher with a PyTorch/CUDA runtime that supports the target GPU.

On the next Client launch, `SettingsRepository` imports a `pending` provision result once, enables the managed GPT-SoVITS launcher, persists its `.cmd` path and API URL, then marks the result as `applied`. This keeps later user edits authoritative.

There is no legacy model migration requirement: earlier working-directory model storage existed only in unpublished development builds.

## 7. Remaining Packaging Work

- Bundle or provision a Windows Python runtime.
- Run `windeployqt`.
- Exercise the GitHub-hosted Windows CI and tagged installer prerelease workflows.
- Exercise `SetupWizard.bat` against the official GPT-SoVITS Windows package.
- Execute clean install, upgrade, and uninstall checks.

Packaging tools now live under:

```text
packaging/
  stage-release.ps1
  build-installer.ps1
  MaidWhisper.iss
  gpt-sovits-setup/
```

The installer technology is Inno Setup 6.

See [Release Checklist](MaidWhisper-Release-Checklist.md).
