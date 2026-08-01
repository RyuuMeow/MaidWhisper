<div align="center">

<img src="doc/assets/readme/MaidWhisperBanner.png" alt="MaidWhisper Banner" width="100%">

<h1>MaidWhisper</h1>

<p><em>系统级 Select-to-Speak 桌面朗读工具，让你喜欢的角色，用她的声音陪你阅读。</em></p>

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
  <a href="README.md">English</a> ·
  <a href="README.zh-TW.md">繁體中文</a> ·
  <strong>简体中文</strong>
</p>

</div>

---

> [!IMPORTANT]
> **MaidWhisper 正在准备第一个 Public Beta。**
> 功能、安装流程和 GPT-SoVITS 集成仍可能在 beta 阶段调整。

> [!CAUTION]
> **强烈建议使用 NVIDIA GPU。**
> GPT-SoVITS 在部分 CPU 环境中可能可以启动，但语音生成通常会非常慢，不适合作为日常朗读体验。
> 如果想把 MaidWhisper 当成即时、系统级 Select-to-Speak 工具使用，建议准备可正常运行 GPT-SoVITS 的 NVIDIA 显卡、足够 VRAM，以及兼容的 CUDA / PyTorch 环境。

---

## 这是什么？

MaidWhisper 是一套 Windows Select-to-Speak 桌面工具，用于通过角色化 GPT-SoVITS 声音朗读选中的文字。

它的目标不是再做一个复杂 WebUI，而是把 GPT-SoVITS 变成日常可以顺手使用的系统级朗读工具：选中任意窗口的文字，按下全局快捷键，弹出式控制面板会接手角色切换、语言切换、语气选择、播放和歌词同步。

```text
选中文字 -> 全局快捷键 -> 语言检测 -> 可选 LLM 前处理 -> 分段 -> GPT-SoVITS 语音生成 -> 播放 + 歌词同步
```

## 为什么使用 MaidWhisper？

| 重点 | 说明 |
| --- | --- |
| 系统级全局触发 | 在浏览器、阅读器、文档、聊天工具或任何可选中文字的窗口中直接使用快捷键。 |
| 弹出式控制面板 | 不需要切回主窗口即可控制角色、语言、语气、速度、音量和播放状态。 |
| 角色切换方便 | 集中管理多角色、多语言、多语气配置、参考音频和模型文件。 |
| 适合日常使用 | 适合长时间阅读和反复使用，而不是一次性手动生成。 |
| 不依赖繁琐 WebUI 操作 | GPT-SoVITS 负责生成，MaidWhisper 负责文字捕获、模型选择、分段、播放和歌词同步。 |
| 可选 AI 前处理 | 可将文字翻译成角色语言，也可根据角色设定调整说话风格。 |

## 预览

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
<tr>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/CharacterPage_zh_CN.png" alt="角色模型设置" width="100%">
    <br/><sub>角色模型设置</sub>
  </td>
  <td align="center" width="50%">
    <img src="doc/assets/readme/PagesDemo/LLMPage_zh_CN.png" alt="LLM 设置" width="100%">
    <br/><sub>AI 角色口吻与翻译</sub>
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

## 系统需求

| 项目 | 需求 |
| --- | --- |
| 操作系统 | Windows 10 或更新版本 |
| GPU / VRAM | 建议 NVIDIA GPU；CPU 理论上可用但通常非常慢 |
| GPT-SoVITS 模型 | SoVITS `.pth`、GPT `.ckpt`、参考音频、对应参考文字 |
| LLM Provider | 可选；仅 AI 角色口吻或 AI 翻译需要 |

## 快速开始

1. 从 [GitHub Releases](https://github.com/RyuuMeow/MaidWhisper/releases) 下载最新的 `MaidWhisper-*-Setup.exe`。
2. 打开安装程序。
3. 如果还没有 GPT-SoVITS，安装时勾选安装 GPT-SoVITS，等待下载与解压完成。
4. 如果你已经有 GPT-SoVITS，请参考 [使用自备/现有 GPT-SoVITS 教程](#使用自备现有-gpt-sovits-教程重点注意事项) 配置启动脚本与 API URL。
5. 打开 MaidWhisper，进入 Settings -> Characters。
6. 新增角色，然后新增语言和语气配置。
7. 选择 `.pth`、`.ckpt`、参考音频，并填写参考文字。
8. 在其他应用程序中选中文字，按下默认快捷键 `Alt+Shift+M`。
9. 在浮动面板中选择角色、语言和语气，然后按播放。

### 使用自备/现有 GPT-SoVITS 教程（重点注意事项）

如果你在安装 MaidWhisper 时**未勾选下载 GPT-SoVITS**，而是打算使用自己原本电脑中已有的 GPT-SoVITS，请务必注意以下设置与启动步骤：

> [!IMPORTANT]
> **1. 必须启动 `api_v2.py`，切勿启动 `webui.py`！**  
> MaidWhisper 通过 HTTP API 进行语音生成通讯。启动 `webui.py` 只会打开浏览器 GUI 界面，**不会**提供 TTS API 服务，导致 MaidWhisper 无法连线。
>
> **2. Port（端口）必须与 MaidWhisper 设置一致**  
> `api_v2.py` 默认服务端口为 `9880`（即 `http://127.0.0.1:9880`）。如果你在启动脚本中修改了端口（例如 `-p 9872`），请务必到 MaidWhisper **Settings → General → GPT-SoVITS API URL** 中同步修改。

#### 第一步：创建 API 启动脚本 (`.bat` 或 `.cmd`)

在你的 GPT-SoVITS 文件夹目录中，创建一个 `.bat` 文件（例如 `start_api_v2.bat`），内容根据你的环境选择：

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

:: 激活虚拟环境并运行 api_v2.py
call conda activate gpt-sovits
python api_v2.py -a 127.0.0.1 -p 9880
pause
```

> [!TIP]
> 双击运行该 `.bat` 文件，如果终端显示 `INFO: Uvicorn running on http://127.0.0.1:9880` 或 API 启动成功信息，即表示 GPT-SoVITS API 服务运行正常。

#### 第二步：在 MaidWhisper 中完成配置

1. 打开 MaidWhisper ⚙️ **Settings → General**（普通设置）。
2. **GPT-SoVITS API URL**：设置为 `http://127.0.0.1:9880`（须与启动脚本中的 Port 对应）。
3. **GPT-SoVITS 启动脚本路径 (Launch Script Path)**：点击浏览，选择刚才创建的 `start_api_v2.bat`。
4. **自动启动 GPT-SoVITS (Auto-start)**：（可选）开启此功能后，当你发起朗读请求且 API 未运行时，MaidWhisper 会自动调用该脚本启动服务。

MaidWhisper 会在需要时启动 GPT-SoVITS API 服务，不会启动训练页面或完整 GPT-SoVITS WebUI。

如果电脑没有 NVIDIA GPU，仍可尝试安装与启动，但请预期 CPU 生成会慢很多。第一次测试建议先用短句确认模型与环境正常，再朗读长文。


## AI 角色口吻与翻译

LLM 前处理是可选功能。

| 功能 | 说明 |
| --- | --- |
| AI 角色口吻 | 根据角色设置中的口吻描述调整输出文字 |
| AI 翻译 | 将输入文字翻译成当前角色语言 |
| 智能跳过 | 如果检测语言已经符合目标语言且不需要口吻调整，会跳过 LLM 调用 |

API Key 会存储在 Windows Credential Manager，不会写入普通设置 JSON。

## 数据与隐私

MaidWhisper 的核心流程以本机为主。角色设置、模型路径、播放偏好和生成音频缓存会保存在本机用户数据目录。

只有启用 AI 角色口吻或 AI 翻译时，文字才会发送到你设置的 LLM Provider。关闭这些功能时，MaidWhisper 可通过本机 GPT-SoVITS 流程完成朗读。

## GPT-SoVITS 参考资源

| 资源 | 用途 |
| --- | --- |
| [GPT-SoVITS 官方项目](https://github.com/RVC-Boss/GPT-SoVITS) | 安装、版本和模型格式说明 |
| [官方 Windows 整合包](https://huggingface.co/lj1995/GPT-SoVITS-windows-package) | Windows 快速建立环境 |
| [Hugging Face 模型搜索](https://huggingface.co/models?search=GPT-SoVITS) | 查找社区模型 |
| [ModelScope 模型搜索](https://www.modelscope.cn/search?search=GPT-SoVITS) | 查找中文社区常用模型 |
| [GPT-SoVITS Model Collection](https://www.modelscope.cn/models/aihobbyist/GPT-SoVITS_Model_Collection/files) | 社区模型集合 |

> [!WARNING]
> 社区模型可能包含不安全或授权不明的文件。请只使用可信来源，并自行确认模型、音频、角色名称和生成内容的使用权限。

## 常见问题

### MaidWhisper 会内置角色模型吗？

不会。MaidWhisper 不提供、不托管第三方角色模型、声音素材或参考音频。你需要自行准备 GPT-SoVITS 可用的模型资源。

### 可以使用自己原本的 GPT-SoVITS 吗？

可以。在 Settings 中指定你的 `.bat` / `.cmd` launcher 和 GPT-SoVITS API URL 即可。请特别注意需启动 `api_v2.py` 服务而非 `webui.py`，且 Port 需与 MaidWhisper 设置对应。详细启动脚本配置请参考 [使用自备/现有 GPT-SoVITS 教程](#使用自备现有-gpt-sovits-教程重点注意事项)。

### 一定需要 GPU 吗？

CPU 理论上可用，但通常太慢，不适合日常阅读。建议使用 NVIDIA GPU。

### MaidWhisper 会取代 GPT-SoVITS WebUI 吗？

不会。MaidWhisper 专注于日常朗读、全局快捷键、弹出式面板和播放流程；训练、切片、标注、微调仍应使用 GPT-SoVITS 原本工具链。

### API Key 会存在哪里？

LLM API Key 会存储在 Windows Credential Manager。普通设置 JSON 只保存非敏感的 Provider 和模型设置。

## 开发者文档

| 文档 | 说明 |
| --- | --- |
| [项目导览](doc/MaidWhisper.md) | 架构总览与入口点 |
| [系统设计](doc/MaidWhisper-System-Design.md) | 管线合约与重新处理策略 |
| [开发计划](doc/MaidWhisper-Development-Plan.md) | 剩余里程碑任务 |
| [Release Checklist](doc/MaidWhisper-Release-Checklist.md) | 发布前检查清单 |
| [Release Acceptance Matrix](doc/MaidWhisper-Release-Acceptance.md) | 手动验收测试矩阵 |
| [CI/CD 与 Windows Installer](doc/MaidWhisper-CI-CD.md) | 自动化建置与发布流程 |
| [架构分析 2026-06-05](doc/MaidWhisper-Analysis-260605.md) | 耦合度、数据分离与 beta 风险评估 |

## AI 语音生成免责声明

MaidWhisper 是本机语音生成工作流工具，不提供、不托管、不授权任何第三方角色模型、声音素材、文字内容或 LLM 服务。

使用者需自行确认拥有模型、参考音频、文字、角色名称和生成结果的使用权。请勿将生成音频用于冒充、诈骗、骚扰、误导或其他有害行为。

## 支持开发

| 方式 | 地址 |
| --- | --- |
| USDT TRC-20 | `TXmghw1R9QaQSKGWEWP9ydr1xj8G1MqHrL` |
| ETH ERC-20 | `0xe7b06b924cbca4b922585a4ccd665cd2c3d0e02c` |

## 许可证

MaidWhisper 使用 [GNU General Public License v3.0](LICENSE) 发布。
