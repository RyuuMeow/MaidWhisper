# MaidWhisper CI/CD

## 1. Windows CI

`.github/workflows/windows-ci.yml` runs on every push, pull request, and manual
dispatch.

It:

- Installs Python and Qt 6.9.0.
- Runs Python contract tests.
- Configures the Qt Client with `BUILD_TESTING=ON`.
- Builds the Release Client and `MaidWhisperCoreTests`.
- Runs CTest.

## 2. Windows Installer Release

`.github/workflows/windows-installer-release.yml` runs on:

- Tags matching `v*`.
- Manual dispatch.

It repeats the automated checks, stages the runtime, installs Inno Setup,
builds the Windows installer, and uploads the installer as a workflow artifact.

A matching `v*` tag also creates a GitHub prerelease with the installer asset.
Release notes are read from the matching version section in the root
`CHANGELOG.md`; manual dispatch produces an artifact without publishing a
GitHub Release.

The tag must match the CMake version:

```text
client/CMakeLists.txt: MAIDWHISPER_VERSION "1.0.0-beta.1"
Git tag: v1.0.0-beta.1
```

## 3. Runtime Note

The workflow stages the CPython runtime installed by `actions/setup-python`.
Before the first Public Beta, launch the staged application outside the
repository and complete the release checklist on a clean Windows environment.

## 4. First Release

1. Complete [Release Acceptance Matrix](MaidWhisper-Release-Acceptance.md).
2. Confirm `MAIDWHISPER_VERSION`.
3. Update the matching version section in `CHANGELOG.md`.
4. Push normal commits and verify Windows CI.
5. Push the matching tag:

```powershell
git tag v1.0.0-beta.1
git push origin v1.0.0-beta.1
```

6. Verify the workflow artifact and GitHub prerelease installer.
