# MaidWhisper Release Acceptance Matrix

## 1. Purpose

Run this matrix before packaging and after release-blocking fixes.

Record the tested commit, environment, and result for each scenario. Keep failed items open until a fix is verified.

## 2. Test Record

| Field | Value |
| --- | --- |
| Tested commit | Pending |
| Date | Pending |
| Windows version | Pending |
| Qt version | Pending |
| GPT-SoVITS version or commit | Pending |
| LLM provider and model | Pending |
| Tester | Pending |

Result values:

- `Pending`: not executed yet.
- `Pass`: expected behavior confirmed.
- `Fail`: regression found; add an issue note.
- `N/A`: intentionally not applicable to the tested configuration.

## 3. Main Reading Flow

| ID | Scenario | Expected result | Result | Notes |
| --- | --- | --- | --- | --- |
| RF-01 | Trigger background hotkey with auto-start enabled | Captured text starts processing and playback automatically | Pending | |
| RF-02 | Trigger background hotkey with auto-start disabled and `language-config-first` | Text is captured and the panel selects a matching complete language configuration immediately, but processing waits until Play is pressed. A manual language change before Play is preserved. | Pending | |
| RF-03 | Trigger hotkey while the control panel is already visible | Existing panel remains in place and the new input replaces the active reading | Pending | |
| RF-04 | Paste text while the control panel is visible | Existing panel remains in place and the pasted text replaces the active reading | Pending | |
| RF-05 | Enable AI translation and read text already matching the selected language | LLM translation is skipped and synthesis proceeds without an AI restart | Pending | |
| RF-06 | Read mismatched input with AI translation disabled | Status bar warns about the mismatch and exposes explicit Continue | Pending | |
| RF-07 | Continue after mismatch warning | Reading proceeds with the selected language configuration | Pending | |
| RF-08 | Use AI persona only | Output reflects persona instructions without translation | Pending | |
| RF-09 | Use AI translation only | Output is translated to the selected character language | Pending | |
| RF-10 | Use AI persona and translation together | Output is translated and persona wording remains visible | Pending | |

## 4. Draft and Applied Refresh

| ID | Scenario | Expected result | Result | Notes |
| --- | --- | --- | --- | --- |
| DA-01 | Change character with AI preprocessing disabled | Status requests refresh; apply restarts synthesis from the current segment | Pending | |
| DA-02 | Change character with AI persona enabled | Apply restarts from original captured text at AI preprocessing and begins at segment zero | Pending | |
| DA-03 | Change language while translation preprocessing is required | Apply restarts from original captured text at AI preprocessing and begins at segment zero | Pending | |
| DA-04 | Change language while translation preprocessing is not required | Apply restarts synthesis and begins at segment zero | Pending | |
| DA-05 | Change tone | Apply restarts synthesis from the current segment | Pending | |
| DA-06 | Change generation rate or temperature | Apply restarts synthesis from the current segment | Pending | |
| DA-07 | Change playback speed only | Playback rate updates immediately without refresh | Pending | |
| DA-08 | Change split mode | Apply re-segments current processed text and begins at segment zero | Pending | |
| DA-09 | Change an option and switch it back before refresh | Pending refresh clears when draft matches applied state | Pending | |

## 5. Backend and Playback

| ID | Scenario | Expected result | Result | Notes |
| --- | --- | --- | --- | --- |
| BP-01 | Start reading while MaidWhisper backend is unavailable | Status reports the error and retry remains available | Pending | |
| BP-02 | Enable idle release, wait for GPT-SoVITS release, then start reading | Managed GPT-SoVITS wakes before synthesis | Pending | |
| BP-03 | Click a lyrics segment | Playback jumps to the selected segment | Pending | |
| BP-04 | Click several lyrics segments quickly | Newest seek wins; stale queued synthesis is cancelled | Pending | |
| BP-05 | Scroll lyrics manually during playback | Auto-scroll pauses and return-to-current button appears | Pending | |
| BP-06 | Click return-to-current lyrics button | Lyrics jump to the active segment and auto-scroll resumes | Pending | |
| BP-07 | Force a segment generation failure | Retry count and skip behavior follow settings | Pending | |
| BP-08 | Start a multi-segment reading | Buffering and progress display remain visually stable | Pending | |
| BP-09 | Clear generated audio cache from Settings Data page | Active reading is stopped, cache size refreshes, required cache folders are recreated, and the next reading can synthesize normally | Pending | |
| BP-10 | Enable clear cache when floating panel closes, then close the panel during reading | Reading is interrupted, generated audio cache is cleared after cancellation, and settings / models remain intact | Pending | |

## 6. Desktop Lifecycle

| ID | Scenario | Expected result | Result | Notes |
| --- | --- | --- | --- | --- |
| DL-01 | Disable Always On Top, cover the panel, then click the panel | Panel returns above the covering window while focused | Pending | |
| DL-02 | Trigger the background hotkey while the panel is covered | Panel returns above other windows and receives focus | Pending | |
| DL-03 | Close to tray, then open from tray menu | Control panel reopens | Pending | |
| DL-04 | Double-click tray icon | Control panel opens | Pending | |
| DL-05 | Open Settings from tray menu | Settings window opens | Pending | |
| DL-06 | Exit from tray while managed GPT-SoVITS is running | MaidWhisper server and managed GPT-SoVITS terminate | Pending | |
| DL-07 | Change interface language and choose restart now | MaidWhisper restarts and the selected interface language is applied | Pending | |
| DL-08 | Fully restart after changing remembered panel settings | Character, language, tone, playback speed, volume, mute state, and lyrics font size restore | Pending | |
| DL-09 | Start the packaged app when a newer GitHub Release is available | Startup update prompt appears, Update opens the release page, Skip this version suppresses the same version later, Do not remind me again suppresses future automatic prompts, and About GitHub opens the repository | Pending | |

## 7. Automated Checks

Run Python contract tests:

```powershell
Set-Location server
python -m unittest discover -s tests -v
```

Run C++ core tests after configuring a build directory with testing enabled:

```powershell
cmake -S client -B client/cmake-build-debug -DBUILD_TESTING=ON
cmake --build client/cmake-build-debug --target MaidWhisperCoreTests
ctest --test-dir client/cmake-build-debug --output-on-failure
```

## 8. Packaging Gate

Packaging can proceed when:

- All applicable manual scenarios pass.
- Python contract tests pass.
- C++ core tests pass.
- No release-blocking issue remains open.
