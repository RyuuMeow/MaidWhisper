# MaidWhisper Analysis - 2026-06-05

## 1. Scope

This is a final static project scan after the main feature-complete pass and before public beta packaging.

Checked:

- Repository structure and tracked files.
- Current architecture documents.
- Client and Server source layout.
- Large source files and responsibility boundaries.
- Include direction and service boundaries.
- JSON, Markdown, UI, QSS, QRC, and packaging resource separation.
- Placeholder, TODO, mock, dry-run, and demo residue.
- Test inventory.
- Runtime path and GPT-SoVITS provisioning assumptions.
- Generated audio cache management documentation.

Not performed:

- Compilation.
- Runtime execution.
- GPT-SoVITS integration test.
- GUI automation.
- Installer build.

The no-build scope is intentional for this scan.

## 2. Snapshot

| Metric | Result |
| --- | ---: |
| Tracked files | 238 |
| Client C++ headers and sources | 125 files |
| Client C++ source size | about 23,900 lines |
| Server Python source and test modules | 15 files |
| Server Python source and test size | about 1,672 lines |
| Resource JSON files | 9 |
| Prompt Markdown files | 8 |
| Automated test files | 1 C++ test module, 3 Python test modules |
| Manual release test docs | 1 acceptance matrix, 1 release checklist |

Largest source files:

| File | Approximate lines | Current responsibility |
| --- | ---: | --- |
| `client/src/gui/settings/SettingsWindow.cpp` | 3,623 | Settings UI, model draft edits, imports, LLM settings, data/cache page, update presentation, hotkey recorder, logs |
| `client/src/main.cpp` | 1,855 | Composition, UI wiring, panel persistence, tray behavior, refresh apply, cache cleanup routing |
| `client/src/app/reading/reading_session_controller.cpp` | 1,559 | Session, queue, cache, retry, seek, cancellation, playback, progress |
| `client/src/gui/controls/FloatControlPanel.cpp` | 1,187 | Floating UI state and selection behavior |
| `client/src/app/status/app_status_bindings.cpp` | 939 | Status/log mapping and presentation bindings |
| `client/src/services/model/model_library_repository.cpp` | 803 | Model asset and metadata repository |

## 3. Re-Evaluated Scores

| Area | Score | Notes |
| --- | ---: | --- |
| Pipeline clarity | 8/10 | Text states, restart levels, LLM staged preprocessing, preflight, segment identity, and duration estimation are explicit. Refresh apply still crosses `main.cpp`. |
| Code reuse | 8/10 | Parser, TTS, playback, model, status, LLM, runtime paths, lifecycle policy, preprocessing policy, and duration estimator are reusable. The largest widgets still contain local binding logic. |
| Decoupling | 7/10 | Application coordinators now cover import, LLM preprocessing, backend preflight, settings apply, and status binding. `SettingsWindow`, `ReadingSessionController`, and `main.cpp` remain the main broad ownership areas. |
| Data separation | 9/10 | Prompts, provider presets, persona levels, translations, defaults, release config, update preferences, setup package config, app version, credentials, and character metadata have explicit canonical sources. |
| Test readiness | 8/10 | Pure policies and Python contracts have a meaningful baseline. The C++ target and full desktop matrix still need execution in the real environment. |
| Packaging readiness | 7/10 | Runtime layout, staging, installer, CI workflow, setup wizard, and v2ProPlus GPT-SoVITS provisioning are present. Clean install and first hosted workflow runs remain unproven. |

The codebase is past feature construction and into release validation. The highest-return work is evidence: run the acceptance matrix, stage the app, install it cleanly, and only fix regressions that appear there.

Current repository hygiene is acceptable for a public beta candidate:

- Tracked files do not include generated wav/mp3/model artifacts, build outputs, virtual environments, or mock cache contents.
- Runtime cache folders such as `server/mock-cache/` are ignored and not tracked.
- JSON resources parse successfully.
- QRC resource references resolve to existing files.

## 4. What Is Clean

### 4.1 Reading Pipeline Ownership

The reading flow now separates:

- Original captured text.
- Current processed text.
- Current segments.
- Deferred captured input.
- Pending LLM, backend, and model-validation requests.

AI restarts use the original captured text, while segment and synthesis restarts reuse the correct later state.

### 4.2 LLM Preprocessing Boundary

`ReadingTextPreprocessCoordinator` owns mismatch continuation, LLM request construction, staged translation-plus-persona requests, cancellation, and fallback.

Current contract:

- Same-language translation is skipped even when AI character voice is enabled.
- Translation-only and persona-only can run independently.
- Mismatched-language translation plus persona runs as two stages: translate first, then apply character voice.
- If persona fails after translation succeeds, the translated text is used as fallback.

This is cleaner than a single overloaded prompt and reduces provider/model adherence conflicts.

### 4.3 Runtime and Data Separation

Canonical sources are clear:

| Data | Source |
| --- | --- |
| App version | `client/CMakeLists.txt` compile definition |
| Product defaults | `client/resources/settings/default_settings.json` |
| Runtime paths | `client/src/core/config/runtime_paths.*` |
| LLM providers | `client/resources/llm/providers.json` |
| Persona levels | `client/resources/llm/persona_creativity_levels.json` |
| Prompt templates | `client/resources/prompts/*.md` and `prompt_manifest.json` |
| UI translations | `client/resources/i18n/*.json` |
| Update channel | `client/resources/update/release_channel.json` |
| Update prompt preferences | User settings JSON `update` section |
| GPT-SoVITS setup package | `packaging/gpt-sovits-setup/gpt-sovits-setup.json` |
| Character metadata | `models/<character-id>/metadata.json` |
| API key | Windows Credential Manager |
| Generated audio cache | Qt `AppLocalDataLocation/cache/audio`; managed by `AudioCacheManager` |

The remaining data-separation concern is not product data in code. It is release evidence: the installed runtime layout needs to be exercised outside the repository.

### 4.4 Test Baseline

Tracked automated checks cover:

- Restart policy.
- Draft/applied selection merge.
- Same-language LLM no-op decisions.
- Text segmentation.
- Language scoring.
- Segment duration estimation.
- TTS JSON parsing.
- Synthesis identity.
- Model metadata reconciliation.
- Settings preference serialization.
- GPT-SoVITS lifecycle timing policy.
- Python request parsing, generation bounds, model validation, cancellation registry, mock engine construction, and bridge HTTP errors.

The desktop acceptance matrix remains the necessary release gate.

## 5. Findings by Priority

### P0: Manual Release Acceptance Is Still Unrecorded

Risk:

- The feature set is broad enough that pure tests cannot validate real desktop focus behavior, hotkey capture, GPT-SoVITS wake/release, lyrics interaction, or visible progress smoothness.

Next:

1. Execute `doc/MaidWhisper-Release-Acceptance.md`.
2. Record the tested commit and environment.
3. Fix only release-blocking failures before adding more features.

### P0: Packaging and Clean Install Are Still Unproven

Completed infrastructure:

- Runtime path resolver.
- Release staging script.
- Inno Setup installer script.
- GitHub Windows CI workflow.
- GitHub installer prerelease workflow.
- Optional GPT-SoVITS setup wizard.
- v2Pro `nvidia50` package config for v2Pro/v2ProPlus model compatibility.
- CUDA capability probing with CPU fallback.
- One-time provisioning import into Settings.

Remaining proof:

- Release app staged outside the repository.
- Bundled Python runtime verified.
- `windeployqt` output verified.
- Installer generated and installed.
- Setup wizard run on a clean machine.
- Clean install, upgrade, uninstall, and managed-process shutdown recorded.

### P1: `SettingsWindow` Is the Largest Ownership Hotspot

`SettingsWindow.cpp` is now around 3,623 lines.

It still combines:

- Navigation and widget setup.
- General settings binding.
- Character draft editing.
- Model file import and deletion.
- Metadata save.
- LLM provider/model discovery presentation.
- Data / cache management presentation.
- Hotkey recorder.
- Update checker presentation.
- Log filtering and scrolling.

Recommendation:

Split only after beta blockers are known. The first useful boundary is probably a character draft/import transaction helper, because it has real data ownership and test potential.

### P1: `main.cpp` Still Owns Too Much Runtime Wiring

`main.cpp` is around 1,855 lines.

Extracted coordinators have removed much of the business logic, but the composition root still wires:

- Panel show/focus behavior.
- Panel persistence.
- Tray actions.
- Draft/applied refresh apply.
- Generated audio cache cleanup routing.
- Some status action routing.

Recommendation:

Keep construction in `main.cpp`, but consider extracting panel lifecycle and refresh apply after the release pass if those areas keep changing.

### P1: `ReadingSessionController` Is Still a Complex Controller

`ReadingSessionController.cpp` is around 1,559 lines.

It still owns several subdomains:

- Prefetch scheduling.
- Cache invalidation.
- Retry and skip policy.
- Deferred seek and queue-token cancellation.
- Playback handoff.
- Progress calculation.

Recommendation:

The next split should be evidence-driven. Good candidates are synthesis queue/retry or progress/seek calculation, but only after acceptance testing reveals where change pressure actually is.

### P2: Diagnostics Residue Is Intentional

The following are not cleanup targets:

- Mock TTS backend.
- Mock playback service.
- Python dry-run bridge mode.
- `server/mock-cache*/` ignored output.

They are diagnostics paths and should stay clearly labeled.

## 6. Coupling Map

### Healthy Boundaries

| Boundary | Status |
| --- | --- |
| GUI does not call GPT-SoVITS directly | Good |
| Client does not call GPT-SoVITS directly | Good |
| TTS and playback behind interfaces | Good |
| Prompts outside C++ | Good |
| Provider auth rules outside UI | Good |
| Restart planner isolated from widget code | Good |
| Same-language LLM policy shared by import and refresh | Good |
| Segment duration estimation isolated | Good |
| API key outside normal JSON | Good |
| Runtime paths centralized | Good |

### Boundaries to Tighten

| Boundary | Issue |
| --- | --- |
| Composition vs panel lifecycle | `main.cpp` still owns panel focus, persistence, tray, and refresh routing |
| Widget vs model transaction | `SettingsWindow` directly owns model draft/import/save behavior and several settings-page binders |
| Playback controller vs queue policy | `ReadingSessionController` owns queue, retry, seek, progress, cache, and playback |

## 7. Residual Test and Placeholder Inventory

### Tests

| Target | Coverage | Status |
| --- | --- | --- |
| `client/tests/maidwhisper_core_tests.cpp` | Core policies, parser, model metadata, settings, lifecycle timing, duration estimation | Added; execution pending in this scan |
| `server/tests/test_tts_contract.py` | Request parser, aliases, defaults, generation bounds, model validation | Added; execution pending in this scan |
| `server/tests/test_tts_server.py` | Cancellation registry, bounded pruning, mock engine factory | Added; execution pending in this scan |
| `server/tests/test_gpt_sovits_bridge.py` | Bridge HTTP error body handling | Added; execution pending in this scan |
| `doc/MaidWhisper-Release-Acceptance.md` | Full desktop reading flow and lifecycle scenarios | Manual execution pending |

### Placeholders and Local Residue

| Item | Status | Action |
| --- | --- | --- |
| Mock Client TTS and playback | Intentional diagnostics | Keep |
| Python dry-run bridge | Intentional diagnostics | Keep |
| `server/.venv/` | Local environment, not source | Keep untracked/ignored; exclude from source metrics |
| `server/mock-cache*/` | Ignored runtime output | Keep ignored |
| `client/cmake-build-debug/` | Ignored local build output | Keep ignored |

## 8. Recommended Sequence

1. Run and record the manual release acceptance matrix.
2. Fix release-blocking regressions only.
3. Stage the Release runtime outside the repository.
4. Build and install the Windows installer.
5. Exercise SetupWizard and GPT-SoVITS provisioning on a clean Windows environment.
6. Split `SettingsWindow`, `main.cpp`, or `ReadingSessionController` only where stabilization reveals repeated change pressure.

## 9. Expected Improvement After P0

| Area | Current | Expected after P0 evidence |
| --- | ---: | ---: |
| Pipeline clarity | 8/10 | 8/10 |
| Code reuse | 8/10 | 8/10 |
| Decoupling | 7/10 | 7/10 |
| Data separation | 9/10 | 9/10 |
| Test readiness | 8/10 | 9/10 |
| Packaging readiness | 7/10 | 9/10 |

The next gain is not mostly structural. It is confidence: proving the installed app, GPT-SoVITS provisioning, desktop lifecycle, and core reading loop work outside the development environment.
