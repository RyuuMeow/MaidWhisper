# MaidWhisper Project Guide

## 1. Project Overview

MaidWhisper is a Windows desktop AI voice companion and long-form reading helper.

The user selects text in any desktop application and presses a global hotkey. The Qt Client captures the selected text, optionally applies LLM translation or character-voice adaptation, segments the text, requests GPT-SoVITS synthesis through the Python Server, and plays segment audio while a lyrics window highlights the active segment.

```text
Selected text
  -> capture
  -> language strategy and mismatch gate
  -> optional LLM preprocessing
  -> local segmentation
  -> backend health and model validation
  -> segment synthesis
  -> audio cache and playback
  -> lyrics highlight
```

Current product status:

- Core reading flow is implemented and usable.
- Real GPT-SoVITS HTTP bridging is implemented.
- Desktop lifecycle, tray behavior, i18n, LLM preprocessing, draft/applied refresh, lyrics interaction, manual update checking, and startup update prompts are implemented.
- The next milestone is stabilization and packaging, not another large feature wave.

See:

- [System Design](MaidWhisper-System-Design.md)
- [Development Plan](MaidWhisper-Development-Plan.md)
- [2026-06-05 Analysis](MaidWhisper-Analysis-260605.md)

## 2. Runtime Architecture

```mermaid
flowchart LR
    User["User selects text"]
    Capture["Windows input capture"]
    Panel["FloatControlPanel"]
    Flow["ReadingFlowCoordinator"]
    Llm["LlmTextPreprocessor"]
    Pipeline["Normalize -> Segment -> Session"]
    Session["ReadingSessionController"]
    Backend["Python MaidWhisper Server"]
    Gpt["GPT-SoVITS API"]
    Playback["WinAudioPlaybackService"]
    Lyrics["LyricsWidget"]
    Status["AppStatusCenter"]

    User --> Capture
    Capture --> Panel
    Panel --> Flow
    Flow --> Llm
    Llm --> Pipeline
    Pipeline --> Session
    Session --> Backend
    Backend --> Gpt
    Session --> Playback
    Session --> Lyrics
    Session --> Status
    Status --> Panel
```

The system uses a segment-based asynchronous pipeline. Audio is generated and played per segment rather than as a single large file or streaming token flow.

Each segment is tracked by:

- `SessionId`
- `SegmentId`
- `Index`
- `SynthesisIdentity`
- `QueueToken`

These values keep synthesis, cache, playback, cancellation, seek, and lyrics highlight aligned even when requests finish out of order.

## 3. Repository Layout

```text
client/
  CMakeLists.txt
  resources/
    i18n/
    icons/
    llm/
    prompts/
    settings/
    styles/
    ui/
    update/
    windows/
  src/
    app/
      pipeline/
      reading/
      settings/
      status/
    core/
    domain/
    gui/
    parser/
    services/
server/
  run_server.py
  src/
    ai/
    api/
    bridges/
doc/
```

Client layer responsibilities:

| Layer | Location | Responsibility |
| --- | --- | --- |
| `core` | `client/src/core/` | Windows hotkey, clipboard, input simulation, build config |
| `parser` | `client/src/parser/` | Text segmentation, language scoring, segmentation registry |
| `domain` | `client/src/domain/` | Data structures and enums |
| `app` | `client/src/app/` | Reading flow, restart policy, selection state, pipeline orchestration |
| `services` | `client/src/services/` | Backend, LLM, settings, model library, status, playback, TTS, system integration |
| `gui` | `client/src/gui/` | Qt widgets and presentation behavior |
| `resources` | `client/resources/` | UI files, QSS, prompts, JSON config, translations, icons |

The intended dependency direction is:

```text
gui -> app -> services -> external runtime
          \-> domain
parser ------> domain
core --------> Windows APIs
```

`client/src/main.cpp` is currently the composition root. Core runtime orchestration has been extracted into `client/src/app/`; panel presentation, persistence, tray behavior, and refresh apply remain the main cleanup targets.

## 4. Client Reading Flow

### 4.1 Input Entry Points

Reading can start from:

- Global hotkey capture through `HotkeyManager`, `SelectedTextCapture`, `InputSimulator`, and `ClipboardReader`.
- Clipboard import from `FloatControlPanel`.
- A pending captured input when hotkey auto-start is disabled and the user later presses Play.

`ReadingImportCoordinator` owns capture status, capture re-entry protection, clipboard reads, deferred hotkey-input staging, and Play-time pending-input consumption. `main.cpp` still wires the panel display behavior and chooses the visible-panel or background language strategy.

The panel applies different language strategies depending on whether the application is hidden in the background or already visible:

- `none`: preserve the selected character language.
- `language-config-first`: switch to the detected language only when the current character has a complete tone configuration for it.

A deferred background hotkey capture applies its background language hint as soon as the panel opens. Pressing Play later preserves any language the user selected while reviewing the staged input.

A complete tone requires both:

- Reference audio file.
- Reference subtitle text.

If selected language and detected input language do not match while AI translation is disabled, the status row shows a warning and requires explicit continuation.

### 4.2 Text State

`ReadingFlowCoordinator` preserves separate text states:

| State | Meaning | Used by |
| --- | --- | --- |
| `CapturedSourceText` | Original imported text | AI restart |
| `CurrentReadingText` | Latest processed text, or original text when AI is skipped | Segment restart |
| `ReadingSession::Segments` | Current segmented text | Synthesis restart |
| `PendingCapturedInput` | Captured text not yet authorized to process | Hotkey auto-start off |

AI restarts always use `CapturedSourceText`, never a previous AI output. This prevents repeated persona or translation drift.

### 4.3 Optional LLM Preprocessing

`LlmTextPreprocessor` runs before local segmentation.

`ReadingTextPreprocessCoordinator` owns the application orchestration around that service: language mismatch continuation, request construction, staged requests, cancellation, and fallback behavior when the LLM is unavailable. It receives UI callbacks from the composition root instead of depending on the floating panel directly. `ReadingTextPreprocessPolicy` provides the shared same-language translation no-op decision for imported text and Draft / Applied refresh.

It can independently apply:

- AI character voice adaptation.
- Translation into the selected character language.

The translation request is skipped when:

- Translation is enabled.
- Detected input language already matches the selected target language.

When translation and AI character voice are both required, the coordinator runs two LLM requests:

```text
source text
  -> translation only
  -> character voice only
```

This keeps translation accuracy and persona adherence from competing in one prompt. If the second stage fails after translation succeeds, MaidWhisper reads the translated text instead of returning to the source language.

Character-voice freedom levels are loaded from JSON and prompt Markdown:

- Conservative
- Natural
- Expressive
- Free

Provider presets, auth header rules, model discovery endpoints, fallback model lists, timeout floors, and request body patches are stored in `client/resources/llm/providers.json`.

### 4.4 Local Pipeline

After optional LLM preprocessing, `ReadingSessionController::StartFromText()` builds a reading session through:

```text
TextNormalizeStage
  -> TextSegmentStage
  -> SessionBuildStage
```

The local stages are synchronous. LLM preprocessing remains an asynchronous step before this stage chain.

### 4.5 Backend Preflight

HTTP synthesis starts only after:

```text
managed GPT-SoVITS wake if needed
  -> MaidWhisper backend health check
  -> model asset validation
  -> reading session start
```

`ReadingBackendPreflightCoordinator` owns this application-level state machine. It centralizes managed GPT-SoVITS wake, local backend startup handoff, health retry, model validation, stale async-result rejection, and the final pending session start. The underlying process managers and HTTP services remain reusable infrastructure.

The validation endpoint checks:

- `.pth` model.
- `.ckpt` model.
- Reference audio.
- Reference subtitle text.
- GPT-SoVITS bridge script in real mode.

### 4.6 Segment Synthesis and Playback

`ReadingSessionController` manages:

- Current + N prefetch.
- Segment cache.
- Playback state.
- Retry and skip behavior.
- Queue-token cancellation.
- Deferred seek commit.
- Session progress.

Pending segments use `SegmentDurationEstimator` for language-aware duration prediction until generated wav duration becomes available. Progress, seek mapping, and lyrics preview mapping share this estimate to reduce visible progress stalls while later audio is still being generated.

Production playback uses `WinAudioPlaybackService` and native WinMM `waveOut`. Mock TTS and mock playback remain available as diagnostics implementations behind interfaces.

## 5. Restart Policy

Panel selections are draft values until the user presses refresh. Switching back to the applied values removes the pending state.

| Restart level | Source | Result |
| --- | --- | --- |
| AI restart | `CapturedSourceText` | Run AI preprocessing, segmentation, and synthesis again |
| Segment restart | `CurrentReadingText` | Re-segment and synthesize again |
| Synthesis restart | Existing segments | Regenerate audio only |

| Selection change | Condition | Restart | Position |
| --- | --- | --- | --- |
| Character | Persona enabled or translation required | AI | Beginning |
| Character | No AI text change required | Synthesis | Preserve current segment |
| Language | Translation required | AI | Beginning |
| Language | Translation not required | Synthesis | Beginning |
| Tone | Always | Synthesis | Preserve current segment |
| Split mode | Always | Segment | Beginning |

Translation is considered required only when translation is enabled and the source language differs from the target language.

## 6. Desktop UI

### 6.1 FloatControlPanel

The floating panel provides:

- Play, pause, previous segment, next segment.
- Playback rate and volume.
- Character, language, tone, and split-mode selection.
- Clipboard import.
- Lyrics and settings entry points.
- Status action button.

It filters out:

- Characters with no complete tone.
- Languages with no complete tone.
- Incomplete tones.

The panel restores persisted character, language, tone, split mode, playback rate, volume, and mute state at full application startup. Its screen position is not persisted.

Playback speed is intentionally split:

- Synthesis rate is stored with each character language model and affects GPT-SoVITS generation. Changing it requires regeneration.
- Voice rate is stored with each character language model and colors playback with sample-rate based speed and pitch behavior. Changing it does not require regeneration.
- The floating panel speed is a temporary pitch-preserving tempo control. It is still combined with voice rate for the playback timeline, but it does not intentionally recolor the voice.

### 6.2 LyricsWidget

Lyrics are synchronized at segment granularity.

Implemented behaviors:

- Active segment highlight.
- Previous segment dimming.
- Click a segment to seek.
- Preserve window geometry when a new session arrives while the window is already open.
- Disable auto-follow after manual scroll.
- Overlay button to return to the current segment and resume auto-follow.
- Immediate, persisted titlebar font-size slider.

### 6.3 SettingsWindow

Settings includes:

- General and desktop behavior.
- Model management.
- Reading recovery and preload options.
- LLM provider configuration.
- AI character voice.
- AI translation.
- Data and generated audio cache management.
- Logs.
- About GitHub link and manual GitHub Release update checking.

Model edits use a draft workflow. File imports, metadata writes, and deletions are applied on Save.

`SettingsApplyCoordinator` owns the runtime sequence after Save: normalize and persist preferences, apply desktop and reading policies, refresh process managers, clear stale pending work, rescan the model library, and reconcile draft/applied selection state. Widget-specific updates and backend factories remain injected by `main.cpp`.

`AppStatusBindings` owns shared status-item construction, backend health mapping, local-server and GPT-SoVITS process status/log mapping, reading-session status/debug mapping, and the injected UI snapshot/log presentation bridge.

## 7. Canonical Data Sources

| Data | Canonical source | Notes |
| --- | --- | --- |
| App version | `client/CMakeLists.txt` | Injected as `MAIDWHISPER_VERSION`, exposed through `BuildConfig::VERSION` and Qt app metadata |
| Product defaults | `client/resources/settings/default_settings.json` | Sole canonical source for default user settings; defaults include English interface language and `Alt+Shift+M` |
| User settings | `%APPDATA%/.../settings.json` via `QStandardPaths::AppConfigLocation` | General preferences only |
| LLM API key | Windows Credential Manager | Not written into normal settings JSON |
| Character assets | Runtime `models/<character-id>/` | Models, audio, and `metadata.json` |
| Character metadata | `models/<character-id>/metadata.json` | Canonical source for persona, language model files, synthesis rate, temperature, and tones |
| Generated audio cache | Qt `AppLocalDataLocation/cache/audio` | Runtime wav and request JSON cache; safe to clear from Settings Data page |
| LLM providers | `client/resources/llm/providers.json` | Provider presets and auth rules |
| Persona levels | `client/resources/llm/persona_creativity_levels.json` | Prompt id and temperature per freedom level |
| Prompt templates | `client/resources/prompts/*.md` and `prompt_manifest.json` | System prompts stay outside C++ |
| UI translations | `client/resources/i18n/*.json` | English source strings with JSON translations |
| Update channel | `client/resources/update/release_channel.json` | GitHub Release endpoint and page |
| Update preferences | User settings JSON `update` section | Skipped versions and do-not-prompt flag |
| Release notes | `CHANGELOG.md` | Versioned notes consumed by tagged installer releases |

`SettingsData::Characters` is used only as an in-memory SettingsWindow draft. Normal user settings JSON does not persist character metadata.

## 8. Python Server

The Python Server is a standard-library HTTP bridge with two engine modes:

- `mock`
- `gpt-sovits`

Endpoints:

```text
GET  /health
POST /v1/models/validate
POST /v1/tts/segments
POST /v1/tts/cancel
```

In real mode:

```text
Client
  -> MaidWhisper Python Server
  -> GptSovitsAdapter
  -> gpt_sovits_bridge.py
  -> external GPT-SoVITS HTTP API
```

The adapter serializes requests per segment, serializes GPT-SoVITS inference through a lock, avoids unnecessary weight switching, and checks queue-token cancellation before entering expensive inference.

## 9. Managed Processes

`BackendServerProcessManager`:

- Starts `server/run_server.py` for the local MaidWhisper backend.
- Resolves packaged Server and Python assets through `Core::RuntimePaths`.
- Uses repository upward search only as a development fallback.
- Writes generated audio under Qt `AppLocalDataLocation`.
- Stops the managed backend process when disabled or when the app exits.

`GptSovitsProcessManager`:

- Starts a configured GPT-SoVITS `.bat` or `.cmd`.
- Polls `/openapi.json` until ready.
- Can release an app-managed GPT-SoVITS process after idle timeout.
- Wakes it before reading.
- Requests graceful shutdown and falls back to process-tree termination.
- Uses `GptSovitsLifecyclePolicy` for idle scheduling, timeout bounds, and the synchronous shutdown wait budget.

Only processes started by MaidWhisper are managed this way. External endpoints are not terminated.

For users without GPT-SoVITS, the packaged optional `SetupWizard.bat` downloads the official Windows integrated package and creates a Settings-compatible `.cmd` API launcher. The next Client launch imports that configuration once and enables managed GPT-SoVITS startup automatically. GPT-SoVITS stays external to the MaidWhisper installer payload.

## 10. Status and Logs

`AppStatusCenter` separates:

- Status items: current actionable or active state.
- Log events: append-only history for the Settings log page.

FloatControlPanel shows a selected status snapshot rather than full logs.

Priority:

```text
Error > Loading > Warning > Ready
Reading / TTS / Playback > Backend > Capture > ModelLibrary > Settings > System > Debug
```

Shipping builds gate verbose debug output with `MAIDWHISPER_SHIPPING`.

## 11. Common Entry Points

| Goal | Start here |
| --- | --- |
| Change application wiring | `client/src/main.cpp` |
| Change hotkey capture | `client/src/core/hotkey/`, `client/src/core/input/`, `client/src/core/clipboard/` |
| Change text segmentation | `client/src/parser/text/`, `client/src/app/pipeline/` |
| Change restart decisions | `client/src/app/reading/reading_restart_planner.*`, `reading_selection_coordinator.*` |
| Change pending reading flow | `client/src/app/reading/reading_flow_coordinator.*` |
| Change synthesis, seek, retry, or playback queue | `client/src/app/reading/reading_session_controller.*` |
| Change panel behavior | `client/src/gui/controls/FloatControlPanel.*` |
| Change lyrics behavior | `client/src/gui/lyrics/LyricsWidget.*` |
| Change settings UI | `client/src/gui/settings/SettingsWindow.*` |
| Change settings persistence or runtime apply | `client/src/services/settings/`, `client/src/app/settings/settings_apply_coordinator.*` |
| Change generated audio cache management | `client/src/services/storage/audio_cache_manager.*`, `client/src/gui/settings/SettingsWindow.*` |
| Change backend or process status mapping | `client/src/app/status/app_status_bindings.*` |
| Change character assets | `client/src/services/model/model_library_repository.*` |
| Change LLM preprocessing | `client/src/services/llm/`, `client/resources/llm/`, `client/resources/prompts/` |
| Change backend process lifecycle | `client/src/services/backend/` |
| Change Python API | `server/src/api/`, `server/src/ai/`, `server/src/bridges/` |
| Change automated checks or release workflows | `client/tests/`, `server/tests/`, `.github/workflows/`, `doc/MaidWhisper-Release-Acceptance.md`, `doc/MaidWhisper-CI-CD.md` |
| Change installed runtime paths | `client/src/core/config/runtime_paths.*`, `doc/MaidWhisper-Runtime-Layout.md` |

## 12. Current Direction

The next release work should prioritize:

1. Main reading-flow acceptance testing.
2. Exercising release staging, installer generation, and clean installation.
3. Testing the GPT-SoVITS setup wizard on a clean Windows environment.
4. Splitting `SettingsWindow` and `ReadingSessionController` only where stabilization work benefits from a smaller boundary.

Do not start another large feature wave before this pass is recorded.
