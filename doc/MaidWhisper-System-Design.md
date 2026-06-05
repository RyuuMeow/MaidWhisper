# MaidWhisper System Design

## 1. Design Goals

MaidWhisper is a desktop reading application, not a batch TTS wrapper. Its design must support slow inference, user-driven seek, background capture, runtime configuration changes, and visible recovery states without freezing the UI.

Core goals:

1. Preserve responsive desktop interaction while TTS and LLM work asynchronously.
2. Keep text, synthesis, playback, and lyrics aligned through stable segment identities.
3. Keep optional AI preprocessing outside the mandatory local reading path.
4. Treat GPT-SoVITS and the Python bridge as replaceable external services.
5. Keep product data in explicit JSON, Markdown, metadata, and resource files instead of embedding it in UI code.
6. Prefer small policy objects and services over adding more branches to `main.cpp`.

## 2. Segment-Based Reading Contract

The central unit is a `ReadingSegment`.

```text
ReadingSession
  SessionId
  Segments[]
    SegmentId
    Index
    Text
    Status
```

Each synthesis request adds:

```text
SynthesisIdentity
QueueToken
```

The contract solves four problems:

- Out-of-order TTS responses can be matched to the active session and segment.
- Cached audio can be invalidated when synthesis inputs change.
- Seek and refresh can cancel stale queued work.
- Lyrics highlight follows the same segment index as playback.

The first release intentionally uses segment-level lyrics sync. Word-level alignment would require a different timing contract.

## 3. Text Processing Boundary

```mermaid
flowchart LR
    Source["CapturedSourceText"]
    Gate["Language strategy and mismatch gate"]
    Llm["Optional async LLM preprocessing"]
    Current["CurrentReadingText"]
    Normalize["TextNormalizeStage"]
    Segment["TextSegmentStage"]
    Build["SessionBuildStage"]
    Session["ReadingSession"]

    Source --> Gate
    Gate --> Llm
    Llm --> Current
    Current --> Normalize
    Normalize --> Segment
    Segment --> Build
    Build --> Session
```

The mandatory pipeline is local and synchronous:

```text
TextNormalizeStage -> TextSegmentStage -> SessionBuildStage
```

LLM preprocessing is asynchronous and currently runs before the local stage chain. It is optional by design:

- Provider error falls back to original text.
- Timeout falls back to original text.
- Empty output falls back to original text.
- Same-language translation is skipped, even when persona adaptation is enabled.
- Translation plus persona adaptation is split into translation-only, then persona-only requests.
- If persona adaptation fails after a successful translation, the translated text is used as the fallback.

An async pipeline abstraction may be introduced later if more asynchronous text stages appear. A full rewrite is not justified yet.

## 4. Text State and Restart Policy

The application must distinguish text origin from generated state:

| State | Responsibility |
| --- | --- |
| `CapturedSourceText` | Original import. AI restarts always begin here. |
| `CurrentReadingText` | Latest AI output or original text. Segment restarts begin here. |
| `ReadingSession::Segments` | Existing split result. Synthesis restarts reuse this. |
| `PendingCapturedInput` | Text captured while background auto-start is disabled. It must not trigger processing yet. |

Staging a background capture may apply the configured language hint to the panel immediately. It must not start preprocessing, segmentation, synthesis, or playback. The later Play action preserves any language selected manually after staging.

Restart levels:

| Level | Input | Work repeated |
| --- | --- | --- |
| AI | `CapturedSourceText` | LLM, segmentation, session build, TTS |
| Segment | `CurrentReadingText` | Segmentation, session build, TTS |
| Synthesis | Existing segments | Audio generation only |

Restart matrix:

| Change | Condition | Level | Position |
| --- | --- | --- | --- |
| Character | Persona enabled or translation required | AI | Beginning |
| Character | No AI text change required | Synthesis | Current segment |
| Language | Translation required | AI | Beginning |
| Language | Translation not required | Synthesis | Beginning |
| Tone | Always | Synthesis | Current segment |
| Split mode | Always | Segment | Beginning |

`ReadingRestartPlanner` owns this policy. `ReadingSelectionCoordinator` compares draft and applied selections. Widgets report intent and should not encode restart rules.

## 5. Application Coordinators

| Component | Responsibility |
| --- | --- |
| `ReadingFlowCoordinator` | Original/current text, pending captured text, pending reading start, backend request ids, model validation request ids, LLM request ids |
| `ReadingImportCoordinator` | Selected-text capture status, capture re-entry protection, clipboard reads, deferred hotkey-input staging and consumption |
| `ReadingTextPreprocessCoordinator` | Language gate, explicit mismatch continuation, LLM request construction, LLM completion fallback |
| `ReadingTextPreprocessPolicy` | Pure translation-required and LLM-required decisions shared by import and refresh paths |
| `ReadingBackendPreflightCoordinator` | Managed GPT-SoVITS wake, local backend startup handoff, health gating, retry, model validation, stale-result rejection, pending session start |
| `SettingsApplyCoordinator` | Settings normalization and persistence, runtime policy apply, backend-mode switching, process-manager refresh, pending-work cancellation, post-save reconciliation |
| `AppStatusBindings` | Shared status-item construction, backend, managed-process, and reading-session status/log mapping, UI snapshot and log presentation bridge |
| `GitHubReleaseUpdateChecker` | GitHub latest-release request, release channel loading, semantic-version comparison, and timeout handling |
| `ReadingSelectionCoordinator` | Draft and applied synthesis selections, dirty state, restart result |
| `ReadingRestartPlanner` | Pure selection-change to restart policy |
| `ReadingSessionController` | Built session, queue, cache, retry, seek, playback, synthesis invalidation |
| `AudioCacheManager` | Generated audio cache sizing, manual clearing, and required cache-folder recreation |
| `AppStatusCenter` | Current status and historical logs |

This boundary is partially implemented. `ReadingImportCoordinator` isolates the Windows-facing reading entry operations. `ReadingTextPreprocessCoordinator` owns the language gate, staged LLM preprocessing, cancellation, and fallback through injected UI bindings, without depending on `FloatControlPanel`. `ReadingTextPreprocessPolicy` keeps its LLM decision consistent with refresh apply. `ReadingBackendPreflightCoordinator` owns the asynchronous preflight state machine before session creation. `SettingsApplyCoordinator` owns the post-save runtime apply sequence and receives widget-specific operations through injected bindings. `AppStatusBindings` owns backend, process, and reading-session status mapping and presents status snapshots through injected callbacks. `main.cpp` still wires panel behavior, persistence, tray behavior, and refresh apply directly. The next milestone is release acceptance and packaging exercise.

## 6. Draft and Applied UI State

Selection edits in `FloatControlPanel` do not immediately restart reading.

```text
User changes panel option
  -> draft selection changes
  -> status action shows refresh
  -> user may switch back and clear dirty state
  -> refresh applies final diff
  -> restart planner chooses AI / Segment / Synthesis
```

This protects ongoing playback from incidental UI changes and makes the restart cost explicit.

Settings saves follow the same principle:

- Save persists configuration and rescans model metadata.
- Existing source text remains available.
- Active synthesis identity is updated only through selection reconciliation.
- Refresh applies the required processing level.

## 7. TTS Scheduling, Seek, and Cancellation

`ReadingSessionController` uses a Current + N prefetch window.

```mermaid
sequenceDiagram
    participant Controller as ReadingSessionController
    participant Scheduler as SegmentScheduler
    participant Tts as TtsClientInterface
    participant Server as Python Server
    participant Cache as SegmentAudioCache
    participant Playback as AudioPlaybackInterface

    Controller->>Scheduler: Ensure prefetch window
    Scheduler-->>Controller: Current + N segments
    Controller->>Tts: Request segment with queue token
    Tts->>Server: POST /v1/tts/segments
    Server-->>Tts: audioPath and duration
    Tts-->>Controller: Segment synthesized
    Controller->>Cache: Store audio
    Controller->>Playback: Play active segment
```

Seek behavior:

1. Update UI preview immediately.
2. Defer expensive queue rebuild briefly.
3. Keep only the final rapid-seek target.
4. Rotate queue token.
5. Send `/v1/tts/cancel`.
6. Ignore stale responses by session, segment, identity, and token checks.

This keeps interaction responsive while GPT-SoVITS remains a serialized inference backend.

## 8. Playback Design

Production playback uses `WinAudioPlaybackService`.

Reason:

- Qt Multimedia previously caused Windows audio ducking in some environments.
- Native WinMM `waveOut` gives explicit device release behavior.
- Segment wav playback matches the existing server contract.

Playback has three separate rate concepts:

- Synthesis rate is a language-level GPT-SoVITS generation parameter. It changes generated audio and requires regeneration.
- Voice rate is a character language-level playback coloration parameter. It changes playback sample rate and tone color without regenerating audio.
- Floating panel playback rate is a temporary user tempo modifier. It time-stretches PCM before playback so the panel speed does not intentionally change tone color.

The effective timeline speed is `voiceRate * panelPlaybackRate`, clamped by the playback service. The two inputs stay separate: `voiceRate` owns the colored sample-rate behavior, while `panelPlaybackRate` owns pitch-preserving day-to-day speed control. This keeps generated cache audio stable while preserving MaidWhisper's character-level colored playback sound.

Pending segments use `SegmentDurationEstimator` to predict audio duration from target language, visible text units, punctuation, and synthesis rate. Session progress, seek mapping, and lyrics preview mapping share the same estimator. Generated wav duration becomes authoritative as soon as it is available. The view-level suppression rule remains as a final guard against visible backward jumps while estimates are replaced.

## 9. Backend Boundary

The Client never calls GPT-SoVITS directly.

```text
Qt Client
  -> MaidWhisper Python Server
  -> GptSovitsAdapter
  -> gpt_sovits_bridge.py
  -> GPT-SoVITS HTTP API or external callable
```

HTTP endpoints:

```text
GET  /health
POST /v1/models/validate
POST /v1/tts/segments
POST /v1/tts/cancel
```

Engine modes:

- `mock`: standard-library generated wav for diagnostics.
- `gpt-sovits`: validates assets, serializes synthesis, writes request JSON, invokes bridge subprocess, and returns generated wav path.

The adapter avoids repeated weight switching when `.ckpt` and `.pth` paths have not changed.

## 10. Desktop Process Lifecycle

Two process managers have separate ownership:

| Service | Managed process | Behavior |
| --- | --- | --- |
| `BackendServerProcessManager` | MaidWhisper Python Server | Start local bridge server, stop on disable or application exit |
| `GptSovitsProcessManager` | Configured GPT-SoVITS launcher | Start, poll readiness, idle release, wake, graceful shutdown, process-tree fallback |
| `GptSovitsLifecyclePolicy` | Managed GPT-SoVITS timing rules | Idle-release scheduling, timeout clamping, bounded synchronous shutdown budget |

An externally managed endpoint must never be killed by MaidWhisper.

Packaged runtime paths are centralized in `Core::RuntimePaths`. Repository upward search remains only as a development fallback for Server scripts.

## 11. Model Library Contract

Character assets live under:

```text
models/
  <character-id>/
    metadata.json
    zh/
    en/
    ja/
```

`metadata.json` is the canonical source:

```text
character id
display name
AI character voice text
languages
  model files
  synthesis rate
  temperature
  tones
    id
    display name
    audio file
    subtitle text
```

Complete tone:

```text
reference audio exists AND subtitle text is not empty
```

`ModelLibraryRepository` scans folders, creates missing metadata, reconciles missing files, and imports assets into the library.

`SettingsData::Characters` remains an in-memory SettingsWindow draft model only. Normal settings JSON does not read or write character data. No legacy migration path is kept because the pre-release mirror format was never shipped.

## 12. Configuration and Data Separation

Already separated:

| Data | Source |
| --- | --- |
| Product defaults | `client/resources/settings/default_settings.json` |
| Provider presets | `client/resources/llm/providers.json` |
| Persona freedom levels | `client/resources/llm/persona_creativity_levels.json` |
| Prompt manifest | `client/resources/prompts/prompt_manifest.json` |
| System prompts | `client/resources/prompts/*.md` |
| UI translations | `client/resources/i18n/*.json` |
| Release endpoint | `client/resources/update/release_channel.json` |
| Update prompt preferences | User settings JSON `update` section |
| App version | `client/CMakeLists.txt` compile definition |
| API key | Windows Credential Manager |
| Generated audio cache | Qt `AppLocalDataLocation/cache/audio` |

`client/resources/settings/default_settings.json` is the only product default source for user-editable settings. C++ services normalize configured values but do not define duplicate backend URL, GPT-SoVITS URL, or hotkey defaults.

Remaining cleanup:

- Exercise release staging, GPT-SoVITS provisioning, and installer scripts against a clean Windows install.

Runtime paths are centralized in `Core::RuntimePaths`:

| Data or asset | Resolution |
| --- | --- |
| Models | `MAIDWHISPER_MODELS_DIR` or Qt `AppLocalDataLocation/models` |
| Generated audio | Qt `AppLocalDataLocation/cache/audio`; `AudioCacheManager` recreates `cache/audio/requests` after cleanup |
| Python | Environment override, packaged `runtime/python/python.exe`, then PATH fallback |
| MaidWhisper Server | Environment override, packaged `runtime/server/run_server.py`, then development fallback |

GPT-SoVITS remains an external runtime. The packaged optional `SetupWizard.bat` downloads the official Windows integrated package, extracts it under the user profile, and generates a `.cmd` launcher compatible with the existing Settings field. Download source and API launch defaults stay in `packaging/gpt-sovits-setup/gpt-sovits-setup.json`.

The wizard also writes `AppLocalDataLocation/provisioning/gpt-sovits.json`. On the next Client launch, `SettingsRepository` applies a `pending` result once, enables the managed GPT-SoVITS launcher, persists the `.cmd` path and API URL, then changes the result to `applied`. Applied provisioning never overwrites later manual Settings edits.

See [Runtime Layout](MaidWhisper-Runtime-Layout.md).

Generated audio cache is user-manageable from the Settings Data page. Manual clearing stops active reading work first, removes generated wav and request JSON cache only, then recreates the runtime folders needed by the next synthesis request. The optional clear-on-floating-panel-close setting uses the same cleanup path after panel-close cancellation has completed. It must not delete user settings, credentials, character metadata, model files, or reference audio.

## 13. Status and Error Handling

`AppStatusCenter` distinguishes:

- Mutable current status.
- Append-only log history.
- Optional status action.

Examples:

- Retry backend health check.
- Continue reading after language mismatch.
- Apply pending selection refresh.

Failure handling principles:

1. LLM failure falls back to source text and reports an error status.
2. Backend unavailable state keeps a retry action when reading is pending.
3. Model validation failure blocks synthesis before queue creation.
4. Stale async callbacks are ignored through request ids.
5. Stale TTS responses are ignored through segment identity and queue token.

## 14. Design Priorities

Before adding major features:

1. Run the manual release acceptance matrix.
2. Exercise release staging, GPT-SoVITS provisioning, and installer scripts against a clean Windows install.
3. Split `SettingsWindow` and `ReadingSessionController` only along proven responsibility boundaries.

The current codebase does not need a broad rewrite. It needs release evidence first, then targeted extraction around the places where state ownership is still ambiguous.

## 15. Regression Safety Net

Tracked checks now include:

- C++ `CTest` target for restart planning, draft/applied selection behavior, same-language LLM no-op decisions, text segmentation, language scoring, TTS JSON parsing, synthesis identity, model metadata reconciliation, settings serialization, and GPT-SoVITS lifecycle timing.
- Python `unittest` coverage for TTS request parsing, generation parameter bounds, local model validation, cancellation tokens, and mock engine construction.
- [Release Acceptance Matrix](MaidWhisper-Release-Acceptance.md) for desktop lifecycle, backend, playback, and visible reading-flow behavior.
- [CI/CD](MaidWhisper-CI-CD.md) for GitHub-hosted Windows checks and tagged installer prereleases.

The Python suite can run without GPT-SoVITS. The C++ target intentionally stays small and dependency-light so it can run before broad UI regression testing.
