<div align="center">

<img src="doc/assets/readme/MaidWhisperBanner.png" alt="MaidWhisper Banner" width="100%">

<h1>MaidWhisper</h1>

<p><em>系统级 Select-to-Speak 桌面朗读工具，让你喜欢的角色，用她的声音陪你阅读。</em></p>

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
  <a href="README.zh-TW.md">繁體中文</a> ·
  <strong>简体中文</strong>
</p>

</div>

---

> [!IMPORTANT]
> **MaidWhisper 正在准备第一个 Public Beta。**
> 功能、安装流程与 GPT-SoVITS 集成仍可能在 beta 期间调整。
> 建议先阅读系统需求、GPT-SoVITS 说明与免责声明，再开始测试。

> [!CAUTION]
> **建议使用 NVIDIA GPU。**
> GPT-SoVITS 可以在部分 CPU 环境启动，但语音生成通常会非常慢，日常朗读体验可能接近不可用。
> 若想把 MaidWhisper 当成即时、系统级 Select-to-Speak 工具使用，建议准备可正常运行 GPT-SoVITS 的 NVIDIA 显卡、足够 VRAM，以及兼容的 CUDA / PyTorch 环境。

---

## 目录

- [这是什么？](#这是什么)
- [为什么选择 MaidWhisper？](#为什么选择-maidwhisper)
- [预览](#预览)
- [主要功能](#主要功能)
- [系统需求](#系统需求)
- [项目状态](#项目状态)
- [快速开始](#快速开始)
- [AI 口吻与翻译](#ai-口吻与翻译)
- [数据与隐私](#数据与隐私)
- [GPT-SoVITS 参考资源](#gpt-sovits-参考资源)
- [常见问题](#常见问题)
- [开发者文档](#开发者文档)
- [免责声明](#ai-语音生成免责声明)
- [支持开发](#支持开发)
- [License](#license)

---

## 这是什么？

**MaidWhisper** 是一套 Windows Select-to-Speak 桌面工具，后端基于 [GPT-SoVITS](https://github.com/RVC-Boss/GPT-SoVITS) 进行实时语音生成。

它的目标不是再做一个复杂 WebUI，而是把 GPT-SoVITS 变成日常可以顺手使用的系统级朗读工具：选中任意窗口的文字，按下全局快捷键，弹出式控制面板会立即接手朗读、角色切换、语言切换与歌词同步。

MaidWhisper 适合阅读小说、网页、文档、对话记录与长篇文本，也适合希望用熟悉角色声音陪伴阅读，但不想每次手动复制文字、打开 WebUI、切模型、送生成请求的一般用户。

```
选中文字 → 全局快捷键 → 语言检测 → (选配 LLM 前处理) → 分段 → GPT-SoVITS 语音生成 → 播放 + 歌词同步
```

---

## 为什么选择 MaidWhisper？

| 重点 | 说明 |
| --- | --- |
| 系统级全局触发 | 在浏览器、阅读器、文档、聊天工具或任何可选中文字的窗口中，直接用快捷键启动。 |
| 弹出式控制面板 | 不需要切回主窗口；角色、语言、语气、速度、音量与播放状态都集中在轻量面板中。 |
| 角色切换方便 | 多角色、多语言、多语气配置集中管理，日常阅读时可以快速切换不同角色声音。 |
| 日常使用导向 | 支持捕获后立即朗读，也能先暂存文字、预览后再播放，适合长时间阅读与反复使用。 |
| 不依赖繁琐 WebUI 操作 | GPT-SoVITS 仍负责生成，但 MaidWhisper 帮你处理文字捕获、模型选择、分段、播放与歌词同步。 |
| 实时播放体验 | 分段生成与预载播放降低等待感，适合把语音生成变成阅读流程的一部分。 |
| 对一般人更友善 | 安装程序可选配 GPT-SoVITS 后端、设置记忆、Tray 控制、状态提示与 FAQ 让非开发者也能逐步完成配置。 |

---

## 预览

### 快速操作

<table>
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/GifDemo/QuickDemo_JP.gif" alt="日文朗读快速操作 Demo" width="100%">
    <br/><sub>选中文字、按下快捷键、使用角色声音朗读</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/GifDemo/QuickDemo_AI_Translate.gif" alt="AI 翻译朗读快速操作 Demo" width="100%">
    <br/><sub>AI 翻译成角色语言后朗读</sub>
  </td>
</tr>
</table>

### 面板预览

<table>
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/PlaybackPanel_zh_CN.png" alt="浮动播放控制面板" width="100%">
    <br/><sub>浮动播放控制面板</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/LyricsPanel_zh_CN.png" alt="歌词同步面板" width="100%">
    <br/><sub>歌词同步与点击跳转</sub>
  </td>
</tr>
</table>

### 界面截图

<table>
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/GeneralPage_zh_CN.png" alt="常规设置页" width="100%">
    <br/><sub>常规设置</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/GeneralPage2_zh_CN.png" alt="朗读与后端设置页" width="100%">
    <br/><sub>朗读与 GPT-SoVITS 后端</sub>
  </td>
</tr>
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/CharacterPage_zh_CN.png" alt="角色模型设置页" width="100%">
    <br/><sub>角色、语言与语气模型设置</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/LLMPage_zh_CN.png" alt="LLM 设置页" width="100%">
    <br/><sub>AI 角色口吻与翻译</sub>
  </td>
</tr>
<tr>
  <td align="center" colspan="2">
    <img src="doc/assets/readme/PagesDemo/SystemPage_zh_CN.png" alt="系统设置页" width="70%">
    <br/><sub>系统集成、快捷键与界面语言</sub>
  </td>
</tr>
</table>

### 语音演示

| Demo | 音频 |
| --- | --- |
| 角色朗读演示 1 | [DemoVoice_1.wav](doc/assets/readme/VoiceDemo/DemoVoice_1.wav) |
| 角色朗读演示 2 | [DemoVoice_2.wav](doc/assets/readme/VoiceDemo/DemoVoice_2.wav) |
| 角色朗读演示 3 | [DemoVoice_3.wav](doc/assets/readme/VoiceDemo/DemoVoice_3.wav) |
| 角色朗读演示 4 | [DemoVoice_4.wav](doc/assets/readme/VoiceDemo/DemoVoice_4.wav) |
| 角色朗读演示 5 | [DemoVoice_5.wav](doc/assets/readme/VoiceDemo/DemoVoice_5.wav) |

> 演示音频仅用于展示 MaidWhisper 的朗读流程与声音效果，实际输出会依你的 GPT-SoVITS 模型、参考音频、生成速率与播放设置而异。

---

## 主要功能

### 核心朗读

- **系统级全局快捷键**：在任何应用程序中选中文字后触发，无需切换窗口或开启 WebUI
- **弹出式浮动控制面板**：以小型面板快速控制角色、语言、语气、播放速度、音量与播放状态
- **可点击歌词**：分段显示文字，支持点击跳转、手动滚动、回到当前位置
- **阅读前预览**：可关闭“捕获后立即朗读”，先暂存文字，确认后再开始生成与播放
- **日常阅读流程**：面板记忆、Tray 控制与快捷键设计让它更像系统工具，而不是一次性生成器

### 角色与模型

- 每个角色可设置多语言 GPT-SoVITS 模型、参考音频与参考文字
- 每个语言配置可独立调整生成速率与 Temperature
- 自动检测输入语言并切换对应配置（可选）
- 只在浮动面板显示可正常生成的完整角色 / 语言 / 语气配置

### AI 选配功能

- **AI 角色口吻**：依照角色设置调整文字风格（Conservative / Natural / Expressive / Free）
- **AI 翻译**：将文字翻译成角色语言；中文可指定繁体或简体偏好
- **智能跳过**：相同语言且无需口吻调整时，直接进入分段与语音生成

### 桌面集成

- GPT-SoVITS 闲置自动释放，朗读前自动唤醒
- Tray 控制、开机启动、Always On Top、主窗口与浮动面板分离
- 界面语言切换（i18n）
- 面板位置与播放设置记忆
- API Key 存储于 Windows Credential Manager，不写入配置文件

---

## 系统需求

| 项目 | 需求 |
| --- | --- |
| 操作系统 | Windows 10 或更新版本 |
| GPU / VRAM | **建议 NVIDIA GPU**；CPU 理论上可用但通常非常慢，不建议作为日常朗读环境 |
| GPT-SoVITS 模型 | SoVITS `.pth` · GPT `.ckpt` · 参考音频 · 对应参考文字 |
| LLM（选配） | AI 口吻 / AI 翻译需自行提供兼容 LLM 供应商的 API Key |

---

## 项目状态

MaidWhisper 目前正在准备第一个 Public Beta。核心朗读流程、浮动面板、角色模型管理、LLM 前处理、GPT-SoVITS runtime 集成与 Windows installer 都已进入集成测试阶段。

Beta 阶段的主要目标：

- 验证一般用户是否能完成安装、设置角色模型并开始朗读。
- 持续改善 GPT-SoVITS 启动、释放、模型切换与错误提示。
- 补齐 README、FAQ、Release Checklist 与已知问题说明。
- 收集不同 GPU、模型版本与 GPT-SoVITS 环境下的兼容性反馈。

目前不追求内置模型或云端服务，而是优先确保本机工作流稳定、可理解、可维护。

---

## 快速开始

### 你需要先准备

MaidWhisper 本身负责“选中文字、弹出控制面板、切换角色、播放与歌词同步”。真正产生声音的是 GPT-SoVITS，所以第一次使用前需要准备：

- MaidWhisper 安装程序。
- 可执行的 GPT-SoVITS API 环境。
- 至少一组角色模型：SoVITS `.pth`、GPT `.ckpt`、参考音频、参考文字。

Public Beta 发布后，请从 [GitHub Releases](https://github.com/RyuuMeow/MaidWhisper/releases) 下载最新的 `MaidWhisper-*-Setup.exe`，直接打开安装程序即可。

安装过程中可以勾选安装 GPT-SoVITS。若勾选此选项，安装程序会下载并准备 MaidWhisper 可管理的 GPT-SoVITS 后端环境；下载与解压缩通常需要约 5 到 10 分钟，实际时间取决于网络速度与磁盘性能。

若电脑没有 NVIDIA GPU，仍可尝试安装与启动，但请预期 CPU 生成会慢很多。第一次测试时建议先用短句确认模型与环境正常，再朗读长文。

### 先选你的路线

| 你的情况 | 建议做法 |
| --- | --- |
| 第一次接触 GPT-SoVITS | 打开 Release 的 Setup，安装时勾选安装 GPT-SoVITS。 |
| 已经有能正常启动的 GPT-SoVITS | 不用重装，在 Settings 指定原本的 launcher 与 API URL。 |
| 只想朗读原文 | 不用设置 LLM，新增角色模型后就能开始使用。 |
| 想翻译或调整角色口吻 | 先完成基本朗读，再到 Settings → LLM 启用 AI 翻译或 AI 角色口吻。 |

### 第一次设置

1. 安装并启动 MaidWhisper。
2. 如果你还没有 GPT-SoVITS，安装时勾选安装 GPT-SoVITS，等待下载与准备完成。
3. 如果你已经有 GPT-SoVITS，请参考 [使用自备／现有 GPT-SoVITS 教程](#使用自备现有-gpt-sovits-教程重点注意事項) 配置启动脚本与 API URL。
4. 打开 Settings → Characters，新增角色。
5. 在角色底下新增语言与语气，选择 `.pth`、`.ckpt`、参考音频，并填写参考文字。
6. 保存设置后，回到一般使用流程。

### 使用自备／现有 GPT-SoVITS 教程（重点注意事項）

如果你在安装 MaidWhisper 时**未勾选下载 GPT-SoVITS**，而是使用自己原本电脑中已有的 GPT-SoVITS，请务必留意以下设置与启动步骤：

> [!IMPORTANT]
> **1. 必须启动 `api_v2.py`，切勿启动 `webui.py`！**  
> MaidWhisper 通过 HTTP API 进行语音生成通讯。启动 `webui.py` 只会打开浏览器 GUI 页面，**不会**提供 TTS API 服务，导致 MaidWhisper 无法连线。
>
> **2. Port（端口）必须与 MaidWhisper 设置一致**  
> `api_v2.py` 默认服务端口为 `9880`（即 `http://127.0.0.1:9880`）。若你在启动脚本中修改了 Port（例如 `-p 9872`），请务必至 MaidWhisper **Settings → General → GPT-SoVITS API URL** 同步修改。

#### 第一步：创建 API 启动脚本 (`.bat` 或 `.cmd`)

在你的 GPT-SoVITS 文件夹目录中，创建一个 `.bat` 文件（例如 `start_api_v2.bat`），内容依你的环境选择：

**选项 A：官方 Windows 整合包（内置 Python runtime）**
```cmd
@echo off
:: 切换至 GPT-SoVITS 根目录
cd /d "%~dp0"

:: 使用整合包内的 python.exe 启动 api_v2.py 服务（默认 Host: 127.0.0.1, Port: 9880）
runtime\python.exe api_v2.py -a 127.0.0.1 -p 9880
pause
```

**选项 B：Conda 或独立 Python 虚拟环境**
```cmd
@echo off
:: 切换至你的 GPT-SoVITS 项目目录
cd /d "C:\YourPath\GPT-SoVITS"

:: 激活虚拟环境并执行 api_v2.py
call conda activate gpt-sovits
python api_v2.py -a 127.0.0.1 -p 9880
pause
```

> [!TIP]
> 双击执行该 `.bat` 文件，若终端显示 `INFO: Uvicorn running on http://127.0.0.1:9880` 或 API 启动成功信息，即代表 GPT-SoVITS API 服务运行正常。

#### 第二步：在 MaidWhisper 中完成配置

1. 打开 MaidWhisper ⚙️ **Settings → General** (常规设置)。
2. **GPT-SoVITS API URL**：设置为 `http://127.0.0.1:9880`（须与启动脚本中的 Port 对应）。
3. **GPT-SoVITS 启动脚本路径 (Launch Script Path)**：点击浏览，选取刚才创建的 `start_api_v2.bat`。
4. **自动启动 GPT-SoVITS (Auto-start)**：（选配）开启此功能后，当你发起朗读请求且 API 未运行时，MaidWhisper 会自动调用该脚本启动服务。

### 开始朗读

1. 在浏览器、小说阅读器、PDF、聊天工具或其他应用程序中选中文字。
2. 按下全局快捷键，默认是 `Alt+Shift+M`。
3. MaidWhisper 会弹出浮动控制面板。
4. 选择要使用的角色、语言与语气。
5. 按播放，或在启用“捕获后立即朗读”时直接开始播放。
6. 需要跳段时，可以点击歌词；需要换角色时，直接在浮动面板切换。

日常使用时不需要手动打开 GPT-SoVITS WebUI，也不需要每次复制文字到生成页面。MaidWhisper 会在需要时启动 GPT-SoVITS API，并在朗读流程中处理分段、生成、播放与状态提示。

### 如果要使用 AI 功能

AI 角色口吻与 AI 翻译不是必需功能。想使用时再到 Settings → LLM 设置 Provider、模型与 API Key。

- 只想朗读原文：不用设置 LLM。
- 想把文字翻译成角色语言：启用 AI 翻译。
- 想让文字更接近角色说话方式：启用 AI 角色口吻，并在角色设置中填写口吻描述。

### 安装 GPT-SoVITS 会做什么？

安装程序中的 GPT-SoVITS 选项会协助尚未安装 GPT-SoVITS 的用户建立可由 MaidWhisper 管理的本机 API 环境：

- 下载官方 Windows 整合包。
- 解压缩到你指定的位置。
- 找出整合包内的 Python 与 `api_v2.py`。
- 创建 `MaidWhisper-GPT-SoVITS.cmd`。
- 自动将 launcher 与 API URL 导入 MaidWhisper。

MaidWhisper 启动的是 GPT-SoVITS API 服务，不会启动训练页面或完整 WebUI。模型训练、切片、标注与微调仍请使用 GPT-SoVITS 原本工具链。

### 从源代码构建

```bash
# 依照 doc/MaidWhisper-System-Design.md 构建 Qt Client
# 并以 Python 启动本地 Server
python server/run_server.py
```

详见 [开发者文档](#开发者文档)。

---

## AI 口吻与翻译

LLM 前处理是**选配功能**，不影响 GPT-SoVITS 的基本朗读流程。

| 功能 | 说明 |
| --- | --- |
| **AI 角色口吻** | 依照角色设置中的口吻描述调整输出文字 |
| **AI 翻译** | 将输入翻译成当前角色语言；中文可指定繁简偏好 |
| **智能跳过** | 若检测语言已符合目标语言且无口吻调整需求，直接跳过 LLM 调用 |

API Key 存储于 **Windows Credential Manager**，不会写入一般设置 JSON。

---

## 数据与隐私

MaidWhisper 的核心流程以本机为主。角色设置、模型路径、播放偏好与缓存会存储在本机用户数据目录；GPT-SoVITS 语音生成由你指定的本机 API 处理。

只有在启用 AI 角色口吻或 AI 翻译时，文字才会送往你设置的 LLM Provider。若不启用 LLM 功能，MaidWhisper 不需要调用外部 LLM 服务即可完成朗读。

敏感信息处理原则：

- LLM API Key 存储于 Windows Credential Manager。
- 一般设置 JSON 不写入 API Key。
- 用户自行管理 GPT-SoVITS 模型、参考音频与生成内容。
- 使用外部 LLM Provider 时，请自行确认该 Provider 的数据保留与隐私政策。

---

## GPT-SoVITS 参考资源

| 资源 | 用途 | 备注 |
| --- | --- | --- |
| [GPT-SoVITS 官方项目](https://github.com/RVC-Boss/GPT-SoVITS) | 安装、版本与模型格式说明 | 建议先阅读官方文档 |
| [官方 Windows 整合包](https://huggingface.co/lj1995/GPT-SoVITS-windows-package) | Windows 快速建立环境 | 安装程序的 GPT-SoVITS 选项使用此来源 |
| [Hugging Face 模型搜索](https://huggingface.co/models?search=GPT-SoVITS) | 寻找社区模型 | 下载前请自行确认授权与来源 |
| [ModelScope 模型搜索](https://www.modelscope.cn/search?search=GPT-SoVITS) | 寻找中文社区常用模型 | 下载前请自行确认授权与来源 |
| [GPT-SoVITS Model Collection](https://www.modelscope.cn/models/aihobbyist/GPT-SoVITS_Model_Collection/files) | 社区整理的模型集合 | 请自行确认模型版本、来源与授权 |

> [!WARNING]
> 社区模型可能包含不安全或授权不明的文件。请只使用可信来源，并自行确认模型、音频、角色名称与生成内容的使用权限。

---

## 常见问题

### MaidWhisper 会内置角色模型吗？

不会。MaidWhisper 是本机朗读工作流工具，不提供、不托管任何第三方角色模型或声音素材。你需要自行准备 GPT-SoVITS 可使用的 `.pth`、`.ckpt`、参考音频与参考文字。

### 一定要安装 GPT-SoVITS 吗？

需要。MaidWhisper 目前通过 GPT-SoVITS API 生成语音。你可以在安装时勾选安装 GPT-SoVITS 建立环境，也可以指定自己已经安装好的 GPT-SoVITS launcher 与 API URL。

### MaidWhisper 会取代 GPT-SoVITS WebUI 吗？

不会。MaidWhisper 专注于日常朗读、系统级快捷键、弹出式控制面板与播放流程；模型训练、切片、标注、微调等工作仍应回到 GPT-SoVITS 原本的工具链处理。

### 可以使用自己原本的 GPT-SoVITS 吗？

可以。在 Settings 内指定你的 `.bat` / `.cmd` launcher 与 GPT-SoVITS API URL 即可。请特别注意需启动 `api_v2.py` 服务而非 `webui.py`，且 Port 需与 MaidWhisper 设置对应。详细启动脚本配置请参考 [使用自备／现有 GPT-SoVITS 教程](#使用自备现有-gpt-sovits-教程重點注意事項)。

### CPU 可以使用吗？一定需要 GPU 吗？

CPU 理论上可用，但 GPT-SoVITS 生成速度通常会非常慢。若要日常阅读，建议使用可正常执行 GPT-SoVITS 的 NVIDIA GPU 与兼容的 CUDA / PyTorch 环境。

### AI 角色口吻与 AI 翻译一定要开吗？

不用。它们都是选配的 LLM 前处理功能。关闭时，MaidWhisper 会直接使用原文进行分段与语音生成；开启时才會调用你设置的 LLM Provider。

### API Key 会存在哪里？

LLM API Key 会存储在 Windows Credential Manager，不会写入一般设置 JSON。Provider、模型名称与非敏感设置才会存入配置文件。

### 为什么有些角色或语言没有出现在浮动面板？

浮动面板只显示有完整语气配置的角色与语言。完整语气配置至少需要模型文件、参考音频与参考文字，避免选到无法生成的项目。

### 切换角色、语言或语气时，为什么有时需要重新生成？

只要切换会改变实际文字内容、模型、语音参数或分段结果，就需要从对应管道阶段重新处理。若只是切换到相同内容且可沿用音频的状态，MaidWhisper 会尽量保留当前播放位置。

### 卸载会删除设置与模型吗？

安装程序通常只移除程序本体。用户数据、设置、模型与缓存可能仍保留在本机用户数据目录中，方便重新安装后沿用。若要完全清除，请手动备份并删除对应的 MaidWhisper 用户数据文件夹。

### 生成语音可以公开发布或商用吗？

MaidWhisper 不替任何模型、角色、音频或生成结果提供授权。是否能公开发布、商用或二次利用，取决于你使用的模型、素材、角色权利、平台条款与所在地法律。

---

## 开发者文档

| 文档 | 说明 |
| --- | --- |
| [项目导览](doc/MaidWhisper.md) | 架构总览、Runtime 流程与入口点索引 |
| [系统设计](doc/MaidWhisper-System-Design.md) | 设计目标、分段合约、文字状态与重启策略 |
| [开发计划](doc/MaidWhisper-Development-Plan.md) | 里程碑与待办项目 |
| [Runtime 版面](doc/MaidWhisper-Runtime-Layout.md) | 安装后的目录结构与路径解析 |
| [Release Checklist](doc/MaidWhisper-Release-Checklist.md) | 每次发布前的检查清单 |
| [Release Acceptance Matrix](doc/MaidWhisper-Release-Acceptance.md) | 验收测试矩阵 |
| [CI/CD 与 Windows Installer](doc/MaidWhisper-CI-CD.md) | 自动化构建与发布流程 |
| [架构分析 2026-06-05](doc/MaidWhisper-Analysis-260605.md) | 管道、耦合度、数据分离与 beta 前风险评估 |
| [Server API 与 GPT-SoVITS Bridge](server/README.md) | Python Server 端点与桥接说明 |
| [Packaging 说明](packaging/README.md) | 安装包与打包流程 |

---

## AI 语音生成免责声明

MaidWhisper 是本机语音生成工作流工具，**不提供、不托管、不授权**任何第三方角色模型、声音素材、文字内容或 LLM 服务。用户需自行确认：

- 拥有或已取得模型、参考音频、文字与角色素材的必要权利。
- 遵守所在地法律、模型授权、平台条款与第三方权利。
- 不将生成内容用于冒充、诈骗、骚扰、误导或其他侵害他人的行为。
- 对自行产生、发布或散布的语音内容负责。

本项目作者与贡献者不对用户输入、第三方模型、第三方服务、生成结果或其后续用途提供保证，也不承担由此产生的责任。

---

## 支持开发

| 方式 | 地址 |
| --- | --- |
| USDT TRC-20 | `TXmghw1R9QaQSKGWEWP9ydr1xj8G1MqHrL` |
| ETH ERC-20 | `0xe7b06b924cbca4b922585a4ccd665cd2c3d0e02c` |

---

## License

MaidWhisper 使用 [GNU General Public License v3.0](LICENSE) 发布。

<div align="center">

<br/>

<sub>Made with ♥ · Powered by <a href="https://github.com/RVC-Boss/GPT-SoVITS">GPT-SoVITS</a></sub>

</div>
