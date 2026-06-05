#include "services/settings/settings_repository.h"

#include "core/config/runtime_paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <cstddef>

namespace MaidWhisper::Services
{
namespace
{
constexpr char DefaultSettingsResourcePath[] = ":/settings/default_settings.json";
constexpr int  GptSovitsProvisionSchemaVersion = 1;

QString ReadString(const QJsonObject& Object, const QString& Key, const QString& Fallback)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isString() ? Value.toString() : Fallback;
}

int ReadInt(const QJsonObject& Object, const QString& Key, int Fallback)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isDouble() ? Value.toInt(Fallback) : Fallback;
}

double ReadDouble(const QJsonObject& Object, const QString& Key, double Fallback)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isDouble() ? Value.toDouble(Fallback) : Fallback;
}

bool ReadBool(const QJsonObject& Object, const QString& Key, bool bFallback)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isBool() ? Value.toBool() : bFallback;
}

QJsonObject SerializeGeneralSettings(const Domain::GeneralSettings& General)
{
    QJsonObject Object;
    Object.insert(QStringLiteral("hotkey"), General.Hotkey);
    Object.insert(QStringLiteral("backendApiUrl"), General.BackendApiUrl);
    Object.insert(QStringLiteral("ttsBackendMode"), General.TtsBackendMode);
    Object.insert(QStringLiteral("autoStartBackendServer"), General.bAutoStartBackendServer);
    Object.insert(QStringLiteral("autoStartGptSovits"), General.bAutoStartGptSovits);
    Object.insert(QStringLiteral("gptSovitsApiUrl"), General.GptSovitsApiUrl);
    Object.insert(QStringLiteral("gptSovitsLaunchScriptPath"), General.GptSovitsLaunchScriptPath);
    Object.insert(QStringLiteral("lyricsFontSize"), General.LyricsFontSize);
    Object.insert(QStringLiteral("autoShowLyricsOnReading"), General.bAutoShowLyricsOnReading);
    Object.insert(QStringLiteral("interfaceLanguage"), General.InterfaceLanguage);
    Object.insert(QStringLiteral("lastSelectedCharacterId"), General.LastSelectedCharacterId);
    Object.insert(QStringLiteral("backgroundTriggerLanguageStrategy"), General.BackgroundTriggerLanguageStrategy);
    Object.insert(QStringLiteral("panelTriggerLanguageStrategy"), General.PanelTriggerLanguageStrategy);
    return Object;
}

Domain::GeneralSettings DeserializeGeneralSettings(const QJsonObject& Object, const Domain::GeneralSettings& DefaultGeneral)
{
    Domain::GeneralSettings General;
    General.Hotkey                        = ReadString(Object, QStringLiteral("hotkey"), DefaultGeneral.Hotkey);
    General.BackendApiUrl                 = ReadString(Object, QStringLiteral("backendApiUrl"), DefaultGeneral.BackendApiUrl);
    General.TtsBackendMode                = ReadString(Object, QStringLiteral("ttsBackendMode"), DefaultGeneral.TtsBackendMode);
    General.bAutoStartBackendServer       = ReadBool(Object, QStringLiteral("autoStartBackendServer"), DefaultGeneral.bAutoStartBackendServer);
    General.bAutoStartGptSovits           = ReadBool(Object, QStringLiteral("autoStartGptSovits"), DefaultGeneral.bAutoStartGptSovits);
    General.GptSovitsApiUrl               = ReadString(Object, QStringLiteral("gptSovitsApiUrl"), DefaultGeneral.GptSovitsApiUrl);
    General.GptSovitsLaunchScriptPath     = ReadString(Object, QStringLiteral("gptSovitsLaunchScriptPath"), DefaultGeneral.GptSovitsLaunchScriptPath);
    General.LyricsFontSize                = ReadInt(Object, QStringLiteral("lyricsFontSize"), DefaultGeneral.LyricsFontSize);
    General.bAutoShowLyricsOnReading      = ReadBool(Object, QStringLiteral("autoShowLyricsOnReading"), DefaultGeneral.bAutoShowLyricsOnReading);
    General.InterfaceLanguage             = ReadString(Object, QStringLiteral("interfaceLanguage"), DefaultGeneral.InterfaceLanguage);
    General.LastSelectedCharacterId       = ReadString(Object, QStringLiteral("lastSelectedCharacterId"), DefaultGeneral.LastSelectedCharacterId);
    General.BackgroundTriggerLanguageStrategy = ReadString(
        Object,
        QStringLiteral("backgroundTriggerLanguageStrategy"),
        DefaultGeneral.BackgroundTriggerLanguageStrategy);
    General.PanelTriggerLanguageStrategy = ReadString(
        Object,
        QStringLiteral("panelTriggerLanguageStrategy"),
        DefaultGeneral.PanelTriggerLanguageStrategy);
    return General;
}

QJsonObject SerializeSystemSettings(const Domain::SystemSettings& System)
{
    QJsonObject Object;
    Object.insert(QStringLiteral("startWithWindows"), System.bStartWithWindows);
    Object.insert(QStringLiteral("minimizeToTrayOnClose"), System.bMinimizeToTrayOnClose);
    Object.insert(QStringLiteral("alwaysOnTop"), System.bAlwaysOnTop);
    return Object;
}

Domain::SystemSettings DeserializeSystemSettings(const QJsonObject& Object, const Domain::SystemSettings& DefaultSystem)
{
    Domain::SystemSettings System;
    System.bStartWithWindows      = ReadBool(Object, QStringLiteral("startWithWindows"), DefaultSystem.bStartWithWindows);
    System.bMinimizeToTrayOnClose = ReadBool(Object, QStringLiteral("minimizeToTrayOnClose"), DefaultSystem.bMinimizeToTrayOnClose);
    System.bAlwaysOnTop           = ReadBool(Object, QStringLiteral("alwaysOnTop"), DefaultSystem.bAlwaysOnTop);
    return System;
}

QJsonObject SerializeReadingSettings(const Domain::ReadingSettings& Reading)
{
    QJsonObject Object;
    Object.insert(QStringLiteral("maxTtsRetryCount"), Reading.MaxTtsRetryCount);
    Object.insert(QStringLiteral("initialPreloadCount"), Reading.InitialPreloadCount);
    Object.insert(QStringLiteral("midReadPrefetchCount"), Reading.MidReadPrefetchCount);
    Object.insert(QStringLiteral("autoSkipFailedSegments"), Reading.bAutoSkipFailedSegments);
    return Object;
}

Domain::ReadingSettings DeserializeReadingSettings(const QJsonObject& Object, const Domain::ReadingSettings& DefaultReading)
{
    Domain::ReadingSettings Reading;
    Reading.MaxTtsRetryCount = ReadInt(
        Object,
        QStringLiteral("maxTtsRetryCount"),
        DefaultReading.MaxTtsRetryCount);
    Reading.InitialPreloadCount = ReadInt(
        Object,
        QStringLiteral("initialPreloadCount"),
        DefaultReading.InitialPreloadCount);
    Reading.MidReadPrefetchCount = ReadInt(
        Object,
        QStringLiteral("midReadPrefetchCount"),
        DefaultReading.MidReadPrefetchCount);
    Reading.bAutoSkipFailedSegments = ReadBool(
        Object,
        QStringLiteral("autoSkipFailedSegments"),
        DefaultReading.bAutoSkipFailedSegments);
    return Reading;
}

QJsonObject SerializeInputBehaviorSettings(const Domain::InputBehaviorSettings& InputBehavior)
{
    QJsonObject Object;
    Object.insert(
        QStringLiteral("autoStartReadingAfterHotkeyCapture"),
        InputBehavior.bAutoStartReadingAfterHotkeyCapture);
    return Object;
}

Domain::InputBehaviorSettings DeserializeInputBehaviorSettings(
    const QJsonObject& Object,
    const Domain::InputBehaviorSettings& DefaultInputBehavior)
{
    Domain::InputBehaviorSettings InputBehavior;
    InputBehavior.bAutoStartReadingAfterHotkeyCapture = ReadBool(
        Object,
        QStringLiteral("autoStartReadingAfterHotkeyCapture"),
        DefaultInputBehavior.bAutoStartReadingAfterHotkeyCapture);
    return InputBehavior;
}

QJsonObject SerializeGptSovitsLifecycleSettings(const Domain::GptSovitsLifecycleSettings& Lifecycle)
{
    QJsonObject Object;
    Object.insert(QStringLiteral("releaseWhenIdle"), Lifecycle.bReleaseWhenIdle);
    Object.insert(QStringLiteral("idleTimeoutMinutes"), std::clamp(Lifecycle.IdleTimeoutMinutes, 1, 1440));
    return Object;
}

Domain::GptSovitsLifecycleSettings DeserializeGptSovitsLifecycleSettings(
    const QJsonObject& Object,
    const Domain::GptSovitsLifecycleSettings& DefaultLifecycle)
{
    Domain::GptSovitsLifecycleSettings Lifecycle;
    Lifecycle.bReleaseWhenIdle = ReadBool(
        Object,
        QStringLiteral("releaseWhenIdle"),
        DefaultLifecycle.bReleaseWhenIdle);
    Lifecycle.IdleTimeoutMinutes = std::clamp(
        ReadInt(Object, QStringLiteral("idleTimeoutMinutes"), DefaultLifecycle.IdleTimeoutMinutes),
        1,
        1440);
    return Lifecycle;
}

QJsonObject SerializeDataSettings(const Domain::DataSettings& Data)
{
    QJsonObject Object;
    Object.insert(
        QStringLiteral("clearCacheWhenFloatingPanelCloses"),
        Data.bClearCacheWhenFloatingPanelCloses);
    return Object;
}

Domain::DataSettings DeserializeDataSettings(
    const QJsonObject& Object,
    const Domain::DataSettings& DefaultData)
{
    Domain::DataSettings Data;
    Data.bClearCacheWhenFloatingPanelCloses = ReadBool(
        Object,
        QStringLiteral("clearCacheWhenFloatingPanelCloses"),
        DefaultData.bClearCacheWhenFloatingPanelCloses);
    return Data;
}

QJsonObject SerializeUpdateSettings(const Domain::UpdateSettings& Update)
{
    QJsonObject Object;
    Object.insert(QStringLiteral("doNotPromptForUpdates"), Update.bDoNotPromptForUpdates);

    QJsonArray SkippedVersions;
    for (const QString& Version : Update.SkippedReleaseVersions)
    {
        const QString TrimmedVersion = Version.trimmed();
        if (!TrimmedVersion.isEmpty())
        {
            SkippedVersions.push_back(TrimmedVersion);
        }
    }
    Object.insert(QStringLiteral("skippedReleaseVersions"), SkippedVersions);
    return Object;
}

Domain::UpdateSettings DeserializeUpdateSettings(
    const QJsonObject& Object,
    const Domain::UpdateSettings& DefaultUpdate)
{
    Domain::UpdateSettings Update;
    Update.bDoNotPromptForUpdates = ReadBool(
        Object,
        QStringLiteral("doNotPromptForUpdates"),
        DefaultUpdate.bDoNotPromptForUpdates);

    const QJsonValue SkippedVersionsValue = Object.value(QStringLiteral("skippedReleaseVersions"));
    if (SkippedVersionsValue.isArray())
    {
        const QJsonArray SkippedVersions = SkippedVersionsValue.toArray();
        for (const QJsonValue& VersionValue : SkippedVersions)
        {
            if (!VersionValue.isString())
            {
                continue;
            }

            const QString Version = VersionValue.toString().trimmed();
            if (!Version.isEmpty() && !Update.SkippedReleaseVersions.contains(Version))
            {
                Update.SkippedReleaseVersions.push_back(Version);
            }
        }
    }
    else
    {
        Update.SkippedReleaseVersions = DefaultUpdate.SkippedReleaseVersions;
    }

    return Update;
}

QJsonObject SerializePanelStateSettings(const Domain::PanelStateSettings& PanelState)
{
    QJsonObject Object;
    Object.insert(QStringLiteral("characterId"), PanelState.CharacterId);
    Object.insert(QStringLiteral("languageCode"), PanelState.LanguageCode);
    Object.insert(QStringLiteral("toneId"), PanelState.ToneId);
    Object.insert(QStringLiteral("splitMode"), PanelState.SplitMode);
    Object.insert(QStringLiteral("playbackRate"), PanelState.PlaybackRate);
    Object.insert(QStringLiteral("volume"), PanelState.Volume);
    Object.insert(QStringLiteral("muted"), PanelState.bMuted);
    return Object;
}

Domain::PanelStateSettings DeserializePanelStateSettings(
    const QJsonObject& Object,
    const Domain::PanelStateSettings& DefaultPanelState)
{
    Domain::PanelStateSettings PanelState;
    PanelState.CharacterId  = ReadString(Object, QStringLiteral("characterId"), DefaultPanelState.CharacterId);
    PanelState.LanguageCode = ReadString(Object, QStringLiteral("languageCode"), DefaultPanelState.LanguageCode);
    PanelState.ToneId       = ReadString(Object, QStringLiteral("toneId"), DefaultPanelState.ToneId);
    PanelState.SplitMode    = ReadString(Object, QStringLiteral("splitMode"), DefaultPanelState.SplitMode);
    PanelState.PlaybackRate = ReadDouble(Object, QStringLiteral("playbackRate"), DefaultPanelState.PlaybackRate);
    PanelState.Volume       = ReadDouble(Object, QStringLiteral("volume"), DefaultPanelState.Volume);
    PanelState.bMuted       = ReadBool(Object, QStringLiteral("muted"), DefaultPanelState.bMuted);
    return PanelState;
}

QJsonObject SerializeAiOptimizeSettings(const Domain::AiOptimizeSettings& AiOptimize)
{
    QJsonObject Object;
    Object.insert(QStringLiteral("enabled"), AiOptimize.bPersonaEnabled);
    Object.insert(QStringLiteral("personaEnabled"), AiOptimize.bPersonaEnabled);
    Object.insert(QStringLiteral("personaCreativityLevel"), AiOptimize.PersonaCreativityLevel);
    Object.insert(QStringLiteral("translationEnabled"), AiOptimize.bTranslationEnabled);
    Object.insert(QStringLiteral("chinesePreference"), AiOptimize.ChinesePreference);
    Object.insert(QStringLiteral("provider"), AiOptimize.Provider);
    Object.insert(QStringLiteral("endpointUrl"), AiOptimize.EndpointUrl);
    Object.insert(QStringLiteral("modelName"), AiOptimize.ModelName);
    Object.insert(QStringLiteral("systemPromptId"), AiOptimize.SystemPromptId);
    Object.insert(QStringLiteral("timeoutMs"), AiOptimize.TimeoutMs);
    return Object;
}

Domain::AiOptimizeSettings DeserializeAiOptimizeSettings(
    const QJsonObject& Object,
    const Domain::AiOptimizeSettings& DefaultAiOptimize)
{
    Domain::AiOptimizeSettings AiOptimize;
    const bool bLegacyEnabled       = ReadBool(Object, QStringLiteral("enabled"), DefaultAiOptimize.bEnabled);
    AiOptimize.bEnabled             = bLegacyEnabled;
    AiOptimize.bPersonaEnabled      = ReadBool(Object, QStringLiteral("personaEnabled"), bLegacyEnabled || DefaultAiOptimize.bPersonaEnabled);
    AiOptimize.PersonaCreativityLevel = ReadInt(Object, QStringLiteral("personaCreativityLevel"), DefaultAiOptimize.PersonaCreativityLevel);
    AiOptimize.bTranslationEnabled  = ReadBool(Object, QStringLiteral("translationEnabled"), DefaultAiOptimize.bTranslationEnabled);
    AiOptimize.ChinesePreference    = ReadString(Object, QStringLiteral("chinesePreference"), DefaultAiOptimize.ChinesePreference);
    AiOptimize.Provider             = ReadString(Object, QStringLiteral("provider"), DefaultAiOptimize.Provider);
    AiOptimize.EndpointUrl          = ReadString(Object, QStringLiteral("endpointUrl"), DefaultAiOptimize.EndpointUrl);
    AiOptimize.ModelName            = ReadString(Object, QStringLiteral("modelName"), DefaultAiOptimize.ModelName);
    AiOptimize.ApiKey               = ReadString(Object, QStringLiteral("apiKey"), DefaultAiOptimize.ApiKey);
    AiOptimize.SystemPromptId       = ReadString(Object, QStringLiteral("systemPromptId"), DefaultAiOptimize.SystemPromptId);
    AiOptimize.TimeoutMs            = ReadInt(Object, QStringLiteral("timeoutMs"), DefaultAiOptimize.TimeoutMs);
    return AiOptimize;
}

}

SettingsRepository::SettingsRepository(
    const QString& SettingsFilePath,
    const QString& CredentialTargetName,
    const QString& InGptSovitsProvisionFilePath)
    : FilePath(SettingsFilePath)
    , GptSovitsProvisionFilePath(InGptSovitsProvisionFilePath.trimmed().isEmpty()
          ? Core::RuntimePaths::BuildGptSovitsProvisionFilePath()
          : InGptSovitsProvisionFilePath)
    , CredentialRepository(CredentialTargetName)
{
}

Domain::SettingsData SettingsRepository::LoadOrDefault(const Domain::SettingsData& DefaultData) const
{
    LastError.clear();

    Domain::SettingsData Data = DefaultData;
    QFile File(FilePath);
    if (File.exists())
    {
        if (!File.open(QIODevice::ReadOnly))
        {
            LastError = File.errorString();
        }
        else
        {
            bool bWasValid = false;
            Data = DeserializeSettings(File.readAll(), DefaultData, &bWasValid);
            if (!bWasValid)
            {
                LastError = QStringLiteral("Settings JSON is invalid.");
                Data      = DefaultData;
            }
        }
    }

    const QString StoredApiKey = CredentialRepository.LoadApiKey();
    if (!CredentialRepository.GetLastError().isEmpty())
    {
        LastError = LastError.isEmpty()
            ? CredentialRepository.GetLastError()
            : LastError + QStringLiteral(" ") + CredentialRepository.GetLastError();
    }
    else if (!StoredApiKey.isEmpty())
    {
        Data.AiOptimize.ApiKey = StoredApiKey;
    }

    return Data;
}

bool SettingsRepository::Save(const Domain::SettingsData& Data)
{
    LastError.clear();

    const QFileInfo FileInfo(FilePath);
    QDir Directory(FileInfo.absolutePath());
    if (!Directory.exists() && !Directory.mkpath(QStringLiteral(".")))
    {
        LastError = QStringLiteral("Failed to create settings directory: %1").arg(FileInfo.absolutePath());
        return false;
    }

    if (!CredentialRepository.SaveApiKey(Data.AiOptimize.ApiKey))
    {
        LastError = CredentialRepository.GetLastError();
        return false;
    }

    QSaveFile File(FilePath);
    if (!File.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        LastError = File.errorString();
        return false;
    }

    File.write(SerializeSettings(Data));
    if (!File.commit())
    {
        LastError = File.errorString();
        return false;
    }

    return true;
}

bool SettingsRepository::TryApplyPendingGptSovitsProvision(Domain::SettingsData& Data)
{
    LastError.clear();

    QFile File(GptSovitsProvisionFilePath);
    if (!File.exists())
    {
        return false;
    }

    if (!File.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        LastError = QStringLiteral("Failed to read GPT-SoVITS provision result: %1").arg(File.errorString());
        return false;
    }

    QJsonParseError ParseError;
    const QJsonDocument Document = QJsonDocument::fromJson(File.readAll(), &ParseError);
    if (ParseError.error != QJsonParseError::NoError || !Document.isObject())
    {
        LastError = QStringLiteral("GPT-SoVITS provision result JSON is invalid.");
        return false;
    }

    const QJsonObject Root = Document.object();
    if (Root.value(QStringLiteral("schemaVersion")).toInt() != GptSovitsProvisionSchemaVersion
        || Root.value(QStringLiteral("status")).toString() != QStringLiteral("pending"))
    {
        return false;
    }

    const QString LaunchScriptPath = Root.value(QStringLiteral("launchScriptPath")).toString().trimmed();
    const QFileInfo LaunchScriptInfo(LaunchScriptPath);
    const QString LaunchScriptSuffix = LaunchScriptInfo.suffix().toLower();
    if (!LaunchScriptInfo.exists()
        || !LaunchScriptInfo.isFile()
        || (LaunchScriptSuffix != QStringLiteral("bat") && LaunchScriptSuffix != QStringLiteral("cmd")))
    {
        LastError = QStringLiteral("GPT-SoVITS provision launcher is missing or unsupported: %1").arg(LaunchScriptPath);
        return false;
    }

    const QString ApiUrl = Root.value(QStringLiteral("apiUrl")).toString().trimmed();
    const QUrl ParsedApiUrl(ApiUrl);
    if (!ParsedApiUrl.isValid()
        || (ParsedApiUrl.scheme() != QStringLiteral("http") && ParsedApiUrl.scheme() != QStringLiteral("https"))
        || ParsedApiUrl.host().isEmpty())
    {
        LastError = QStringLiteral("GPT-SoVITS provision API URL is invalid: %1").arg(ApiUrl);
        return false;
    }

    Data.General.TtsBackendMode             = QStringLiteral("http");
    Data.General.bAutoStartBackendServer    = true;
    Data.General.bAutoStartGptSovits        = true;
    Data.General.GptSovitsApiUrl            = ApiUrl;
    Data.General.GptSovitsLaunchScriptPath  = LaunchScriptInfo.absoluteFilePath();
    return true;
}

bool SettingsRepository::MarkGptSovitsProvisionApplied()
{
    LastError.clear();

    QFile File(GptSovitsProvisionFilePath);
    if (!File.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        LastError = QStringLiteral("Failed to reopen GPT-SoVITS provision result: %1").arg(File.errorString());
        return false;
    }

    QJsonParseError ParseError;
    const QJsonDocument Document = QJsonDocument::fromJson(File.readAll(), &ParseError);
    if (ParseError.error != QJsonParseError::NoError || !Document.isObject())
    {
        LastError = QStringLiteral("GPT-SoVITS provision result JSON is invalid.");
        return false;
    }

    QJsonObject Root = Document.object();
    Root.insert(QStringLiteral("status"), QStringLiteral("applied"));
    File.close();

    QSaveFile SaveFile(GptSovitsProvisionFilePath);
    if (!SaveFile.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        LastError = SaveFile.errorString();
        return false;
    }

    SaveFile.write(QJsonDocument(Root).toJson(QJsonDocument::Indented));
    if (!SaveFile.commit())
    {
        LastError = SaveFile.errorString();
        return false;
    }

    return true;
}

QString SettingsRepository::GetFilePath() const
{
    return FilePath;
}

QString SettingsRepository::GetLastError() const
{
    return LastError;
}

QString SettingsRepository::BuildDefaultSettingsFilePath()
{
    QString ConfigDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (ConfigDir.isEmpty())
    {
        ConfigDir = QDir::homePath() + QStringLiteral("/.maidwhisper");
    }

    return QDir(ConfigDir).filePath(QStringLiteral("settings.json"));
}

Domain::SettingsData SettingsRepository::LoadProductDefaults(const QString& ResourcePath)
{
    const Domain::SettingsData FallbackData;

    QFile File(ResourcePath.isEmpty() ? QString::fromLatin1(DefaultSettingsResourcePath) : ResourcePath);
    if (!File.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return FallbackData;
    }

    bool bWasValid = false;
    const Domain::SettingsData Data = DeserializeSettings(File.readAll(), FallbackData, &bWasValid);
    return bWasValid ? Data : FallbackData;
}

Domain::SettingsData SettingsRepository::DeserializeSettings(
    const QByteArray& JsonBytes,
    const Domain::SettingsData& DefaultData,
    bool* bWasValid)
{
    QJsonParseError ParseError;
    const QJsonDocument Document = QJsonDocument::fromJson(JsonBytes, &ParseError);
    if (ParseError.error != QJsonParseError::NoError || !Document.isObject())
    {
        if (bWasValid != nullptr)
        {
            *bWasValid = false;
        }
        return DefaultData;
    }

    const QJsonObject Root = Document.object();

    Domain::SettingsData Data;
    Data.General = DeserializeGeneralSettings(Root.value(QStringLiteral("general")).toObject(), DefaultData.General);
    Data.System  = DeserializeSystemSettings(Root.value(QStringLiteral("system")).toObject(), DefaultData.System);
    Data.Reading = DeserializeReadingSettings(Root.value(QStringLiteral("reading")).toObject(), DefaultData.Reading);
    Data.InputBehavior = DeserializeInputBehaviorSettings(
        Root.value(QStringLiteral("inputBehavior")).toObject(),
        DefaultData.InputBehavior);
    Data.GptSovitsLifecycle = DeserializeGptSovitsLifecycleSettings(
        Root.value(QStringLiteral("gptSovitsLifecycle")).toObject(),
        DefaultData.GptSovitsLifecycle);
    Data.Data = DeserializeDataSettings(
        Root.value(QStringLiteral("data")).toObject(),
        DefaultData.Data);
    Data.Update = DeserializeUpdateSettings(
        Root.value(QStringLiteral("update")).toObject(),
        DefaultData.Update);
    Data.PanelState = DeserializePanelStateSettings(
        Root.value(QStringLiteral("panelState")).toObject(),
        DefaultData.PanelState);
    if (Data.PanelState.CharacterId.trimmed().isEmpty())
    {
        Data.PanelState.CharacterId = Data.General.LastSelectedCharacterId;
    }
    Data.AiOptimize = DeserializeAiOptimizeSettings(
        Root.value(QStringLiteral("aiOptimize")).toObject(),
        DefaultData.AiOptimize);
    if (bWasValid != nullptr)
    {
        *bWasValid = true;
    }

    return Data;
}

QByteArray SettingsRepository::SerializeSettings(const Domain::SettingsData& Data)
{
    QJsonObject Root;
    Root.insert(QStringLiteral("general"), SerializeGeneralSettings(Data.General));
    Root.insert(QStringLiteral("system"), SerializeSystemSettings(Data.System));
    Root.insert(QStringLiteral("reading"), SerializeReadingSettings(Data.Reading));
    Root.insert(QStringLiteral("inputBehavior"), SerializeInputBehaviorSettings(Data.InputBehavior));
    Root.insert(QStringLiteral("gptSovitsLifecycle"), SerializeGptSovitsLifecycleSettings(Data.GptSovitsLifecycle));
    Root.insert(QStringLiteral("data"), SerializeDataSettings(Data.Data));
    Root.insert(QStringLiteral("update"), SerializeUpdateSettings(Data.Update));
    Root.insert(QStringLiteral("panelState"), SerializePanelStateSettings(Data.PanelState));
    Root.insert(QStringLiteral("aiOptimize"), SerializeAiOptimizeSettings(Data.AiOptimize));
    const QJsonDocument Document(Root);
    return Document.toJson(QJsonDocument::Indented);
}
}
