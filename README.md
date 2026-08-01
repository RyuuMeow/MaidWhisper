<div align="center">

<img src="doc/assets/readme/MaidWhisperBanner.png" alt="MaidWhisper Banner" width="100%">

<h1>MaidWhisper</h1>

<p><em>A system-level Select-to-Speak desktop reader for character voices powered by GPT-SoVITS.</em></p>

<p>
  <a href="https://github.com/RyuuMeow/MaidWhisper/releases">
    <img src="https://img.shields.io/github/v/release/RyuuMeow/MaidWhisper?include_prereleases&style=flat-square&label=release&color=c084fc" alt="Latest Release">
  </a>
  <a href="https://github.com/RyuuMeow/MaidWhisper/blob/main/LICENSE">
    <img src="https://img.shields.io/github/license/RyuuMeow/MaidWhisper?style=flat-square&color=818cf8" alt="License: GPL-3.0">
  </a>
  <img src="https://img.shields.io/badge/platform-Windows%2010%2B-blue?style=flat-square&color=7dd3fc" alt="Platform: Windows 10+">
  <img src="https://img.shields.io/badge/GPT--SoVITS-compatible-green?style=flat-square&color=6ee7b7" alt="GPT-SoVITS Compatible">
  <img src="https://img.shields.io/badge/status-Public%20Beta%20Coming%20Soon-orange?style=flat-square" alt="Status">
</p>

<p>
  <strong>English</strong> ·
  <a href="README.zh-TW.md">繁體中文</a> ·
  <a href="README.zh-CN.md">简体中文</a>
</p>

</div>

---

> [!IMPORTANT]
> **MaidWhisper is preparing for its first public beta.**
> Features, packaging, and GPT-SoVITS integration may still change during beta testing.

> [!CAUTION]
> **An NVIDIA GPU is strongly recommended.**
> GPT-SoVITS may start on some CPU-only systems, but synthesis is usually very slow and can feel unsuitable for daily reading.
> For the intended real-time Select-to-Speak experience, use an NVIDIA GPU with enough VRAM and a compatible CUDA / PyTorch environment.

---

## What Is MaidWhisper?

MaidWhisper is a Windows Select-to-Speak desktop tool for reading selected text with character-based GPT-SoVITS voices.

Instead of opening a heavy WebUI every time, you select text in any app, press a global hotkey, and use a lightweight floating panel to choose the character, language, tone, speed, volume, and playback state.

```text
Select text -> Global hotkey -> Language detection -> Optional LLM preprocessing -> Segmentation -> GPT-SoVITS synthesis -> Playback + lyrics sync
```

## Why Use It?

| Highlight | Description |
| --- | --- |
| System-level trigger | Works from browsers, readers, documents, chat apps, and most selectable text areas. |
| Floating control panel | Control character, language, tone, playback, speed, and volume without returning to a main window. |
| Easy character switching | Manage multiple characters, languages, tones, reference audio, and model files. |
| Daily-use workflow | Designed for repeated reading, not one-off manual generation. |
| No WebUI routine | GPT-SoVITS still generates the voice, while MaidWhisper handles capture, routing, segmentation, playback, and lyrics. |
| Optional AI preprocessing | Translate into the character language or rewrite text toward a configured character speaking style. |

## Preview

<table>
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/GifDemo/QuickDemo_JP.gif" alt="Japanese reading quick demo" width="100%">
    <br/><sub>Select text, trigger MaidWhisper, and read with a character voice</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/GifDemo/QuickDemo_AI_Translate.gif" alt="AI translation quick demo" width="100%">
    <br/><sub>Translate with AI preprocessing, then read in the selected character language</sub>
  </td>
</tr>
</table>

<table>
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/PlaybackPanel_en.png" alt="Floating playback panel" width="100%">
    <br/><sub>Floating playback panel</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/LyricsPanel_en.png" alt="Lyrics panel" width="100%">
    <br/><sub>Clickable lyrics and segment navigation</sub>
  </td>
</tr>
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/CharacterPage_en.png" alt="Character model settings" width="100%">
    <br/><sub>Character model settings</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/LLMPage_en.png" alt="LLM settings" width="100%">
    <br/><sub>AI character style and translation</sub>
  </td>
</tr>
</table>

### Voice Demo

| Demo | Audio |
| --- | --- |
| Character voice demo 1 | [DemoVoice_1.wav](doc/assets/readme/VoiceDemo/DemoVoice_1.wav) |
| Character voice demo 2 | [DemoVoice_2.wav](doc/assets/readme/VoiceDemo/DemoVoice_2.wav) |
| Character voice demo 3 | [DemoVoice_3.wav](doc/assets/readme/VoiceDemo/DemoVoice_3.wav) |
| Character voice demo 4 | [DemoVoice_4.wav](doc/assets/readme/VoiceDemo/DemoVoice_4.wav) |
| Character voice demo 5 | [DemoVoice_5.wav](doc/assets/readme/VoiceDemo/DemoVoice_5.wav) |

> Demo audio is provided only to show the reading workflow and voice output style. Actual results depend on your GPT-SoVITS model, reference audio, synthesis speed, and playback settings.

## Requirements

| Item | Requirement |
| --- | --- |
| OS | Windows 10 or later |
| GPU / VRAM | NVIDIA GPU recommended; CPU-only synthesis is usually very slow |
| GPT-SoVITS model | SoVITS `.pth`, GPT `.ckpt`, reference audio, and matching reference text |
| LLM provider | Optional; required only for AI character style or AI translation |

## Quick Start

1. Download the latest `MaidWhisper-*-Setup.exe` from [GitHub Releases](https://github.com/RyuuMeow/MaidWhisper/releases).
2. Run the installer.
3. If you do not already have GPT-SoVITS, enable the GPT-SoVITS installation option during setup.
4. If you already have GPT-SoVITS installed, follow [Using Your Own GPT-SoVITS Installation](#using-your-own-gpt-sovits-installation) to configure the launcher script and API URL.
5. Open MaidWhisper and go to Settings -> Characters.
6. Add a character, then add a language and tone configuration.
7. Select the `.pth`, `.ckpt`, reference audio, and reference text.
8. Select text in another app and press the default hotkey: `Alt+Shift+M`.
9. Choose the character, language, and tone from the floating panel, then press Play.

### Using Your Own GPT-SoVITS Installation

If you did not enable downloading GPT-SoVITS during MaidWhisper installation and prefer using your pre-existing standalone GPT-SoVITS instance, please note the following crucial steps:

> [!IMPORTANT]
> **1. Launch `api_v2.py`, NOT `webui.py`!**  
> MaidWhisper communicates with GPT-SoVITS over HTTP API requests. Running `webui.py` opens the browser web interface only and does **not** host the required TTS API endpoints.
>
> **2. Port Alignment**  
> The default port for `api_v2.py` is `9880` (`http://127.0.0.1:9880`). If you change the port in your launch script (e.g., `-p 9872`), you MUST update **Settings → General → GPT-SoVITS API URL** in MaidWhisper accordingly.

#### Step 1: Create an API Launch Script (`.bat` or `.cmd`)

Inside your GPT-SoVITS folder, create a `.bat` file (e.g., `start_api_v2.bat`):

**Option A: Official Standalone Windows Package (with bundled Python runtime)**
```cmd
@echo off
:: Switch to GPT-SoVITS root directory
cd /d "%~dp0"

:: Start api_v2.py using the bundled python executable (Default Host: 127.0.0.1, Port: 9880)
runtime\python.exe api_v2.py -a 127.0.0.1 -p 9880
pause
```

**Option B: Conda / Virtual Environment**
```cmd
@echo off
:: Switch to your GPT-SoVITS project directory
cd /d "C:\YourPath\GPT-SoVITS"

:: Activate virtual environment and run api_v2.py
call conda activate gpt-sovits
python api_v2.py -a 127.0.0.1 -p 9880
pause
```

> [!TIP]
> Double-click the `.bat` file to test it. If the console displays `INFO: Uvicorn running on http://127.0.0.1:9880` or a similar startup message, your GPT-SoVITS API server is ready.

#### Step 2: Configure MaidWhisper

1. Open MaidWhisper ⚙️ **Settings → General**.
2. **GPT-SoVITS API URL**: Set to `http://127.0.0.1:9880` (matching your script port).
3. **GPT-SoVITS Launch Script Path**: Select the `start_api_v2.bat` created above.
4. **Auto-start GPT-SoVITS**: (Optional) Enable this option so MaidWhisper can launch the API automatically when reading starts.

MaidWhisper starts the GPT-SoVITS API service when needed. It does not launch the training UI or the full GPT-SoVITS WebUI.


## AI Character Style And Translation

LLM preprocessing is optional.

| Feature | Description |
| --- | --- |
| AI character style | Rewrites text toward the speaking style configured for the selected character. |
| AI translation | Translates input text into the selected character language. |
| Smart skip | If the detected input language already matches the target language and no style rewrite is needed, MaidWhisper skips the LLM call. |

API keys are stored in Windows Credential Manager instead of normal settings JSON.

## Data And Privacy

MaidWhisper is primarily local. Settings, character metadata, model paths, generated audio cache, and playback preferences are stored in the user data folder.

Text is sent to an external LLM provider only when AI character style or AI translation is enabled. If those features are disabled, MaidWhisper can read text through the local GPT-SoVITS workflow without calling an external LLM service.

## GPT-SoVITS Resources

| Resource | Purpose |
| --- | --- |
| [GPT-SoVITS official project](https://github.com/RVC-Boss/GPT-SoVITS) | Installation, versions, and model format documentation |
| [Official Windows package](https://huggingface.co/lj1995/GPT-SoVITS-windows-package) | Windows integrated package used by the setup flow |
| [Hugging Face model search](https://huggingface.co/models?search=GPT-SoVITS) | Community models |
| [ModelScope model search](https://www.modelscope.cn/search?search=GPT-SoVITS) | Community models, especially Chinese resources |
| [GPT-SoVITS Model Collection](https://www.modelscope.cn/models/aihobbyist/GPT-SoVITS_Model_Collection/files) | Community model collection |

> [!WARNING]
> Community models may have unclear licenses or unsafe files. Verify the source, license, model version, and usage rights before using them.

## FAQ

### Does MaidWhisper include character models?

No. MaidWhisper does not provide or host third-party character models, voices, or reference audio. You need to prepare compatible GPT-SoVITS assets yourself.

### Can I use my existing GPT-SoVITS installation?

Yes. In Settings, point MaidWhisper to your existing `.bat` / `.cmd` launcher and GPT-SoVITS API URL.

### Do I need a GPU?

CPU-only usage may work in some environments, but it is usually too slow for daily reading. An NVIDIA GPU is recommended.

### Does MaidWhisper replace GPT-SoVITS WebUI?

No. MaidWhisper focuses on daily reading, hotkeys, floating controls, and playback. Training, slicing, labeling, and fine-tuning still belong in the GPT-SoVITS toolchain.

### Where are API keys stored?

LLM API keys are stored in Windows Credential Manager. Normal settings JSON stores only non-sensitive provider and model settings.

## Developer Documentation

| Document | Description |
| --- | --- |
| [Project Guide](doc/MaidWhisper.md) | Architecture overview and entry points |
| [System Design](doc/MaidWhisper-System-Design.md) | Pipeline contracts and restart strategy |
| [Development Plan](doc/MaidWhisper-Development-Plan.md) | Remaining milestone tasks |
| [Release Checklist](doc/MaidWhisper-Release-Checklist.md) | Release preparation checklist |
| [Release Acceptance Matrix](doc/MaidWhisper-Release-Acceptance.md) | Manual acceptance cases |
| [CI/CD and Windows Installer](doc/MaidWhisper-CI-CD.md) | Automated build and release workflow |
| [2026-06-05 Analysis](doc/MaidWhisper-Analysis-260605.md) | Coupling, data separation, and beta risk review |

## AI Voice Generation Disclaimer

MaidWhisper is a local voice-generation workflow tool. It does not provide, host, or license third-party character models, voice assets, text content, or LLM services.

Users are responsible for ensuring they have the rights to use their models, reference audio, text, character names, and generated output. Do not use generated audio for impersonation, fraud, harassment, misinformation, or other harmful activity.

## Support Development

| Method | Address |
| --- | --- |
| USDT TRC-20 | `TXmghw1R9QaQSKGWEWP9ydr1xj8G1MqHrL` |
| ETH ERC-20 | `0xe7b06b924cbca4b922585a4ccd665cd2c3d0e02c` |

## License

MaidWhisper is released under the [GNU General Public License v3.0](LICENSE).
