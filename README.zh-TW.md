<div align="center">

<img src="doc/assets/readme/MaidWhisperBanner.png" alt="MaidWhisper Banner" width="100%">

<h1>MaidWhisper</h1>

<p><em>系統級 Select-to-Speak 桌面朗讀工具，讓你喜愛的角色，用她的聲音陪你閱讀。</em></p>

<!-- Badges -->
<p>
  <a href="https://github.com/RyuuMeow/MaidWhisper/releases">
    <img src="https://img.shields.io/github/v/release/RyuuMeow/MaidWhisper?include_prereleases&style=flat-square&label=release&color=c084fc" alt="Latest Release">
  </a>
  <a href="https://github.com/RyuuMeow/MaidWhisper/blob/main/LICENSE">
    <img src="https://img.shields.io/github/license/RyuuMeow/MaidWhisper?style=flat-square&color=818cf8" alt="License: GPL-3.0">
  </a>
  <img src="https://img.shields.io/badge/platform-Windows%2010%2B-blue?style=flat-square&color=7dd3fc" alt="Platform: Windows 10+">
  <img src="https://img.shields.io/badge/GPT--SoVITS-compatible-green?style=flat-square&color=6ee7b7" alt="GPT-SoVITS Compatible">
  <a href="https://github.com/RyuuMeow/MaidWhisper/stargazers">
    <img src="https://img.shields.io/github/stars/RyuuMeow/MaidWhisper?style=flat-square&color=fbbf24" alt="Stars">
  </a>
  <img src="https://img.shields.io/badge/status-Public%20Beta%20Coming%20Soon-orange?style=flat-square" alt="Status">
</p>

<!-- Language switcher -->
<p>
  <a href="README.md">English</a> ·
  <strong>繁體中文</strong> ·
  <a href="README.zh-CN.md">简体中文</a>
</p>

</div>

---

> [!IMPORTANT]
> **MaidWhisper 正在準備第一個 Public Beta。**
> 功能、安裝流程與 GPT-SoVITS 整合仍可能在 beta 期間調整。
> 建議先閱讀系統需求、GPT-SoVITS 說明與免責聲明，再開始測試。

> [!CAUTION]
> **建議使用 NVIDIA GPU。**
> GPT-SoVITS 可以在部分 CPU 環境啟動，但語音生成通常會非常慢，日常朗讀體驗可能接近不可用。
> 若想把 MaidWhisper 當成即時、系統級 Select-to-Speak 工具使用，建議準備可正常執行 GPT-SoVITS 的 NVIDIA 顯示卡、足夠 VRAM，以及相容的 CUDA / PyTorch 環境。

---

## 目錄

- [這是什麼？](#這是什麼)
- [為什麼選 MaidWhisper？](#為什麼選-maidwhisper)
- [預覽](#預覽)
- [主要功能](#主要功能)
- [系統需求](#系統需求)
- [專案狀態](#專案狀態)
- [快速開始](#快速開始)
- [AI 口吻與翻譯](#ai-口吻與翻譯)
- [資料與隱私](#資料與隱私)
- [GPT-SoVITS 參考資源](#gpt-sovits-參考資源)
- [常見問題](#常見問題)
- [開發者文件](#開發者文件)
- [免責聲明](#ai-語音生成免責聲明)
- [支持開發](#支持開發)
- [License](#license)

---

## 這是什麼？

**MaidWhisper** 是一套 Windows Select-to-Speak 桌面工具，後端基於 [GPT-SoVITS](https://github.com/RVC-Boss/GPT-SoVITS) 進行即時語音生成。

它的目標不是再做一個複雜 WebUI，而是把 GPT-SoVITS 變成日常可以順手使用的系統級朗讀工具：選取任意視窗的文字，按下全域快捷鍵，彈出式控制面板會立即接手朗讀、角色切換、語言切換與歌詞同步。

MaidWhisper 適合閱讀小說、網頁、文件、對話紀錄與長篇文本，也適合希望用熟悉角色聲音陪伴閱讀，但不想每次手動複製文字、打開 WebUI、切模型、送生成請求的一般使用者。

```
選取文字 → 全域快捷鍵 → 語言偵測 → (選配 LLM 前處理) → 分段 → GPT-SoVITS 語音生成 → 播放 + 歌詞同步
```

---

## 為什麼選 MaidWhisper？

| 重點 | 說明 |
| --- | --- |
| 系統級全域觸發 | 在瀏覽器、閱讀器、文件、聊天工具或任何可選取文字的視窗中，直接用快捷鍵啟動。 |
| 彈出式控制面板 | 不需要切回主視窗；角色、語言、語氣、速度、音量與播放狀態都集中在輕量面板中。 |
| 角色切換方便 | 多角色、多語言、多語氣配置集中管理，日常閱讀時可以快速切換不同角色聲音。 |
| 日常使用導向 | 支援擷取後立即朗讀，也能先暫存文字、預覽後再播放，適合長時間閱讀與反覆使用。 |
| 不依賴繁瑣 WebUI 操作 | GPT-SoVITS 仍負責生成，但 MaidWhisper 幫你處理文字擷取、模型選擇、分段、播放與歌詞同步。 |
| 即時播放體驗 | 分段生成與預載播放降低等待感，適合把語音生成變成閱讀流程的一部分。 |
| 對一般人更友善 | 安裝程式可選配 GPT-SoVITS 後端、設定記憶、Tray 控制、狀態提示與 FAQ 讓非開發者也能逐步完成配置。 |

---

## 預覽

### 快速操作

<table>
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/GifDemo/QuickDemo_JP.gif" alt="日文朗讀快速操作 Demo" width="100%">
    <br/><sub>選取文字、按下快捷鍵、使用角色聲音朗讀</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/GifDemo/QuickDemo_AI_Translate.gif" alt="AI 翻譯朗讀快速操作 Demo" width="100%">
    <br/><sub>AI 翻譯成角色語言後朗讀</sub>
  </td>
</tr>
</table>

### 面板預覽

<table>
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/PlaybackPanel_zh_TW.png" alt="浮動播放控制面板" width="100%">
    <br/><sub>浮動播放控制面板</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/LyricsPanel_zh_TW.png" alt="歌詞同步面板" width="100%">
    <br/><sub>歌詞同步與點擊跳轉</sub>
  </td>
</tr>
</table>

### 介面截圖

<table>
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/GeneralPage_zh_TW.png" alt="一般設定頁" width="100%">
    <br/><sub>一般設定</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/GeneralPage2_zh_TW.png" alt="朗讀與後端設定頁" width="100%">
    <br/><sub>朗讀與 GPT-SoVITS 後端</sub>
  </td>
</tr>
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/CharacterPage_zh_TW.png" alt="角色模型設定頁" width="100%">
    <br/><sub>角色、語言與語氣模型設定</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/LLMPage_zh_TW.png" alt="LLM 設定頁" width="100%">
    <br/><sub>AI 角色口吻與翻譯</sub>
  </td>
</tr>
<tr>
  <td align="center" colspan="2">
    <img src="doc/assets/readme/PagesDemo/SystemPage_zh_TW.png" alt="系統設定頁" width="70%">
    <br/><sub>系統整合、快捷鍵與介面語言</sub>
  </td>
</tr>
</table>

### 語音示範

| Demo | 音檔 |
| --- | --- |
| 角色朗讀示範 1 | [DemoVoice_1.wav](doc/assets/readme/VoiceDemo/DemoVoice_1.wav) |
| 角色朗讀示範 2 | [DemoVoice_2.wav](doc/assets/readme/VoiceDemo/DemoVoice_2.wav) |
| 角色朗讀示範 3 | [DemoVoice_3.wav](doc/assets/readme/VoiceDemo/DemoVoice_3.wav) |
| 角色朗讀示範 4 | [DemoVoice_4.wav](doc/assets/readme/VoiceDemo/DemoVoice_4.wav) |
| 角色朗讀示範 5 | [DemoVoice_5.wav](doc/assets/readme/VoiceDemo/DemoVoice_5.wav) |

> 示範音檔僅用於展示 MaidWhisper 的朗讀流程與聲音效果，實際輸出會依你的 GPT-SoVITS 模型、參考音檔、生成速率與播放設定而異。

---

## 主要功能

### 核心朗讀

- **系統級全域快捷鍵**：在任何應用程式中選取文字後觸發，無需切換視窗或開啟 WebUI
- **彈出式浮動控制面板**：以小型面板快速控制角色、語言、語氣、播放速度、音量與播放狀態
- **可點擊歌詞**：分段顯示文字，支援點擊跳轉、手動捲動、回到目前位置
- **閱讀前預覽**：可關閉「擷取後立即朗讀」，先暫存文字，確認後再開始生成與播放
- **日常閱讀流程**：面板記憶、Tray 控制與快捷鍵設計讓它更像系統工具，而不是一次性生成器

### 角色與模型

- 每個角色可設定多語言 GPT-SoVITS 模型、參考音檔與參考文字
- 每個語言配置可獨立調整生成速率與 Temperature
- 自動偵測輸入語言並切換對應配置（可選）
- 只在浮動面板顯示可正常生成的完整角色 / 語言 / 語氣配置

### AI 選配功能

- **AI 角色口吻**：依照角色設定調整文字風格（Conservative / Natural / Expressive / Free）
- **AI 翻譯**：將文字翻譯成角色語言；中文可指定繁體或簡體偏好
- **智慧略過**：相同語言且無需口吻調整時，直接進入分段與語音生成

### 桌面整合

- GPT-SoVITS 閒置自動釋放，朗讀前自動喚醒
- Tray 控制、開機啟動、Always On Top、主視窗與浮動面板分離
- 介面語言切換（i18n）
- 面板位置與播放設定記憶
- API Key 儲存於 Windows Credential Manager，不寫入設定檔

---

## 系統需求

| 項目 | 需求 |
| --- | --- |
| 作業系統 | Windows 10 或更新版本 |
| GPU / VRAM | **建議 NVIDIA GPU**；CPU 理論上可用但通常非常慢，不建議作為日常朗讀環境 |
| GPT-SoVITS 模型 | SoVITS `.pth` · GPT `.ckpt` · 參考音檔 · 對應參考文字 |
| LLM（選配） | AI 口吻 / AI 翻譯需自行提供相容 LLM 供應商的 API Key |

---

## 專案狀態

MaidWhisper 目前正在準備第一個 Public Beta。核心朗讀流程、浮動面板、角色模型管理、LLM 前處理、GPT-SoVITS runtime 整合與 Windows installer 都已進入整合測試階段。

Beta 階段的主要目標：

- 驗證一般使用者是否能完成安裝、設定角色模型並開始朗讀。
- 持續改善 GPT-SoVITS 啟動、釋放、模型切換與錯誤提示。
- 補齊 README、FAQ、Release Checklist 與已知問題說明。
- 收集不同 GPU、模型版本與 GPT-SoVITS 環境下的相容性回報。

目前不追求內建模型或雲端服務，而是優先確保本機工作流穩定、可理解、可維護。

---

## 快速開始

### 你需要先準備

MaidWhisper 本身負責「選取文字、彈出控制面板、切換角色、播放與歌詞同步」。真正產生聲音的是 GPT-SoVITS，所以第一次使用前需要準備：

- MaidWhisper 安裝程式。
- 可執行的 GPT-SoVITS API 環境。
- 至少一組角色模型：SoVITS `.pth`、GPT `.ckpt`、參考音檔、參考文字。

Public Beta 發布後，請從 [GitHub Releases](https://github.com/RyuuMeow/MaidWhisper/releases) 下載最新的 `MaidWhisper-*-Setup.exe`，直接開啟安裝程式即可。

安裝過程中可以勾選安裝 GPT-SoVITS。若勾選此選項，安裝程式會下載並準備 MaidWhisper 可管理的 GPT-SoVITS 後端環境；下載與解壓縮通常需要約 5 到 10 分鐘，實際時間取決於網路速度與磁碟效能。

若電腦沒有 NVIDIA GPU，仍可嘗試安裝與啟動，但請預期 CPU 生成會慢很多。第一次測試時建議先用短句確認模型與環境正常，再朗讀長文。

### 先選你的路線

| 你的情況 | 建議做法 |
| --- | --- |
| 第一次接觸 GPT-SoVITS | 開啟 Release 的 Setup，安裝時勾選安裝 GPT-SoVITS。 |
| 已經有能正常啟動的 GPT-SoVITS | 不用重裝，在 Settings 指定原本的 launcher 與 API URL。 |
| 只想朗讀原文 | 不用設定 LLM，新增角色模型後就能開始使用。 |
| 想翻譯或調整角色口吻 | 先完成基本朗讀，再到 Settings → LLM 啟用 AI 翻譯或 AI 角色口吻。 |

### 第一次設定

1. 安裝並啟動 MaidWhisper。
2. 如果你還沒有 GPT-SoVITS，安裝時勾選安裝 GPT-SoVITS，等待下載與準備完成。
3. 如果你已經有 GPT-SoVITS，請參考 [使用自備／現有 GPT-SoVITS 教學](#使用自備現有-gpt-sovits-教學重點注意事項) 配置啟動腳本與 API URL。
4. 開啟 Settings → Characters，新增角色。
5. 在角色底下新增語言與語氣，選擇 `.pth`、`.ckpt`、參考音檔，並填寫參考文字。
6. 儲存設定後，回到一般使用流程。

### 使用自備／現有 GPT-SoVITS 教學（重點注意事項）

如果你在安裝 MaidWhisper 時**未勾選下載 GPT-SoVITS**，而是使用自己原本電腦中已有的 GPT-SoVITS，請務必留意以下設定與啟動步驟：

> [!IMPORTANT]
> **1. 必須啟動 `api_v2.py`，切勿啟動 `webui.py`！**  
> MaidWhisper 透過 HTTP API 進行語音生成通訊。啟動 `webui.py` 只會開啟瀏覽器 GUI 頁面，**不會**提供 TTS API 服務，導致 MaidWhisper 無法連線。
>
> **2. Port（連接埠）必須與 MaidWhisper 設定一致**  
> `api_v2.py` 預設服務連接埠為 `9880`（即 `http://127.0.0.1:9880`）。若你在啟動腳本中修改了 Port（例如 `-p 9872`），請務必至 MaidWhisper **Settings → General → GPT-SoVITS API URL** 同步修改。

#### 第一步：建立 API 啟動腳本 (`.bat` 或 `.cmd`)

在你的 GPT-SoVITS 資料夾目錄中，建立一個 `.bat` 檔案（例如 `start_api_v2.bat`），內容依你的環境選擇：

**選項 A：官方 Windows 整合包（內建 Python runtime）**
```cmd
@echo off
:: 切換至 GPT-SoVITS 根目錄
cd /d "%~dp0"

:: 使用整合包內的 python.exe 啟動 api_v2.py 服務（預設 Host: 127.0.0.1, Port: 9880）
runtime\python.exe api_v2.py -a 127.0.0.1 -p 9880
pause
```

**選項 B：Conda 或獨立 Python 虛擬環境**
```cmd
@echo off
:: 切換至你的 GPT-SoVITS 專案目錄
cd /d "C:\YourPath\GPT-SoVITS"

:: 啟動虛擬環境並執行 api_v2.py
call conda activate gpt-sovits
python api_v2.py -a 127.0.0.1 -p 9880
pause
```

> [!TIP]
> 雙擊執行該 `.bat` 檔案，若終端機顯示 `INFO: Uvicorn running on http://127.0.0.1:9880` 或 API 啟動成功訊息，即代表 GPT-SoVITS API 服務運行正常。

#### 第二步：在 MaidWhisper 中完成配置

1. 開啟 MaidWhisper ⚙️ **Settings → General** (一般設定)。
2. **GPT-SoVITS API URL**：設定為 `http://127.0.0.1:9880`（須與啟動腳本中的 Port 對應）。
3. **GPT-SoVITS 啟動腳本路徑 (Launch Script Path)**：點擊瀏覽，選取剛才建立的 `start_api_v2.bat`。
4. **自動啟動 GPT-SoVITS (Auto-start)**：（選配）開啟此功能後，當你發出朗讀請求且 API 未運行時，MaidWhisper 會自動呼叫該腳本啟動服務。


### 開始朗讀

1. 在瀏覽器、小說閱讀器、PDF、聊天工具或其他應用程式中選取文字。
2. 按下全域快捷鍵，預設是 `Alt+Shift+M`。
3. MaidWhisper 會彈出浮動控制面板。
4. 選擇要使用的角色、語言與語氣。
5. 按播放，或在啟用「擷取後立即朗讀」時直接開始播放。
6. 需要跳段時，可以點擊歌詞；需要換角色時，直接在浮動面板切換。

日常使用時不需要手動打開 GPT-SoVITS WebUI，也不需要每次複製文字到生成頁面。MaidWhisper 會在需要時啟動 GPT-SoVITS API，並在朗讀流程中處理分段、生成、播放與狀態提示。

### 如果要使用 AI 功能

AI 角色口吻與 AI 翻譯不是必需功能。想使用時再到 Settings → LLM 設定 Provider、模型與 API Key。

- 只想朗讀原文：不用設定 LLM。
- 想把文字翻譯成角色語言：啟用 AI 翻譯。
- 想讓文字更接近角色說話方式：啟用 AI 角色口吻，並在角色設定中填寫口吻描述。

### 安裝 GPT-SoVITS 會做什麼？

安裝程式中的 GPT-SoVITS 選項會協助尚未安裝 GPT-SoVITS 的使用者建立可由 MaidWhisper 管理的本機 API 環境：

- 下載官方 Windows 整合包。
- 解壓縮到你指定的位置。
- 找出整合包內的 Python 與 `api_v2.py`。
- 建立 `MaidWhisper-GPT-SoVITS.cmd`。
- 自動將 launcher 與 API URL 匯入 MaidWhisper。

MaidWhisper 啟動的是 GPT-SoVITS API 服務，不會啟動訓練頁面或完整 WebUI。模型訓練、切片、標註與微調仍請使用 GPT-SoVITS 原本工具鏈。

### 從原始碼建置

```bash
# 依照 doc/MaidWhisper-System-Design.md 建置 Qt Client
# 並以 Python 啟動本地 Server
python server/run_server.py
```

詳見 [開發者文件](#開發者文件)。

---

## AI 口吻與翻譯

LLM 前處理是**選配功能**，不影響 GPT-SoVITS 的基本朗讀流程。

| 功能 | 說明 |
| --- | --- |
| **AI 角色口吻** | 依照角色設定中的口吻描述調整輸出文字 |
| **AI 翻譯** | 將輸入翻譯成目前角色語言；中文可指定繁簡偏好 |
| **智慧略過** | 若偵測語言已符合目標語言且無口吻調整需求，直接跳過 LLM 呼叫 |

API Key 儲存於 **Windows Credential Manager**，不會寫入一般設定 JSON。

---

## 資料與隱私

MaidWhisper 的核心流程以本機為主。角色設定、模型路徑、播放偏好與快取會儲存在本機使用者資料目錄；GPT-SoVITS 語音生成由你指定的本機 API 處理。

只有在啟用 AI 角色口吻或 AI 翻譯時，文字才會送往你設定的 LLM Provider。若不啟用 LLM 功能，MaidWhisper 不需要呼叫外部 LLM 服務即可完成朗讀。

敏感資訊處理原則：

- LLM API Key 儲存於 Windows Credential Manager。
- 一般設定 JSON 不寫入 API Key。
- 使用者自行管理 GPT-SoVITS 模型、參考音檔與生成內容。
- 使用外部 LLM Provider 時，請自行確認該 Provider 的資料保留與隱私政策。

---

## GPT-SoVITS 參考資源

| 資源 | 用途 | 備註 |
| --- | --- | --- |
| [GPT-SoVITS 官方專案](https://github.com/RVC-Boss/GPT-SoVITS) | 安裝、版本與模型格式說明 | 建議先閱讀官方文件 |
| [官方 Windows 整合包](https://huggingface.co/lj1995/GPT-SoVITS-windows-package) | Windows 快速建立環境 | 安裝程式的 GPT-SoVITS 選項使用此來源 |
| [Hugging Face 模型搜尋](https://huggingface.co/models?search=GPT-SoVITS) | 尋找社群模型 | 下載前請自行確認授權與來源 |
| [ModelScope 模型搜尋](https://www.modelscope.cn/search?search=GPT-SoVITS) | 尋找中文社群常用模型 | 下載前請自行確認授權與來源 |
| [GPT-SoVITS Model Collection](https://www.modelscope.cn/models/aihobbyist/GPT-SoVITS_Model_Collection/files) | 社群整理的模型集合 | 請自行確認模型版本、來源與授權 |

> [!WARNING]
> 社群模型可能包含不安全或授權不明的檔案。請只使用可信來源，並自行確認模型、音檔、角色名稱與生成內容的使用權限。

---

## 常見問題

### MaidWhisper 會內建角色模型嗎？

不會。MaidWhisper 是本機朗讀工作流工具，不提供、不託管任何第三方角色模型或聲音素材。你需要自行準備 GPT-SoVITS 可使用的 `.pth`、`.ckpt`、參考音檔與參考文字。

### 一定要安裝 GPT-SoVITS 嗎？

需要。MaidWhisper 目前透過 GPT-SoVITS API 生成語音。你可以在安裝時勾選安裝 GPT-SoVITS 建立環境，也可以指定自己已經安裝好的 GPT-SoVITS launcher 與 API URL。

### MaidWhisper 會取代 GPT-SoVITS WebUI 嗎？

不會。MaidWhisper 專注在日常朗讀、系統級快捷鍵、彈出式控制面板與播放流程；模型訓練、切片、標註、微調等工作仍應回到 GPT-SoVITS 原本的工具鏈處理。

### 可以使用自己原本的 GPT-SoVITS 嗎？

可以。在 Settings 內指定你的 `.bat` / `.cmd` launcher 與 GPT-SoVITS API URL 即可。請特別注意需啟動 `api_v2.py` 服務而非 `webui.py`，且 Port 需與 MaidWhisper 設定對應。詳細啟動腳本配置請參考 [使用自備／現有 GPT-SoVITS 教學](#使用自備現有-gpt-sovits-教學重點注意事項)。

### CPU 可以使用嗎？一定需要 GPU 嗎？

CPU 理論上可用，但 GPT-SoVITS 生成速度通常會非常慢。若要日常閱讀，建議使用可正常執行 GPT-SoVITS 的 NVIDIA GPU 與相容的 CUDA / PyTorch 環境。

### AI 角色口吻與 AI 翻譯一定要開嗎？

不用。它們都是選配的 LLM 前處理功能。關閉時，MaidWhisper 會直接使用原文進行分段與語音生成；開啟時才會呼叫你設定的 LLM Provider。

### API Key 會存在哪裡？

LLM API Key 會儲存在 Windows Credential Manager，不會寫入一般設定 JSON。Provider、模型名稱與非敏感設定才會存入設定檔。

### 為什麼有些角色或語言沒有出現在浮動面板？

浮動面板只顯示有完整語氣配置的角色與語言。完整語氣配置至少需要模型檔案、參考音檔與參考文字，避免選到無法生成的項目。

### 切換角色、語言或語氣時，為什麼有時需要重新生成？

只要切換會改變實際文字內容、模型、語音參數或分段結果，就需要從對應管線階段重新處理。若只是切換到相同內容且可沿用音檔的狀態，MaidWhisper 會盡量保留目前播放位置。

### 解除安裝會刪除設定與模型嗎？

安裝程式通常只移除程式本體。使用者資料、設定、模型與快取可能仍保留在本機使用者資料目錄中，方便重新安裝後沿用。若要完全清除，請手動備份並刪除對應的 MaidWhisper 使用者資料資料夾。

### 生成語音可以公開發布或商用嗎？

MaidWhisper 不替任何模型、角色、音檔或生成結果提供授權。是否能公開發布、商用或二次利用，取決於你使用的模型、素材、角色權利、平台條款與所在地法律。

---

## 開發者文件

| 文件 | 說明 |
| --- | --- |
| [專案導覽](doc/MaidWhisper.md) | 架構總覽、Runtime 流程與入口點索引 |
| [系統設計](doc/MaidWhisper-System-Design.md) | 設計目標、分段合約、文字狀態與重啟策略 |
| [開發計畫](doc/MaidWhisper-Development-Plan.md) | 里程碑與待辦項目 |
| [Runtime 版面](doc/MaidWhisper-Runtime-Layout.md) | 安裝後的目錄結構與路徑解析 |
| [Release Checklist](doc/MaidWhisper-Release-Checklist.md) | 每次發布前的檢查清單 |
| [Release Acceptance Matrix](doc/MaidWhisper-Release-Acceptance.md) | 驗收測試矩陣 |
| [CI/CD 與 Windows Installer](doc/MaidWhisper-CI-CD.md) | 自動化建置與發布流程 |
| [架構分析 2026-06-05](doc/MaidWhisper-Analysis-260605.md) | 管線、耦合度、資料分離與 beta 前風險評估 |
| [Server API 與 GPT-SoVITS Bridge](server/README.md) | Python Server 端點與橋接說明 |
| [Packaging 說明](packaging/README.md) | 安裝包與打包流程 |

---

## AI 語音生成免責聲明

MaidWhisper 是本機語音生成工作流工具，**不提供、不託管、不授權**任何第三方角色模型、聲音素材、文字內容或 LLM 服務。使用者需自行確認：

- 擁有或已取得模型、參考音檔、文字與角色素材的必要權利。
- 遵守所在地法律、模型授權、平台條款與第三方權利。
- 不將生成內容用於冒充、詐騙、騷擾、誤導或其他侵害他人的行為。
- 對自行產生、發布或散布的語音內容負責。

本專案作者與貢獻者不對使用者輸入、第三方模型、第三方服務、生成結果或其後續用途提供保證，也不承擔由此產生的責任。

---

## 支持開發

| 方式 | 地址 |
| --- | --- |
| USDT TRC-20 | `TXmghw1R9QaQSKGWEWP9ydr1xj8G1MqHrL` |
| ETH ERC-20 | `0xe7b06b924cbca4b922585a4ccd665cd2c3d0e02c` |

---

## License

MaidWhisper 使用 [GNU General Public License v3.0](LICENSE) 發布。

<div align="center">

<br/>

<sub>Made with ♥ · Powered by <a href="https://github.com/RVC-Boss/GPT-SoVITS">GPT-SoVITS</a></sub>

</div>
