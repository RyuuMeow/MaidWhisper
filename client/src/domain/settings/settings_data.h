#pragma once

#include <QMap>
#include <QString>
#include <QStringList>

#include <vector>

namespace MaidWhisper::Domain
{
struct VoicePreset
{
    QString ToneName;
    QString AudioPath;
    QString SubtitleText;
};

struct LanguageModelSettings
{
    QString PthModelPath;
    QString CkptModelPath;
    double  SynthesisRate = 1.0;
    double  VoiceRate     = 1.0;
    double  Temperature   = 1.0;
};

struct CharacterProfile
{
    QString                                CharacterName;
    QString                                Personality;
    QMap<QString, LanguageModelSettings>   ModelsByLanguage;
    QMap<QString, std::vector<VoicePreset>> VoicesByLanguage;
};

struct GeneralSettings
{
    QString Hotkey;
    QString BackendApiUrl;
    QString TtsBackendMode                = QStringLiteral("http");
    bool    bAutoStartBackendServer       = true;
    bool    bAutoStartGptSovits           = false;
    QString GptSovitsApiUrl;
    QString GptSovitsLaunchScriptPath;
    int     LyricsFontSize                = 20;
    bool    bAutoShowLyricsOnReading      = true;
    QString InterfaceLanguage;
    QString LastSelectedCharacterId;
    QString BackgroundTriggerLanguageStrategy = QStringLiteral("language-config-first");
    QString PanelTriggerLanguageStrategy      = QStringLiteral("none");
};

struct SystemSettings
{
    bool bStartWithWindows      = false;
    bool bMinimizeToTrayOnClose = true;
    bool bAlwaysOnTop           = true;
};

struct ReadingSettings
{
    int  MaxTtsRetryCount         = 2;
    int  InitialPreloadCount      = 1;
    int  MidReadPrefetchCount     = 3;
    bool bAutoSkipFailedSegments  = true;
};

struct InputBehaviorSettings
{
    bool bAutoStartReadingAfterHotkeyCapture = true;
};

struct GptSovitsLifecycleSettings
{
    bool bReleaseWhenIdle   = false;
    int  IdleTimeoutMinutes = 10;
};

struct DataSettings
{
    bool bClearCacheWhenFloatingPanelCloses = false;
};

struct UpdateSettings
{
    bool        bDoNotPromptForUpdates = false;
    QStringList SkippedReleaseVersions;
};

struct PanelStateSettings
{
    QString CharacterId;
    QString LanguageCode;
    QString ToneId;
    QString SplitMode    = QStringLiteral("mixed_pause");
    double  PlaybackRate = 1.0;
    double  Volume       = 1.0;
    bool    bMuted       = false;
};

struct AiOptimizeSettings
{
    bool    bEnabled                = false;
    bool    bPersonaEnabled         = false;
    int     PersonaCreativityLevel  = 1;
    bool    bTranslationEnabled     = false;
    QString ChinesePreference       = QStringLiteral("traditional");
    QString Provider                = QStringLiteral("openai-compatible");
    QString EndpointUrl;
    QString ModelName;
    QString ApiKey;
    QString SystemPromptId          = QStringLiteral("reading_text_optimize");
    int     TimeoutMs               = 8000;
};

struct SettingsData
{
    GeneralSettings              General;
    SystemSettings               System;
    ReadingSettings              Reading;
    InputBehaviorSettings        InputBehavior;
    GptSovitsLifecycleSettings   GptSovitsLifecycle;
    DataSettings                 Data;
    UpdateSettings               Update;
    PanelStateSettings           PanelState;
    AiOptimizeSettings           AiOptimize;
    std::vector<CharacterProfile> Characters;
};
}
