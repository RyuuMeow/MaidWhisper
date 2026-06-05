# MaidWhisper Packaging

## 1. Toolchain

- A Release build of `MaidWhisperClient.exe`.
- Qt `windeployqt.exe`.
- A redistributable Windows Python runtime containing `python.exe`.
- Inno Setup 6 for installer generation.

The packaged Python runtime must include any modules required by the selected GPT-SoVITS bridge strategy.

GPT-SoVITS itself stays external because its Windows package is large and maintained separately. The installer includes an optional setup wizard for users who do not already have GPT-SoVITS.

## 2. Stage Runtime

From the repository root:

```powershell
.\packaging\stage-release.ps1 `
  -ClientExecutable .\client\cmake-build-release\MaidWhisperClient.exe `
  -QtBinDirectory C:\Qt\6.9.0\msvc2022_64\bin `
  -PythonRuntimeDirectory C:\path\to\python-runtime
```

The script:

- Copies the Client executable.
- Runs `windeployqt`.
- Copies the MaidWhisper Python Server.
- Copies the selected Python runtime.
- Copies the GPT-SoVITS setup wizard and its data file.
- Validates required staged files.
- Refuses to overwrite a non-empty staging directory.

Output:

```text
packaging/stage/MaidWhisper/
```

## 3. Build Installer

After staging:

```powershell
.\packaging\build-installer.ps1 -IsccExecutable "C:\Program Files (x86)\Inno Setup 6\ISCC.exe"
```

`build-installer.ps1` reads `MAIDWHISPER_VERSION` from `client/CMakeLists.txt` and passes it to Inno Setup.

Output:

```text
packaging/output/
```

## 4. GitHub Actions

`.github/workflows/windows-ci.yml` builds and tests normal pushes and pull
requests on GitHub-hosted Windows.

`.github/workflows/windows-installer-release.yml` creates an installer artifact
when manually dispatched. A matching `v*` tag, such as `v1.0.0-beta.1`, also
publishes a GitHub prerelease.

See [CI/CD](../doc/MaidWhisper-CI-CD.md).

## 5. User Data

The installer does not delete imported models, generated audio, settings, or credentials.

See [Runtime Layout](../doc/MaidWhisper-Runtime-Layout.md) and [Release Checklist](../doc/MaidWhisper-Release-Checklist.md).

## 6. GPT-SoVITS Setup Wizard

`SetupWizard.bat` is a separate optional provision tool. It:

- Reads the official package URL from `packaging/gpt-sovits-setup/gpt-sovits-setup.json`.
- Downloads the official Windows integrated package. The default package is the official v2Pro `nvidia50` Windows package so v2Pro/v2ProPlus voice weights and RTX 50-series GPUs use a compatible runtime.
- Extracts with `7z.exe` when available, then falls back to Windows `tar.exe`.
- Finds the portable Python runtime and `api_v2.py`.
- Creates a MaidWhisper-owned startup config that loads the official safe default v4-capable profile instead of reusing a `custom` section that may point to a user model or an incompatible CUDA runtime.
- Creates `MaidWhisper-GPT-SoVITS.cmd` for the Settings launcher field.
- Writes the expected API URL, `http://127.0.0.1:9880`, into a setup result text file.
- Writes a pending provision JSON under MaidWhisper user data.

The wizard is offered as an unchecked post-install action and as a Start menu shortcut. Existing GPT-SoVITS users can continue selecting their own `.bat` or `.cmd` launcher.

On the next MaidWhisper launch, the pending provision JSON is imported once. MaidWhisper enables its managed GPT-SoVITS launcher, stores the generated `.cmd` path and API URL in normal settings, then marks the provision result as applied. Later manual Settings changes are not overwritten.

The generated launcher uses `MaidWhisper-tts-infer.yaml`, created beside the setup output. GPT-SoVITS may rewrite that active config when `/set_gpt_weights` is called, so setup also creates `MaidWhisper-tts-infer.startup-template.yaml` and the launcher copies the template over the active config before every API start. This prevents a failed or partial weight switch from persisting a mixed-character `custom` section and blocking the next startup. The setup script probes the bundled PyTorch runtime, compares the detected GPU capability with `torch.cuda.get_arch_list()`, and performs a tiny CUDA smoke test: compatible GPUs use `device: cuda` / `is_half: true`, while incompatible or unavailable CUDA runtimes fall back to `device: cpu` / `is_half: false`. Character-specific `.pth` and `.ckpt` files are still selected per request through the HTTP bridge after the API is ready.

For local diagnostics, `setup-gpt-sovits.ps1` also accepts `-StartupDevice cuda -StartupIsHalf true` to force the generated startup config to CUDA when the user has verified that the selected GPT-SoVITS runtime supports the GPU.

Users who want GPU acceleration on a GPU unsupported by the official portable package can select their own GPT-SoVITS launcher in Settings, such as a conda environment with a PyTorch/CUDA build that supports their GPU.

The setup data is pinned to the latest known v4 RTX 50-capable GPT-SoVITS Windows package. The wizard prefers the configured package root when an older GPT-SoVITS package already exists under the same install directory, so rerunning setup after an upgrade does not silently reuse the old runtime.
