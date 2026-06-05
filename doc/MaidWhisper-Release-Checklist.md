# MaidWhisper Release Checklist

## 1. Build Inputs

- [ ] Update `MAIDWHISPER_VERSION` in `client/CMakeLists.txt`.
- [ ] Produce a Release Client executable.
- [ ] Select a redistributable Windows Python runtime.
- [ ] Confirm the selected Qt `windeployqt.exe`.
- [ ] Run automated Python tests.
- [ ] Run C++ core tests.
- [ ] Confirm `.github/workflows/windows-ci.yml` passes on GitHub-hosted Windows.

## 2. Stage Runtime

- [ ] Run `packaging/stage-release.ps1`.
- [ ] Confirm `MaidWhisperClient.exe` exists at the staging root.
- [ ] Confirm Qt DLLs and `platforms/qwindows.dll` exist.
- [ ] Confirm `runtime/python/python.exe` exists.
- [ ] Confirm `runtime/server/run_server.py` exists.
- [ ] Confirm `runtime/server/src/bridges/gpt_sovits_bridge.py` exists.
- [ ] Confirm `SetupWizard.bat` and `tools/gpt-sovits-setup/` exist.
- [ ] Launch the staged app from a directory outside the repository.
- [ ] Confirm models are stored under Qt `AppLocalDataLocation/models`.
- [ ] Confirm generated audio is stored under Qt `AppLocalDataLocation/cache/audio`.
- [ ] Confirm Settings Data page shows generated audio cache location and size.
- [ ] Confirm clearing generated audio cache recreates `cache/audio` and `cache/audio/requests`.

## 3. Build Installer

- [ ] Install Inno Setup 6.
- [ ] Run `packaging/build-installer.ps1`.
- [ ] Confirm the installer version matches the CMake version.
- [ ] Confirm the installer is created under `packaging/output/`.
- [ ] Confirm `.github/workflows/windows-installer-release.yml` uploads the installer artifact.
- [ ] Confirm a matching `v*` tag creates a GitHub prerelease with the installer asset.

## 4. Clean Install

- [ ] Install on a Windows user account without repository files on disk.
- [ ] Launch from the Start menu.
- [ ] Add or import a character.
- [ ] Configure GPT-SoVITS launcher and API URL.
- [ ] Run the optional GPT-SoVITS setup wizard on a machine without GPT-SoVITS.
- [ ] Confirm the generated `MaidWhisper-GPT-SoVITS.cmd` starts `api_v2.py` on `127.0.0.1:9880`.
- [ ] Launch MaidWhisper and confirm the generated launcher and API URL are imported automatically.
- [ ] Confirm the provision JSON changes from `pending` to `applied`.
- [ ] Change the launcher manually, restart MaidWhisper, and confirm the applied provision does not overwrite the edit.
- [ ] Configure an LLM provider and API key.
- [ ] Clear generated audio cache from Settings and confirm the next reading succeeds.
- [ ] Complete the [Release Acceptance Matrix](MaidWhisper-Release-Acceptance.md).
- [ ] Exit from tray and confirm managed processes terminate.

## 5. Upgrade

- [ ] Install a previous build.
- [ ] Import a model and adjust panel settings.
- [ ] Install the new build over the previous build.
- [ ] Confirm settings remain available.
- [ ] Confirm Credential Manager API key remains available.
- [ ] Confirm imported models remain available.

## 6. Uninstall

- [ ] Uninstall MaidWhisper.
- [ ] Confirm installed runtime files are removed.
- [ ] Confirm imported models are not silently deleted.
- [ ] Decide whether generated audio cache should be retained or removed by an explicit user action.
- [ ] Decide whether settings and Credential Manager entries need an explicit cleanup option.
