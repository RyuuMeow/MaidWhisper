# MaidWhisper Development Plan

## 1. Planning Rule

This file tracks unfinished work only.

Completed implementation history belongs in git commits. Current architecture belongs in:

- [Project Guide](MaidWhisper.md)
- [System Design](MaidWhisper-System-Design.md)
- [2026-06-05 Analysis](MaidWhisper-Analysis-260605.md)
- [Release Acceptance Matrix](MaidWhisper-Release-Acceptance.md)
- [Runtime Layout](MaidWhisper-Runtime-Layout.md)
- [Release Checklist](MaidWhisper-Release-Checklist.md)
- [CI/CD](MaidWhisper-CI-CD.md)

## 2. Current Milestone

The core product is feature-complete enough to enter public beta stabilization.

Current milestone:

```text
Run release acceptance pass
  -> exercise packaged runtime
  -> verify clean install and GPT-SoVITS setup
  -> publish first beta only after release evidence is recorded
```

## 3. P0: Public Beta Release Blockers

### 3.1 Main Reading Flow Acceptance Pass

Goal: verify the existing feature set as one product flow before packaging.

Required checks:

- Background hotkey capture with auto-start on.
- Background hotkey capture with auto-start off, then Play.
- Clipboard import while the panel is visible.
- Same-language AI translation no-op.
- Language mismatch warning and explicit Continue.
- AI persona only, translation only, and staged translation plus persona.
- Character, language, tone, split-mode, synthesis-rate, voice-rate, and temperature Draft / Applied refresh behavior.
- Backend unavailable retry.
- GPT-SoVITS wake after idle release.
- Tray GPT-SoVITS status, load, and release actions.
- Seek, rapid seek, retry, skip, buffering, predicted progress, and lyrics click-to-jump.
- Lyrics manual scroll, return-to-current action, and persisted font-size slider.
- Manual cache clear and clear-cache-on-panel-close behavior.
- Automatic startup update check, update prompt, skip-version preference, do-not-prompt preference, and About GitHub link.
- Tray close, reopen, exit, Always On Top, and app restart after i18n switch.

Deliverable:

- Record pass/fail results in [Release Acceptance Matrix](MaidWhisper-Release-Acceptance.md).
- Fix release-blocking regressions only.

### 3.2 Packaging and Clean Install Proof

Goal: validate the distributable layout and installer path outside the repository.

Required checks:

- Stage a Release runtime with `packaging/stage-release.ps1`.
- Build a Windows installer with `packaging/build-installer.ps1`.
- Launch the staged app from a directory outside the repository.
- Install on a Windows account without repository files on disk.
- Verify bundled Qt, Python runtime, Server scripts, icons, resources, and SetupWizard files.
- Verify app data paths for settings, models, generated audio cache, and provisioning.
- Verify uninstall keeps user settings and models unless the user explicitly removes them.

Deliverable:

- Record clean install, upgrade, and uninstall results in [Release Checklist](MaidWhisper-Release-Checklist.md).

### 3.3 GPT-SoVITS Provisioning Verification

Goal: reduce setup surprises for users who do not already have GPT-SoVITS.

Required checks:

- Exercise the optional setup wizard on a clean Windows machine.
- Confirm the official Windows integrated package download, extraction, and generated `MaidWhisper-GPT-SoVITS.cmd`.
- Confirm first Client launch imports pending provisioning once.
- Confirm applied provisioning does not overwrite later manual Settings edits.
- Confirm GPU package behavior, CPU fallback messaging, and the manual external-launcher workaround.

Deliverable:

- Record verified runtime limitations in release notes.

## 4. P1: Stabilization Cleanup

### 4.1 Split `SettingsWindow`

Goal: reduce widget responsibility without redesigning the UI.

Candidate extractions:

- Character draft editor and model import transaction.
- LLM provider settings binder.
- Data / cache settings binder.
- Release update presentation.
- Hotkey recorder.

Do this only after release acceptance identifies repeated change pressure in Settings.

### 4.2 Split `ReadingSessionController`

Goal: reduce queue and playback complexity in one controller.

Candidate boundaries:

- Synthesis queue and retry policy.
- Deferred seek and queue-token cancellation.
- Session progress calculation.

Do this only when release stabilization work exposes a boundary that benefits from focused tests.

### 4.3 Split Panel Lifecycle Wiring from `main.cpp`

Goal: keep `main.cpp` as the composition root while reducing UI lifecycle branching.

Candidate boundaries:

- Floating panel show / focus / close behavior.
- Tray action routing.
- Settings-window open and refresh hooks.
- Draft / Applied refresh action routing.

Do this after acceptance testing, not before it.

## 5. P3: Later Features

### 5.1 Baked WAV Export

Goal: preserve the exact MaidWhisper playback character that users hear, including the current sample-rate based speed coloration.

Initial scope:

- Add an Export button to the floating playback panel as the user-facing entry point.
- Open a separate export panel/dialog for export settings instead of expanding the playback panel.
- Export current segment as WAV.
- Export the current reading session as one merged WAV.
- Bake the effective playback sound into the exported file instead of exporting only the raw generated cache audio.
- Effective export rate must account for:
  - GPT-SoVITS synthesis rate, which is already reflected in generated cache audio.
  - Per-character / per-language voice-rate coloration.
  - Current floating panel playback rate at export time.
- Use the same sample-rate reinterpret / resample behavior as the current WinMM playback path for the coloration mode, so exported WAV can reproduce the in-app sound in other players.
- Keep the first version WAV-only to avoid MP3 codec, bitrate, and packaging complexity.

Design notes:

- Keep the floating panel lightweight: it should launch export, not host export configuration.
- The export panel should own target scope, output path, baked/raw mode, and future format options.
- Treat the current floating-panel speed as a temporary playback/export modifier.
- Treat language-level voice-rate as character configuration, alongside synthesis rate and temperature.
- Keep floating-panel speed pitch-preserving; reserve sample-rate tone coloration for language-level voice-rate.
- Do not delete or mutate the generated audio cache while exporting.
- Prefer a small export service behind an interface rather than adding file-writing logic to `ReadingSessionController` or panel widgets.

Start after public beta acceptance unless this becomes a beta differentiator.

### 5.2 Advanced Export Panel

Potential later scope:

- Expandable advanced panel.
- MP3 and WAV output.
- Bitrate selection.
- Export current segment, merged session, or batch segment files.
- Choose whether to bake the effective MaidWhisper playback sound or export raw generated audio.
- Naming template such as `{character}-{text}-{index}`.

Start only after packaging and release stabilization.

### 5.3 Optional Async Pipeline Evolution

Revisit only when another asynchronous text stage is required.

Potential scope:

- Async stage lifecycle.
- Cancellation.
- Stage result events.
- Fallback contract.

The current LLM-before-local-pipeline structure is sufficient for the next release.

## 6. Release Exit Criteria

- Main acceptance matrix passes.
- Packaged app can start without repository-relative paths.
- Managed backend and GPT-SoVITS processes shut down correctly.
- User settings and model metadata survive full restart.
- Generated audio cache can be cleared safely from Settings.
- API keys remain outside normal settings JSON.
- Update check uses CMake-injected app version.
- Automatic update prompt respects skipped versions and do-not-prompt settings.
- GitHub CI/CD and installer release workflows exist, and the first hosted run is recorded before public beta publication.
- GitHub prerelease notes come from `CHANGELOG.md`.
- No tracked runtime cache, build output, model artifact, or release placeholder remains.
- Core policies and serialization have automated tests.
