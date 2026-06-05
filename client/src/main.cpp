#include "core/config/build_config.h"
#include "core/config/runtime_paths.h"
#include "core/hotkey/hotkey_manager.h"
#include "core/input/input_simulator.h"
#include "app/reading/reading_backend_preflight_coordinator.h"
#include "app/reading/reading_flow_coordinator.h"
#include "app/reading/reading_import_coordinator.h"
#include "app/reading/reading_text_preprocess_coordinator.h"
#include "app/reading/reading_text_preprocess_policy.h"
#include "app/reading/reading_selection_coordinator.h"
#include "app/reading/reading_session_controller.h"
#include "app/settings/settings_apply_coordinator.h"
#include "app/status/app_status_bindings.h"
#include "domain/backend/backend_status.h"
#include "domain/reading/reading_session.h"
#include "domain/status/app_status.h"
#include "gui/controls/FloatControlPanel.h"
#include "gui/lyrics/LyricsWidget.h"
#include "gui/settings/SettingsWindow.h"
#include "gui/tray/system_tray_controller.h"
#include "parser/text/segmentation_mode_registry.h"
#include "parser/text/text_language_scorer.h"
#include "services/backend/backend_health_checker.h"
#include "services/backend/backend_model_validator.h"
#include "services/backend/backend_server_process_manager.h"
#include "services/backend/gpt_sovits_process_manager.h"
#include "services/llm/llm_text_preprocessor.h"
#include "services/model/model_library_repository.h"
#include "services/playback/audio_playback_interface.h"
#include "services/playback/mock_audio_playback_service.h"
#include "services/playback/win_audio_playback_service.h"
#include "services/reading/segment_duration_estimator.h"
#include "services/settings/settings_repository.h"
#include "services/storage/audio_cache_manager.h"
#include "services/status/app_status_center.h"
#include "services/system/application_restart_service.h"
#include "services/system/application_translator.h"
#include "services/system/github_release_update_checker.h"
#include "services/system/windows_startup_manager.h"
#include "services/tts/http_tts_client.h"
#include "services/tts/mock_tts_client.h"
#include "services/tts/tts_client_interface.h"

#include <QAbstractNativeEventFilter>
#include <QApplication>
#include <QByteArray>
#include <QCheckBox>
#include <QCoreApplication>
#include <QCursor>
#include <QDebug>
#include <QDesktopServices>
#include <QIcon>
#include <QMessageBox>
#include <QPushButton>
#include <QScopeGuard>
#include <QStringList>
#include <QTimer>
#include <QUrl>

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

using MaidWhisper::App::ReadingSessionController;
using MaidWhisper::App::ReadingBackendPreflightCoordinator;
using MaidWhisper::App::ReadingFlowCoordinator;
using MaidWhisper::App::ReadingImportCoordinator;
using MaidWhisper::App::ReadingSelectionCoordinator;
using MaidWhisper::App::ReadingTextPreprocessCoordinator;
using MaidWhisper::App::ReadingTextPreprocessUiBindings;
using MaidWhisper::App::SettingsApplyBindings;
using MaidWhisper::App::SettingsApplyCoordinator;
using MaidWhisper::App::SettingsHotkeyApplyResult;
using MaidWhisper::App::BuildAppStatusItem;
using MaidWhisper::App::ConnectBackendHealthStatusBindings;
using MaidWhisper::App::ConnectBackendServerProcessStatusBindings;
using MaidWhisper::App::ConnectGptSovitsProcessStatusBindings;
using MaidWhisper::App::ConnectReadingControllerDebugBindings;
using MaidWhisper::App::ConnectReadingControllerStatusBindings;
using MaidWhisper::App::ConnectStatusPresentationBindings;
using MaidWhisper::Core::HotkeyManager;
using MaidWhisper::Core::InputSimulator;
using MaidWhisper::Domain::BackendAvailability;
using MaidWhisper::Domain::BackendHealthResult;
using MaidWhisper::Domain::AppStatusAction;
using MaidWhisper::Domain::AppStatusLevel;
using MaidWhisper::Domain::AppStatusScope;
using MaidWhisper::Domain::PlaybackStatus;
using MaidWhisper::Domain::ReadingRestartLevel;
using MaidWhisper::Domain::ReadingRestartPosition;
using MaidWhisper::Domain::ReadingSelectionChange;
using MaidWhisper::Domain::ReadingSession;
using MaidWhisper::Gui::CharacterProfile;
using MaidWhisper::Gui::FloatControlPanel;
using MaidWhisper::Gui::LanguageModelSettings;
using MaidWhisper::Gui::LyricsWidget;
using MaidWhisper::Gui::SettingsData;
using MaidWhisper::Gui::SettingsWindow;
using MaidWhisper::Gui::SystemTrayController;
using MaidWhisper::Gui::VoicePreset;
using MaidWhisper::Services::BackendHealthChecker;
using MaidWhisper::Services::BackendModelValidator;
using MaidWhisper::Services::BackendServerProcessManager;
using MaidWhisper::Services::GptSovitsProcessManager;
using MaidWhisper::Services::LlmTextPreprocessResult;
using MaidWhisper::Services::LlmTextPreprocessor;
using MaidWhisper::Services::AppStatusCenter;
using MaidWhisper::Services::AudioPlaybackInterface;
using MaidWhisper::Services::HttpTtsClient;
using MaidWhisper::Services::ModelLibraryRepository;
using MaidWhisper::Services::MockAudioPlaybackService;
using MaidWhisper::Services::MockTtsClient;
using MaidWhisper::Services::SettingsRepository;
using MaidWhisper::Services::TtsClientInterface;
using MaidWhisper::Services::WinAudioPlaybackService;
using MaidWhisper::Services::ApplicationRestartService;
using MaidWhisper::Services::ApplicationTranslator;
using MaidWhisper::Services::AudioCacheClearResult;
using MaidWhisper::Services::AudioCacheManager;
using MaidWhisper::Services::GitHubReleaseUpdateChecker;
using MaidWhisper::Services::GitHubReleaseUpdateResult;
using MaidWhisper::Services::GitHubReleaseUpdateStatus;
using MaidWhisper::Services::WindowsStartupManager;
using MaidWhisper::Parser::SegmentationLevel;

namespace
{
constexpr int GlobalHotkeyId = 1001;

struct GlobalHotkeyDefinition
{
    UINT    Modifiers  = MOD_NOREPEAT;
    UINT    VirtualKey = 0;
    QString DisplayText;
};

class GlobalHotkeyEventFilter final : public QAbstractNativeEventFilter
{
public:
    GlobalHotkeyEventFilter(int NewHotkeyId, std::function<void()> NewHandler)
        : HotkeyId(NewHotkeyId)
        , Handler(std::move(NewHandler))
    {
    }

    bool nativeEventFilter(const QByteArray& EventType, void* Message, qintptr* Result) override
    {
        Q_UNUSED(EventType);
        Q_UNUSED(Result);

        const MSG* NativeMessage = static_cast<MSG*>(Message);
        if (NativeMessage == nullptr || NativeMessage->message != WM_HOTKEY)
        {
            return false;
        }

        if (static_cast<int>(NativeMessage->wParam) != HotkeyId)
        {
            return false;
        }

        if (Handler)
        {
            Handler();
        }

        return true;
    }

private:
    int                   HotkeyId = 0;
    std::function<void()> Handler;
};

QString NormalizeReleaseVersionForSettings(const QString& Version)
{
    QString Result = Version.trimmed();
    if (Result.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
    {
        Result.remove(0, 1);
    }
    return Result;
}

bool bShouldSuppressAutomaticUpdatePrompt(
    const SettingsData& RuntimeSettings,
    const GitHubReleaseUpdateResult& Result)
{
    if (RuntimeSettings.Update.bDoNotPromptForUpdates
        || Result.Status != GitHubReleaseUpdateStatus::UpdateAvailable)
    {
        return true;
    }

    const QString LatestVersion = NormalizeReleaseVersionForSettings(Result.LatestVersion);
    for (const QString& SkippedVersion : RuntimeSettings.Update.SkippedReleaseVersions)
    {
        if (NormalizeReleaseVersionForSettings(SkippedVersion) == LatestVersion)
        {
            return true;
        }
    }

    return false;
}

void PersistUpdatePreferences(
    SettingsRepository& Repository,
    const SettingsData& RuntimeSettings,
    AppStatusCenter& StatusCenter)
{
    if (Repository.Save(RuntimeSettings))
    {
        StatusCenter.AppendLog(
            AppStatusScope::System,
            AppStatusLevel::Ready,
            QStringLiteral("Update preference saved."),
            QStringLiteral("update"));
        return;
    }

    StatusCenter.AppendLog(
        AppStatusScope::System,
        AppStatusLevel::Error,
        QStringLiteral("Failed to save update preference: %1").arg(Repository.GetLastError()),
        QStringLiteral("update"));
}

void ShowAutomaticUpdatePrompt(
    QWidget* Parent,
    SettingsRepository& Repository,
    SettingsData& RuntimeSettings,
    AppStatusCenter& StatusCenter,
    const GitHubReleaseUpdateResult& Result)
{
    const QString LatestVersion = NormalizeReleaseVersionForSettings(Result.LatestVersion);
    const QString Message = QCoreApplication::translate(
        "MaidWhisper",
        "MaidWhisper %1 is available. You are using %2.")
        .arg(Result.LatestVersion, Result.CurrentVersion);

    QMessageBox Dialog(Parent);
    Dialog.setIcon(QMessageBox::Information);
    Dialog.setWindowTitle(QCoreApplication::translate("MaidWhisper", "Update available"));
    Dialog.setText(Message);
    Dialog.setInformativeText(QCoreApplication::translate(
        "MaidWhisper",
        "Do you want to open the GitHub Releases page now?"));
    QPushButton* UpdateButton = Dialog.addButton(
        QCoreApplication::translate("MaidWhisper", "Update"),
        QMessageBox::AcceptRole);
    QPushButton* SkipButton = Dialog.addButton(
        QCoreApplication::translate("MaidWhisper", "Skip this version"),
        QMessageBox::DestructiveRole);
    Dialog.addButton(QCoreApplication::translate("MaidWhisper", "Later"), QMessageBox::RejectRole);
    QCheckBox* DoNotRemindCheckBox = new QCheckBox(
        QCoreApplication::translate("MaidWhisper", "Do not remind me again"),
        &Dialog);
    Dialog.setCheckBox(DoNotRemindCheckBox);
    Dialog.setDefaultButton(UpdateButton);
    Dialog.exec();

    bool bShouldPersistPreference = false;
    if (DoNotRemindCheckBox->isChecked())
    {
        RuntimeSettings.Update.bDoNotPromptForUpdates = true;
        bShouldPersistPreference = true;
    }

    if (Dialog.clickedButton() == SkipButton
        && !LatestVersion.isEmpty()
        && !RuntimeSettings.Update.SkippedReleaseVersions.contains(LatestVersion))
    {
        RuntimeSettings.Update.SkippedReleaseVersions.push_back(LatestVersion);
        bShouldPersistPreference = true;
    }

    if (bShouldPersistPreference)
    {
        PersistUpdatePreferences(Repository, RuntimeSettings, StatusCenter);
    }

    if (Dialog.clickedButton() == UpdateButton)
    {
        QDesktopServices::openUrl(QUrl(Result.ReleasePageUrl));
    }
}

UINT ParseVirtualKeyToken(const QString& Token)
{
    const QString NormalizedToken = Token.trimmed().toUpper();
    if (NormalizedToken.length() == 1)
    {
        const ushort CharacterCode = NormalizedToken.at(0).unicode();
        if ((CharacterCode >= 'A' && CharacterCode <= 'Z') ||
            (CharacterCode >= '0' && CharacterCode <= '9'))
        {
            return static_cast<UINT>(CharacterCode);
        }
    }

    if (NormalizedToken.startsWith(QLatin1Char('F')))
    {
        bool bConverted = false;
        const int FunctionKeyIndex = NormalizedToken.mid(1).toInt(&bConverted);
        if (bConverted && FunctionKeyIndex >= 1 && FunctionKeyIndex <= 24)
        {
            return VK_F1 + static_cast<UINT>(FunctionKeyIndex - 1);
        }
    }

    if (NormalizedToken == QStringLiteral("SPACE"))
    {
        return VK_SPACE;
    }

    if (NormalizedToken == QStringLiteral("ESC") || NormalizedToken == QStringLiteral("ESCAPE"))
    {
        return VK_ESCAPE;
    }

    if (NormalizedToken == QStringLiteral("ENTER") || NormalizedToken == QStringLiteral("RETURN"))
    {
        return VK_RETURN;
    }

    return 0;
}

GlobalHotkeyDefinition BuildGlobalHotkeyDefinition(const QString& HotkeyText)
{
    GlobalHotkeyDefinition Definition;
    const QStringList Parts = HotkeyText.split(QLatin1Char('+'), Qt::SkipEmptyParts);
    if (Parts.isEmpty())
    {
        Definition.DisplayText = HotkeyText.trimmed();
        return Definition;
    }

    UINT Modifiers  = MOD_NOREPEAT;
    UINT VirtualKey = 0;
    for (const QString& Part : Parts)
    {
        const QString Token = Part.trimmed().toUpper();
        if (Token == QStringLiteral("CTRL") || Token == QStringLiteral("CONTROL"))
        {
            Modifiers |= MOD_CONTROL;
            continue;
        }

        if (Token == QStringLiteral("SHIFT"))
        {
            Modifiers |= MOD_SHIFT;
            continue;
        }

        if (Token == QStringLiteral("ALT"))
        {
            Modifiers |= MOD_ALT;
            continue;
        }

        if (Token == QStringLiteral("WIN") || Token == QStringLiteral("META"))
        {
            Modifiers |= MOD_WIN;
            continue;
        }

        VirtualKey = ParseVirtualKeyToken(Token);
    }

    if (VirtualKey == 0 || Modifiers == MOD_NOREPEAT)
    {
        Definition.DisplayText = HotkeyText.trimmed();
        return Definition;
    }

    Definition.Modifiers   = Modifiers;
    Definition.VirtualKey  = VirtualKey;
    Definition.DisplayText = HotkeyText.trimmed();
    return Definition;
}

void WaitForHotkeyRelease(const GlobalHotkeyDefinition& Definition)
{
    if ((Definition.Modifiers & MOD_CONTROL) != 0)
    {
        InputSimulator::bWaitUntilReleased(VK_CONTROL, 400);
    }

    if ((Definition.Modifiers & MOD_SHIFT) != 0)
    {
        InputSimulator::bWaitUntilReleased(VK_SHIFT, 400);
    }

    if ((Definition.Modifiers & MOD_ALT) != 0)
    {
        InputSimulator::bWaitUntilReleased(VK_MENU, 400);
    }

    if ((Definition.Modifiers & MOD_WIN) != 0)
    {
        InputSimulator::bWaitUntilReleased(VK_LWIN, 400);
        InputSimulator::bWaitUntilReleased(VK_RWIN, 400);
    }

    InputSimulator::bWaitUntilReleased(static_cast<int>(Definition.VirtualKey), 400);
}

void PrintSavedSettings(const SettingsData& Data)
{
    qDebug() << "Saved settings:";
    qDebug() << "Hotkey:" << Data.General.Hotkey;
    qDebug() << "Backend API:" << Data.General.BackendApiUrl;
    qDebug() << "TTS backend mode:" << Data.General.TtsBackendMode;
    qDebug() << "Auto-start backend server:" << Data.General.bAutoStartBackendServer;
    qDebug() << "Auto-start GPT-SoVITS:" << Data.General.bAutoStartGptSovits;
    qDebug() << "GPT-SoVITS API:" << Data.General.GptSovitsApiUrl;
    qDebug() << "GPT-SoVITS launch script:" << Data.General.GptSovitsLaunchScriptPath;
    qDebug() << "Auto show lyrics on reading:" << Data.General.bAutoShowLyricsOnReading;
    qDebug() << "Clear cache when panel closes:" << Data.Data.bClearCacheWhenFloatingPanelCloses;
    qDebug() << "TTS retry count:" << Data.Reading.MaxTtsRetryCount;
    qDebug() << "Initial preload count:" << Data.Reading.InitialPreloadCount;
    qDebug() << "Mid-read prefetch count:" << Data.Reading.MidReadPrefetchCount;
    qDebug() << "Auto skip failed segments:" << Data.Reading.bAutoSkipFailedSegments;
    qDebug() << "Auto-start reading after hotkey capture:" << Data.InputBehavior.bAutoStartReadingAfterHotkeyCapture;
    qDebug() << "AI persona enabled:" << Data.AiOptimize.bPersonaEnabled;
    qDebug() << "AI persona creativity level:" << Data.AiOptimize.PersonaCreativityLevel;
    qDebug() << "AI translation enabled:" << Data.AiOptimize.bTranslationEnabled;
    qDebug() << "AI translation Chinese preference:" << Data.AiOptimize.ChinesePreference;
    qDebug() << "AI optimize provider:" << Data.AiOptimize.Provider;
    qDebug() << "AI optimize endpoint:" << Data.AiOptimize.EndpointUrl;
    qDebug() << "AI optimize model:" << Data.AiOptimize.ModelName;
    qDebug() << "AI optimize prompt:" << Data.AiOptimize.SystemPromptId;
    qDebug() << "Interface language:" << Data.General.InterfaceLanguage;
    qDebug() << "Character count:" << Data.Characters.size();

    for (int CharacterIndex = 0; CharacterIndex < static_cast<int>(Data.Characters.size()); ++CharacterIndex)
    {
        const CharacterProfile& Character = Data.Characters[static_cast<std::size_t>(CharacterIndex)];
        qDebug() << "Character" << CharacterIndex << Character.CharacterName;

        for (const QString& LanguageCode : Character.VoicesByLanguage.keys())
        {
            const LanguageModelSettings Model = Character.ModelsByLanguage.value(LanguageCode);
            const std::vector<VoicePreset> Voices = Character.VoicesByLanguage.value(LanguageCode);
            qDebug() << "  Language" << LanguageCode << "model:" << Model.PthModelPath << Model.CkptModelPath;
            qDebug() << "  Language" << LanguageCode << "voice count:" << Voices.size();

            for (const VoicePreset& Preset : Voices)
            {
                qDebug() << "   " << Preset.ToneName << Preset.AudioPath << Preset.SubtitleText;
            }
        }
    }
}

void PrintModelLibrary(const std::vector<MaidWhisper::Domain::CharacterLibraryEntry>& Entries)
{
    qDebug() << "Model library character count:" << static_cast<int>(Entries.size());

    for (const MaidWhisper::Domain::CharacterLibraryEntry& Entry : Entries)
    {
        qDebug() << "Model character:" << Entry.CharacterId << Entry.DisplayName << Entry.RootPath;

        for (const QString& LanguageCode : Entry.Metadata.Languages.keys())
        {
            const MaidWhisper::Domain::LanguageModelMetadata Language = Entry.Metadata.Languages.value(LanguageCode);
            qDebug() << "  Language" << LanguageCode
                     << "pth:" << Language.PthModelFile
                     << "ckpt:" << Language.CkptModelFile
                     << "tones:" << static_cast<int>(Language.Tones.size());
        }
    }
}

std::vector<MaidWhisper::Domain::CharacterLibraryEntry> InitializeModelLibraryDemo(ModelLibraryRepository& ModelRepository)
{
    qDebug() << "Models root:" << ModelRepository.GetModelsRootPath();

    std::vector<MaidWhisper::Domain::CharacterLibraryEntry> Entries = ModelRepository.ScanCharacters();
    if (!ModelRepository.GetLastError().isEmpty())
    {
        qWarning() << "Model library scan warning:" << ModelRepository.GetLastError();
    }

    if (Entries.empty())
    {
        const MaidWhisper::Domain::CharacterLibraryEntry CreatedEntry = ModelRepository.CreateCharacter(QStringLiteral("NewCharacter1"));
        if (CreatedEntry.CharacterId.isEmpty())
        {
            qWarning() << "Model character create failed:" << ModelRepository.GetLastError();
        }

        Entries = ModelRepository.ScanCharacters();
    }

    PrintModelLibrary(Entries);
    return Entries;
}

QString NormalizeTtsBackendMode(const QString& BackendMode)
{
    const QString NormalizedMode = BackendMode.trimmed().toLower();
    if (NormalizedMode == QStringLiteral("http"))
    {
        return QStringLiteral("http");
    }

    return QStringLiteral("http");
}

QString TtsBackendModeToDisplayName(const QString& BackendMode)
{
    return NormalizeTtsBackendMode(BackendMode) == QStringLiteral("http")
        ? QStringLiteral("HTTP backend")
        : QStringLiteral("Mock diagnostics");
}

bool bIsHttpBackendMode(const SettingsData& Settings)
{
    return NormalizeTtsBackendMode(Settings.General.TtsBackendMode) == QStringLiteral("http");
}

bool bShouldWaitForGptSovitsStartup(const SettingsData& Settings)
{
    return bIsHttpBackendMode(Settings) && Settings.General.bAutoStartGptSovits;
}

std::unique_ptr<TtsClientInterface> CreateTtsClient(const QString& BackendMode)
{
    if (NormalizeTtsBackendMode(BackendMode) == QStringLiteral("http"))
    {
        return std::make_unique<HttpTtsClient>();
    }

    return std::make_unique<MockTtsClient>();
}

std::unique_ptr<AudioPlaybackInterface> CreatePlaybackService(const QString& BackendMode)
{
    if (NormalizeTtsBackendMode(BackendMode) == QStringLiteral("http"))
    {
        return std::make_unique<WinAudioPlaybackService>();
    }

    return std::make_unique<MockAudioPlaybackService>();
}

void ClearReadingFlowStatuses(AppStatusCenter& StatusCenter)
{
    StatusCenter.ClearStatus(QStringLiteral("reading.session.current"));
    StatusCenter.ClearStatus(QStringLiteral("reading.segment.skipped"));
    StatusCenter.ClearStatus(QStringLiteral("reading.backend.preflight"));
    StatusCenter.ClearStatus(QStringLiteral("reading.model.preflight"));
    StatusCenter.ClearStatus(QStringLiteral("reading.language.selection"));
    StatusCenter.ClearStatus(QStringLiteral("reading.ai.optimize"));
    StatusCenter.ClearStatus(QStringLiteral("reading.ai.optimize.warning"));
    StatusCenter.ClearStatus(QStringLiteral("reading.ai.optimize.error"));
    StatusCenter.ClearStatus(QStringLiteral("tts.segment.current"));
    StatusCenter.ClearStatus(QStringLiteral("capture.selected_text"));
    StatusCenter.ClearStatus(QStringLiteral("capture.pending"));
}

void ResetReadingFlowState(
    ReadingSessionController&       Controller,
    AppStatusCenter&                StatusCenter,
    FloatControlPanel&              ControlPanel,
    LyricsWidget&                   Lyrics,
    ReadingFlowCoordinator&         ReadingFlow,
    const QString&                  Reason,
    bool                            bShouldHideLyrics)
{
    ReadingFlow.CancelPendingReadingStart();
    Controller.Stop(Reason);
    ControlPanel.ResetProgress();
    Lyrics.SetSegments({});

    if (bShouldHideLyrics)
    {
        Lyrics.hide();
        ControlPanel.SetLyricsVisible(false);
    }

    ClearReadingFlowStatuses(StatusCenter);
    StatusCenter.AppendLog(
        AppStatusScope::Reading,
        AppStatusLevel::Ready,
        QStringLiteral("Reading flow reset: %1").arg(Reason),
        QStringLiteral("reading"));
}

QPoint BuildPanelSidePosition(const QWidget& AnchorWidget)
{
    return QPoint(AnchorWidget.frameGeometry().right() + 16, AnchorWidget.frameGeometry().top());
}

int FindSegmentIndexBySessionRatio(
    const ReadingSession& Session,
    const MaidWhisper::Domain::TtsSynthesisOptions& Options,
    double Ratio)
{
    if (Session.Segments.empty())
    {
        return -1;
    }

    qint64 SessionDurationMs = 0;
    for (const MaidWhisper::Domain::ReadingSegment& Segment : Session.Segments)
    {
        SessionDurationMs += MaidWhisper::Services::SegmentDurationEstimator::ResolveDurationMs(Segment, Options);
    }

    if (SessionDurationMs <= 0)
    {
        return 0;
    }

    const double ClampedRatio = std::clamp(Ratio, 0.0, 1.0);
    const qint64 TargetMs = static_cast<qint64>(static_cast<double>(SessionDurationMs) * ClampedRatio);
    qint64       AccumulatedMs = 0;

    for (const MaidWhisper::Domain::ReadingSegment& Segment : Session.Segments)
    {
        const qint64 SegmentDurationMs =
            MaidWhisper::Services::SegmentDurationEstimator::ResolveDurationMs(Segment, Options);
        const qint64 SegmentEndMs      = AccumulatedMs + SegmentDurationMs;
        const bool   bIsLastSegment    = Segment.Index == static_cast<int>(Session.Segments.size()) - 1;
        if (TargetMs <= SegmentEndMs || bIsLastSegment)
        {
            return Segment.Index;
        }

        AccumulatedMs = SegmentEndMs;
    }

    return static_cast<int>(Session.Segments.size()) - 1;
}

void ConnectControllerToUi(
    ReadingSessionController& Controller,
    AppStatusCenter&          StatusCenter,
    FloatControlPanel&        ControlPanel,
    LyricsWidget&             Lyrics,
    SettingsWindow&           Settings,
    SettingsRepository&       Repository,
    SettingsData&             RuntimeSettings,
    ReadingSelectionCoordinator& SelectionCoordinator,
    const std::function<bool()>& TryStartPendingCapturedInput,
    const std::function<void()>& SchedulePanelStatePersist)
{
    QObject::connect(
        &Controller,
        &ReadingSessionController::SessionCreated,
        &ControlPanel,
        [&ControlPanel, &Lyrics, &RuntimeSettings](const ReadingSession& Session)
    {
        const bool bWasLyricsVisible = Lyrics.isVisible();
        std::vector<QString> LyricsSegments;
        LyricsSegments.reserve(Session.Segments.size());

        for (const MaidWhisper::Domain::ReadingSegment& Segment : Session.Segments)
        {
            LyricsSegments.push_back(Segment.Text);
        }

        Lyrics.SetSegments(LyricsSegments);
        Lyrics.SetHighlightedSegment(0);
        ControlPanel.ResetProgress();

        if (RuntimeSettings.General.bAutoShowLyricsOnReading || bWasLyricsVisible)
        {
            if (!bWasLyricsVisible)
            {
                Lyrics.ShowNearPoint(BuildPanelSidePosition(ControlPanel));
            }
            ControlPanel.SetLyricsVisible(true);
            return;
        }

        ControlPanel.SetLyricsVisible(false);
    });

    QObject::connect(
        &Controller,
        &ReadingSessionController::PlaybackStatusChanged,
        &ControlPanel,
        [&ControlPanel](PlaybackStatus Status)
    {
        ControlPanel.SetPlaybackStatus(Status);
        if (Status == PlaybackStatus::Idle)
        {
            ControlPanel.ResetProgress();
        }
    });

    QObject::connect(
        &Controller,
        &ReadingSessionController::CurrentSegmentChanged,
        &Lyrics,
        [&Lyrics](const QString& /*SegmentId*/, int SegmentIndex, const QString& /*Text*/)
    {
        Lyrics.SetHighlightedSegment(SegmentIndex);
    });

    QObject::connect(
        &Controller,
        &ReadingSessionController::SessionPlaybackPositionChanged,
        &ControlPanel,
        [&ControlPanel](qint64 PositionMs, qint64 DurationMs)
    {
        ControlPanel.SetProgress(PositionMs, DurationMs);
    });
    QObject::connect(
        &Controller,
        &ReadingSessionController::SessionProgressJumpRequested,
        &ControlPanel,
        &FloatControlPanel::AllowNextProgressJump);

    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::PlayPauseRequested,
        &Controller,
        [&Controller, &StatusCenter, TryStartPendingCapturedInput]()
    {
        if (TryStartPendingCapturedInput())
        {
            return;
        }

        const PlaybackStatus Status = Controller.GetSession().Status;
        if (Status == PlaybackStatus::Playing)
        {
            Controller.Pause();
            return;
        }

        if (Status == PlaybackStatus::Paused)
        {
            Controller.Resume();
            return;
        }

        if (Status == PlaybackStatus::Completed)
        {
            Controller.Replay();
            return;
        }

        if (Status == PlaybackStatus::Idle || Status == PlaybackStatus::Failed)
        {
            StatusCenter.UpsertStatus(BuildAppStatusItem(
                QStringLiteral("reading.session.current"),
                AppStatusScope::Reading,
                AppStatusLevel::Warning,
                QStringLiteral("Select text and press the hotkey to start reading."),
                true,
                false));
        }
    });

    QObject::connect(&ControlPanel, &FloatControlPanel::RewindRequested, &Controller, [&Controller]()
    {
        Controller.SeekToPreviousSegment();
    });

    QObject::connect(&ControlPanel, &FloatControlPanel::ForwardRequested, &Controller, [&Controller]()
    {
        Controller.SeekToNextSegment();
    });

    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::ProgressPreviewRequested,
        &Lyrics,
        [&Controller, &Lyrics](double Ratio)
    {
        const int PreviewSegmentIndex = FindSegmentIndexBySessionRatio(
            Controller.GetSession(),
            Controller.GetSynthesisOptions(),
            Ratio);
        if (PreviewSegmentIndex < 0)
        {
            return;
        }

        Lyrics.SetHighlightedSegment(PreviewSegmentIndex);
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::ProgressSeekRequested,
        &Controller,
        &ReadingSessionController::SeekSessionToRatio);
    QObject::connect(
        &Lyrics,
        &LyricsWidget::SegmentJumpRequested,
        &Controller,
        &ReadingSessionController::SeekToSegment);
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::PlaybackRateChanged,
        &Controller,
        &ReadingSessionController::SetPlaybackRate);
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::VolumeChanged,
        &Controller,
        &ReadingSessionController::SetVolume);
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::MutedChanged,
        &Controller,
        &ReadingSessionController::SetMuted);
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::SynthesisOptionsChanged,
        &Controller,
        [&Controller, &RuntimeSettings, &SelectionCoordinator](const MaidWhisper::Domain::TtsSynthesisOptions& Options)
    {
        MaidWhisper::Domain::TtsSynthesisOptions RuntimeOptions = Controller.GetSynthesisOptions();
        RuntimeOptions.BackendApiUrl = RuntimeSettings.General.BackendApiUrl;
        RuntimeOptions.PlaybackRate = Options.PlaybackRate;
        SelectionCoordinator.UpdateImmediatePlaybackRate(RuntimeOptions.PlaybackRate);
        Controller.SetPlaybackRate(RuntimeOptions.PlaybackRate);
        Controller.UpdateSynthesisOptions(RuntimeOptions);
        qDebug() << "TTS playback rate updated:" << RuntimeOptions.PlaybackRate;
    });

    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::CharacterSelectionChanged,
        &ControlPanel,
        [SchedulePanelStatePersist](const QString& /*CharacterId*/)
    {
        SchedulePanelStatePersist();
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::LanguageSelectionChanged,
        &ControlPanel,
        [SchedulePanelStatePersist](const QString& /*LanguageCode*/)
    {
        SchedulePanelStatePersist();
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::ToneSelectionChanged,
        &ControlPanel,
        [SchedulePanelStatePersist](const QString& /*ToneId*/)
    {
        SchedulePanelStatePersist();
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::SplitModeChanged,
        &ControlPanel,
        [SchedulePanelStatePersist](SegmentationLevel /*Level*/, const QString& /*ModeId*/)
    {
        SchedulePanelStatePersist();
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::PlaybackRateChanged,
        &ControlPanel,
        [SchedulePanelStatePersist](double /*PlaybackRate*/)
    {
        SchedulePanelStatePersist();
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::VolumeChanged,
        &ControlPanel,
        [SchedulePanelStatePersist](double /*Volume*/)
    {
        SchedulePanelStatePersist();
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::MutedChanged,
        &ControlPanel,
        [SchedulePanelStatePersist](bool /*bMuted*/)
    {
        SchedulePanelStatePersist();
    });

    QObject::connect(&ControlPanel, &FloatControlPanel::LyricsToggled, &Lyrics, [&ControlPanel, &Lyrics]()
    {
        if (Lyrics.isVisible())
        {
            Lyrics.hide();
            ControlPanel.SetLyricsVisible(false);
            return;
        }

        Lyrics.ShowNearPoint(BuildPanelSidePosition(ControlPanel));
        ControlPanel.SetLyricsVisible(true);
    });

    QObject::connect(&ControlPanel, &FloatControlPanel::SettingsRequested, &Settings, [&Settings, &Repository, &ControlPanel]()
    {
        if (!Settings.isVisible())
        {
            Settings.SetSettingsData(Repository.LoadOrDefault(SettingsRepository::LoadProductDefaults()));
        }

        Settings.ShowNearPoint(BuildPanelSidePosition(ControlPanel));
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::RetryCurrentSegmentRequested,
        &Controller,
        &ReadingSessionController::RetryCurrentSegment);
}
}

int main(int Argc, char* Argv[])
{
    QApplication App(Argc, Argv);
    App.setQuitOnLastWindowClosed(false);
    QCoreApplication::setOrganizationName(QStringLiteral("MaidWhisper"));
    QCoreApplication::setApplicationName(QStringLiteral("MaidWhisper"));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(MaidWhisper::BuildConfig::VERSION));
    App.setWindowIcon(QIcon(QStringLiteral(":/icons/MaidWhisperIcon.ico")));
    ApplicationRestartService::WaitForPreviousInstanceExit(QCoreApplication::arguments());

    SettingsRepository Repository;
    SettingsData InitialSettings = Repository.LoadOrDefault(SettingsRepository::LoadProductDefaults());
    const QString SettingsLoadWarning = Repository.GetLastError();
    if (Repository.TryApplyPendingGptSovitsProvision(InitialSettings))
    {
        if (!Repository.Save(InitialSettings))
        {
            qWarning() << "GPT-SoVITS provision settings save warning:" << Repository.GetLastError();
        }
        else if (!Repository.MarkGptSovitsProvisionApplied())
        {
            qWarning() << "GPT-SoVITS provision applied marker warning:" << Repository.GetLastError();
        }
        else
        {
            qDebug() << "GPT-SoVITS provision settings imported.";
        }
    }
    else if (!Repository.GetLastError().isEmpty())
    {
        qWarning() << "GPT-SoVITS provision import warning:" << Repository.GetLastError();
    }
    InitialSettings.General.TtsBackendMode = NormalizeTtsBackendMode(InitialSettings.General.TtsBackendMode);
    ApplicationTranslator Translator;
    if (!Translator.Install(App, InitialSettings.General.InterfaceLanguage))
    {
        qWarning() << "Interface translation load warning:" << Translator.GetLastError();
    }
    qDebug() << "Settings file:" << Repository.GetFilePath();
    if (!SettingsLoadWarning.isEmpty())
    {
        qWarning() << "Settings load warning:" << SettingsLoadWarning;
    }

    ReadingSessionController Controller(
        CreateTtsClient(InitialSettings.General.TtsBackendMode),
        CreatePlaybackService(InitialSettings.General.TtsBackendMode));
    Controller.SetSegmentRecoveryPolicy(
        InitialSettings.Reading.MaxTtsRetryCount,
        InitialSettings.Reading.bAutoSkipFailedSegments);
    Controller.SetPreloadPolicy(
        InitialSettings.Reading.InitialPreloadCount,
        InitialSettings.Reading.MidReadPrefetchCount);
    ConnectReadingControllerDebugBindings(Controller);
    AppStatusCenter StatusCenter;
    ConnectReadingControllerStatusBindings(Controller, StatusCenter);
    SettingsData RuntimeSettings = InitialSettings;
    AudioCacheManager GeneratedAudioCache(MaidWhisper::Core::RuntimePaths::BuildGeneratedAudioCachePath());
    QString AudioCacheDirectoryError;
    if (!GeneratedAudioCache.EnsureCacheDirectories(&AudioCacheDirectoryError))
    {
        StatusCenter.AppendLog(
            AppStatusScope::Settings,
            AppStatusLevel::Warning,
            AudioCacheDirectoryError,
            QStringLiteral("cache"));
    }
    WindowsStartupManager StartupManager;
    if (!StartupManager.Apply(RuntimeSettings.System.bStartWithWindows))
    {
        StatusCenter.AppendLog(
            AppStatusScope::System,
            AppStatusLevel::Warning,
            QStringLiteral("Failed to apply Windows startup registration: %1").arg(StartupManager.GetLastError()),
            QStringLiteral("startup"));
    }
    StatusCenter.UpsertStatus(BuildAppStatusItem(
        QStringLiteral("tts.backend.mode"),
        AppStatusScope::Tts,
        AppStatusLevel::Ready,
        QStringLiteral("TTS backend: %1").arg(TtsBackendModeToDisplayName(InitialSettings.General.TtsBackendMode)),
        false,
        true));

    BackendHealthChecker HealthChecker;
    ConnectBackendHealthStatusBindings(HealthChecker, StatusCenter);
    BackendModelValidator ModelValidator;
    LlmTextPreprocessor LlmPreprocessor;
    GptSovitsProcessManager GptSovitsManager;
    ConnectGptSovitsProcessStatusBindings(GptSovitsManager, StatusCenter);
    BackendServerProcessManager BackendServerManager;
    auto ReadingFlow = std::make_shared<ReadingFlowCoordinator>();
    ReadingImportCoordinator ReadingImport(StatusCenter, *ReadingFlow);
    ReadingBackendPreflightCoordinator BackendPreflight(
        Controller,
        *ReadingFlow,
        HealthChecker,
        ModelValidator,
        GptSovitsManager,
        BackendServerManager,
        StatusCenter,
        RuntimeSettings,
        [&RuntimeSettings]()
    {
        return bIsHttpBackendMode(RuntimeSettings);
    });
    ConnectBackendServerProcessStatusBindings(
        BackendServerManager,
        HealthChecker,
        StatusCenter,
        [&BackendPreflight](int RequestId)
    {
        BackendPreflight.TrackPendingBackendHealthRequest(RequestId);
    });
    auto SelectionCoordinator = std::make_shared<ReadingSelectionCoordinator>();
    ReadingFlow->SetBackendStartupInProgress(
        bIsHttpBackendMode(InitialSettings)
        && (InitialSettings.General.bAutoStartBackendServer || bShouldWaitForGptSovitsStartup(InitialSettings)));

    QObject::connect(
        &GptSovitsManager,
        &GptSovitsProcessManager::ServerStarting,
        &GptSovitsManager,
        [&BackendPreflight](const QString& /*ApiUrl*/, const QString& /*CommandLine*/)
    {
        BackendPreflight.HandleGptSovitsServerStarting();
    });
    QObject::connect(
        &GptSovitsManager,
        &GptSovitsProcessManager::ServerReady,
        &BackendServerManager,
        [&BackendPreflight](const QString& /*ApiUrl*/)
    {
        BackendPreflight.HandleGptSovitsServerReady();
    });
    QObject::connect(
        &GptSovitsManager,
        &GptSovitsProcessManager::ServerReadinessFailed,
        &GptSovitsManager,
        [&BackendPreflight](const QString& ApiUrl, const QString& Message)
    {
        BackendPreflight.HandleGptSovitsServerReadinessFailed(ApiUrl, Message);
    });
    QObject::connect(
        &GptSovitsManager,
        &GptSovitsProcessManager::ServerFailed,
        &GptSovitsManager,
        [&BackendPreflight](const QString& ApiUrl, const QString& Message)
    {
        BackendPreflight.HandleGptSovitsServerFailed(ApiUrl, Message);
    });
    QObject::connect(
        &BackendServerManager,
        &BackendServerProcessManager::ServerStarting,
        &BackendServerManager,
        [&BackendPreflight](const QString& /*BackendApiUrl*/, const QString& /*CommandLine*/)
    {
        BackendPreflight.HandleBackendServerStarting();
    });
    QObject::connect(
        &BackendServerManager,
        &BackendServerProcessManager::ServerFailed,
        &BackendServerManager,
        [&BackendPreflight](const QString& BackendApiUrl, const QString& Message)
    {
        BackendPreflight.HandleBackendServerFailed(BackendApiUrl, Message);
    });
    QObject::connect(
        &Controller,
        &ReadingSessionController::PlaybackStatusChanged,
        &GptSovitsManager,
        [&GptSovitsManager](PlaybackStatus Status)
    {
        GptSovitsManager.SetReadingActive(
            Status == PlaybackStatus::Buffering
            || Status == PlaybackStatus::Playing
            || Status == PlaybackStatus::Paused);
    });
    QObject::connect(
        &App,
        &QCoreApplication::aboutToQuit,
        &GptSovitsManager,
        [&GptSovitsManager, &BackendServerManager]()
    {
        GptSovitsManager.Stop();
        BackendServerManager.Stop();
    });

    GptSovitsManager.ApplySettings(InitialSettings);
    if (!bShouldWaitForGptSovitsStartup(InitialSettings))
    {
        BackendServerManager.ApplySettings(InitialSettings);
    }

    ModelLibraryRepository ModelRepository;
    std::vector<MaidWhisper::Domain::CharacterLibraryEntry> ModelEntries = InitializeModelLibraryDemo(ModelRepository);

    SettingsWindow Window;
    Window.SetSettingsData(InitialSettings);
    Window.SetLogEvents(StatusCenter.GetLogEvents());
    auto RefreshSettingsAudioCacheInfo = [&Window, &GeneratedAudioCache]()
    {
        Window.SetAudioCacheInfo(
            GeneratedAudioCache.GetCachePath(),
            GeneratedAudioCache.CalculateCacheSizeBytes());
    };
    auto ClearGeneratedAudioCache = [&GeneratedAudioCache, &Window, &StatusCenter](const QString& ContextId)
    {
        Window.SetAudioCacheStatus(QStringLiteral("Clearing generated audio cache..."), QStringLiteral("loading"));
        const AudioCacheClearResult Result = GeneratedAudioCache.ClearGeneratedAudioCache();
        Window.SetAudioCacheInfo(
            GeneratedAudioCache.GetCachePath(),
            GeneratedAudioCache.CalculateCacheSizeBytes());
        Window.SetAudioCacheStatus(
            Result.Message,
            Result.bSucceeded ? QStringLiteral("ready") : QStringLiteral("error"));
        StatusCenter.AppendLog(
            AppStatusScope::Settings,
            Result.bSucceeded ? AppStatusLevel::Ready : AppStatusLevel::Error,
            Result.Message,
            ContextId);
    };
    RefreshSettingsAudioCacheInfo();
    QObject::connect(
        &Window,
        &SettingsWindow::RestartRequested,
        &App,
        [&App, &StatusCenter]()
    {
        if (ApplicationRestartService::Restart(App))
        {
            return;
        }

        StatusCenter.AppendLog(
            AppStatusScope::System,
            AppStatusLevel::Error,
            ApplicationRestartService::GetLastError(),
            QStringLiteral("restart"));
    });

    FloatControlPanel ControlPanel;
    LyricsWidget Lyrics;
    Lyrics.SetFontSize(RuntimeSettings.General.LyricsFontSize);
    ControlPanel.RestorePanelState(RuntimeSettings.PanelState);
    const MaidWhisper::Domain::PanelStateSettings RestoredPanelState = ControlPanel.GetPanelState();
    Controller.SetPlaybackRate(RestoredPanelState.PlaybackRate);
    Controller.SetVolume(RestoredPanelState.Volume);
    Controller.SetMuted(RestoredPanelState.bMuted);
    ControlPanel.SetAlwaysOnTop(RuntimeSettings.System.bAlwaysOnTop);
    Lyrics.SetAlwaysOnTop(RuntimeSettings.System.bAlwaysOnTop);
    QObject::connect(&ControlPanel, &FloatControlPanel::SettingsRequested, &Window, [RefreshSettingsAudioCacheInfo, &Window]()
    {
        RefreshSettingsAudioCacheInfo();
        Window.SetAudioCacheStatus(QStringLiteral("Ready"), QStringLiteral("ready"));
    });
    QTimer PanelStatePersistTimer;
    PanelStatePersistTimer.setSingleShot(true);
    PanelStatePersistTimer.setInterval(300);
    auto PersistRuntimePanelState =
        [&Repository, &RuntimeSettings, &StatusCenter]()
    {
        if (Repository.Save(RuntimeSettings))
        {
            return;
        }

        StatusCenter.AppendLog(
            AppStatusScope::Settings,
            AppStatusLevel::Warning,
            QStringLiteral("Failed to persist panel state: %1").arg(Repository.GetLastError()),
            QStringLiteral("settings"));
    };
    auto SchedulePanelStatePersist =
        [&ControlPanel, &RuntimeSettings, &PanelStatePersistTimer]()
    {
        RuntimeSettings.PanelState = ControlPanel.GetPanelState();
        PanelStatePersistTimer.start();
    };
    QObject::connect(
        &PanelStatePersistTimer,
        &QTimer::timeout,
        &App,
        PersistRuntimePanelState);
    QObject::connect(
        &Lyrics,
        &LyricsWidget::FontSizeChanged,
        &App,
        [&RuntimeSettings, &PanelStatePersistTimer](int FontSize)
    {
        RuntimeSettings.General.LyricsFontSize = FontSize;
        PanelStatePersistTimer.start();
    });
    QObject::connect(
        &App,
        &QCoreApplication::aboutToQuit,
        &App,
        [&ControlPanel, &RuntimeSettings, &PanelStatePersistTimer, PersistRuntimePanelState]()
    {
        PanelStatePersistTimer.stop();
        RuntimeSettings.PanelState = ControlPanel.GetPanelState();
        PersistRuntimePanelState();
    });
    SystemTrayController TrayController;
    if (!TrayController.bIsAvailable())
    {
        StatusCenter.AppendLog(
            AppStatusScope::System,
            AppStatusLevel::Warning,
            QStringLiteral("System tray is unavailable; use the global hotkey to reopen the control panel."),
            QStringLiteral("tray"));
    }
    auto RefreshTrayGptSovitsStatus =
        [&TrayController, &GptSovitsManager]()
    {
        TrayController.SetGptSovitsStatus(
            GptSovitsManager.GetRuntimeStatusLabel(),
            GptSovitsManager.bCanStart(),
            GptSovitsManager.bCanStop());
    };
    RefreshTrayGptSovitsStatus();
    QObject::connect(
        &GptSovitsManager,
        &GptSovitsProcessManager::RuntimeStateChanged,
        &TrayController,
        RefreshTrayGptSovitsStatus);
    QObject::connect(
        &TrayController,
        &SystemTrayController::LoadGptSovitsRequested,
        &GptSovitsManager,
        [&GptSovitsManager, &StatusCenter]()
    {
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Manual GPT-SoVITS load requested from tray."),
            QStringLiteral("tray"));
        if (GptSovitsManager.EnsureReadyForReading())
        {
            StatusCenter.AppendLog(
                AppStatusScope::Backend,
                AppStatusLevel::Ready,
                QStringLiteral("GPT-SoVITS is already ready."),
                QStringLiteral("tray"));
        }
    });
    QObject::connect(
        &TrayController,
        &SystemTrayController::ReleaseGptSovitsRequested,
        &GptSovitsManager,
        [&GptSovitsManager, &StatusCenter]()
    {
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Manual GPT-SoVITS release requested from tray."),
            QStringLiteral("tray"));
        GptSovitsManager.Stop();
    });
    ConnectStatusPresentationBindings(
        StatusCenter,
        ControlPanel,
        [&ControlPanel](const MaidWhisper::Domain::AppStatusSnapshot& Snapshot)
    {
        ControlPanel.SetAppStatus(Snapshot);
    },
        Window,
        [&Window](const MaidWhisper::Domain::AppLogEvent& Event)
    {
        Window.AppendLogEvent(Event);
    });
    ControlPanel.SetLyricsVisible(false);
    QObject::connect(
        &TrayController,
        &SystemTrayController::ShowControlPanelRequested,
        &ControlPanel,
        [&ControlPanel]()
    {
        if (ControlPanel.isVisible())
        {
            ControlPanel.BringToFront();
            return;
        }

        ControlPanel.ShowNearPoint(QCursor::pos());
    });
    QObject::connect(
        &TrayController,
        &SystemTrayController::SettingsRequested,
        &Window,
        [&Window, &Repository, &ControlPanel, RefreshSettingsAudioCacheInfo]()
    {
        if (!Window.isVisible())
        {
            Window.SetSettingsData(Repository.LoadOrDefault(SettingsRepository::LoadProductDefaults()));
        }
        RefreshSettingsAudioCacheInfo();
        Window.SetAudioCacheStatus(QStringLiteral("Ready"), QStringLiteral("ready"));

        const QPoint SettingsPosition = ControlPanel.isVisible()
            ? BuildPanelSidePosition(ControlPanel)
            : QCursor::pos();
        Window.ShowNearPoint(SettingsPosition);
    });
    QObject::connect(
        &TrayController,
        &SystemTrayController::QuitRequested,
        &App,
        [&App, &Controller, &StatusCenter, &ControlPanel, &Lyrics, &LlmPreprocessor, ReadingFlow]()
    {
        ReadingFlow->ClearPendingLlmPreprocessRequestId();
        LlmPreprocessor.CancelAll();
        ResetReadingFlowState(
            Controller,
            StatusCenter,
            ControlPanel,
            Lyrics,
            *ReadingFlow,
            QStringLiteral("Application exit requested from system tray"),
            true);
        ReadingFlow->Clear();
        App.quit();
    });

    HotkeyManager GlobalHotkeyManager;
    const GlobalHotkeyDefinition InitialHotkeyDefinition = BuildGlobalHotkeyDefinition(InitialSettings.General.Hotkey);
    auto CurrentHotkeyDefinition = std::make_shared<GlobalHotkeyDefinition>(InitialHotkeyDefinition);
    auto BuildDisplayedRuntimeSelection =
        [&ControlPanel, &RuntimeSettings]()
    {
        MaidWhisper::Domain::TtsSynthesisOptions Options = ControlPanel.GetCurrentSynthesisOptions();
        Options.BackendApiUrl = RuntimeSettings.General.BackendApiUrl;
        return Options;
    };
    auto AcceptDisplayedSelection =
        [&Controller, &ControlPanel, &StatusCenter, ReadingFlow, SelectionCoordinator, BuildDisplayedRuntimeSelection]()
    {
        const MaidWhisper::Domain::TtsSynthesisOptions Options = BuildDisplayedRuntimeSelection();
        const SegmentationLevel Level = ControlPanel.GetCurrentSegmentationLevel();
        SelectionCoordinator->AcceptDraftSelection(Options, Level);
        Controller.SetPlaybackRate(Options.PlaybackRate);
        Controller.UpdateSynthesisOptions(Options);
        ReadingFlow->SetCurrentSegmentationLevel(Level);
        StatusCenter.ClearStatus(QStringLiteral("reading.selection.pending"));
    };
    auto RefreshPendingSelectionStatus =
        [&StatusCenter, SelectionCoordinator]()
    {
        if (!SelectionCoordinator->bHasPendingSelection())
        {
            StatusCenter.ClearStatus(QStringLiteral("reading.selection.pending"));
            return;
        }

        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("reading.selection.pending"),
            AppStatusScope::Reading,
            AppStatusLevel::Warning,
            QCoreApplication::translate("Main", "Reading options changed. Press refresh to apply."),
            true,
            false,
            AppStatusAction::ApplyPendingSelection));
    };
    auto StartPreparedReading =
        [&BackendPreflight, ReadingFlow](const QString& Text)
    {
        const QString PreparedText = Text.trimmed();
        if (PreparedText.isEmpty())
        {
            return;
        }

        ReadingFlow->UpdateCurrentReadingText(PreparedText);
        BackendPreflight.TryStartReadingSession(
            PreparedText,
            ReadingFlow->GetCurrentSegmentationLevel());
    };
    ReadingTextPreprocessCoordinator TextPreprocess(
        StatusCenter,
        *ReadingFlow,
        LlmPreprocessor,
        RuntimeSettings,
        ReadingTextPreprocessUiBindings {
            [&ControlPanel](const QString& Text, const QString& Strategy)
            {
                return ControlPanel.ApplyTextLanguageHint(Text, Strategy);
            },
            AcceptDisplayedSelection,
            [&ControlPanel]()
            {
                return ControlPanel.GetCurrentLanguageCode();
            },
            [&ControlPanel](const QString& LanguageCode)
            {
                return ControlPanel.bCurrentCharacterHasCompleteLanguage(LanguageCode);
            },
            [&ControlPanel]()
            {
                return ControlPanel.GetCurrentCharacterPersonality();
            },
        },
        StartPreparedReading);
    QObject::connect(
        &LlmPreprocessor,
        &LlmTextPreprocessor::TextPreprocessCompleted,
        &LlmPreprocessor,
        [&TextPreprocess](const LlmTextPreprocessResult& Result)
    {
        TextPreprocess.HandleTextPreprocessCompleted(Result);
    });
    QObject::connect(
        &Window,
        &SettingsWindow::ClearAudioCacheRequested,
        &Window,
        [&Controller, &StatusCenter, &ControlPanel, &Lyrics, &TextPreprocess, ReadingFlow, ClearGeneratedAudioCache]()
    {
        TextPreprocess.CancelPendingWork();
        ResetReadingFlowState(
            Controller,
            StatusCenter,
            ControlPanel,
            Lyrics,
            *ReadingFlow,
            QStringLiteral("Audio cache cleared from Settings"),
            true);
        ReadingFlow->Clear();
        ClearGeneratedAudioCache(QStringLiteral("cache.manual"));
    });
    auto StartReadingFromImportedText =
        [&Controller, &StatusCenter, &ControlPanel, &Lyrics, &TextPreprocess, ReadingFlow](
            const QString& Text,
            const QString& ResetReason,
            bool bShouldHideLyrics,
            const QString& LanguageStrategy,
            bool bShouldCaptureSourceText = true,
            bool bShouldApplyLanguageHint = true)
    {
        const QString TrimmedText = Text.trimmed();
        if (TrimmedText.isEmpty())
        {
            return;
        }

        if (bShouldCaptureSourceText)
        {
            ReadingFlow->CaptureSourceText(TrimmedText);
        }

        ReadingFlow->ClearPendingCapturedInput();
        TextPreprocess.CancelPendingWork();
        ResetReadingFlowState(
            Controller,
            StatusCenter,
            ControlPanel,
            Lyrics,
            *ReadingFlow,
            ResetReason,
            bShouldHideLyrics);
        ReadingFlow->UpdateCurrentReadingText({});
        TextPreprocess.BeginImportedText(TrimmedText, LanguageStrategy, bShouldApplyLanguageHint);
    };
    GlobalHotkeyEventFilter HotkeyEventFilter(
        GlobalHotkeyId,
        [&StatusCenter, &ControlPanel, &RuntimeSettings, &ReadingImport, CurrentHotkeyDefinition, StartReadingFromImportedText]()
    {
        if (!ReadingImport.bTryBeginSelectedTextCapture())
        {
            return;
        }

        const QPoint PopupAnchorPosition = QCursor::pos();
        const bool   bControlPanelWasVisible = ControlPanel.isVisible();
        const QString LanguageStrategy = bControlPanelWasVisible
            ? RuntimeSettings.General.PanelTriggerLanguageStrategy
            : RuntimeSettings.General.BackgroundTriggerLanguageStrategy;
        const bool bShouldStageCapturedInput = ReadingImportCoordinator::bShouldStageHotkeyInput(
            bControlPanelWasVisible,
            RuntimeSettings.InputBehavior.bAutoStartReadingAfterHotkeyCapture);
        QTimer::singleShot(80, &ControlPanel, [&StatusCenter, &ControlPanel, &ReadingImport, CurrentHotkeyDefinition,
            StartReadingFromImportedText, PopupAnchorPosition, bControlPanelWasVisible, bShouldStageCapturedInput, LanguageStrategy]()
        {
            const auto ResetCaptureFlag = qScopeGuard([&ReadingImport]()
            {
                ReadingImport.EndSelectedTextCapture();
            });
            WaitForHotkeyRelease(*CurrentHotkeyDefinition);

            const QString CapturedText = ReadingImport.CaptureSelectedText();
            if (bControlPanelWasVisible)
            {
                ControlPanel.show();
            }
            else
            {
                ControlPanel.ShowNearPoint(PopupAnchorPosition);
            }
            ControlPanel.BringToFrontAndActivate();

            StatusCenter.AppendLog(
                AppStatusScope::System,
                AppStatusLevel::Ready,
                bControlPanelWasVisible
                    ? QStringLiteral("Global hotkey reused visible FloatControlPanel.")
                    : QStringLiteral("Global hotkey opened FloatControlPanel."),
                QStringLiteral("hotkey"));

            if (CapturedText.isEmpty())
            {
                return;
            }

            if (bShouldStageCapturedInput)
            {
                ControlPanel.ApplyTextLanguageHint(CapturedText, LanguageStrategy);
                ReadingImport.StageCapturedInput(CapturedText);
                return;
            }

            StartReadingFromImportedText(CapturedText, QStringLiteral("New selected text captured"), true, LanguageStrategy);
        });
    });
    App.installNativeEventFilter(&HotkeyEventFilter);

    if (GlobalHotkeyManager.bRegisterHotkey(
        GlobalHotkeyId,
        InitialHotkeyDefinition.Modifiers,
        InitialHotkeyDefinition.VirtualKey))
    {
        qDebug() << "Global hotkey registered:" << QString::fromStdWString(GlobalHotkeyManager.Describe());
        StatusCenter.AppendLog(
            AppStatusScope::System,
            AppStatusLevel::Ready,
            QStringLiteral("Global hotkey registered: %1").arg(QString::fromStdWString(GlobalHotkeyManager.Describe())),
            QStringLiteral("hotkey"));
    }
    else
    {
        const QString ErrorMessage = QString::fromStdWString(GlobalHotkeyManager.GetLastErrorMessage()).simplified();
        qWarning() << "Global hotkey registration failed:" << InitialHotkeyDefinition.DisplayText << ErrorMessage;
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("system.hotkey"),
            AppStatusScope::System,
            AppStatusLevel::Warning,
            QStringLiteral("Hotkey unavailable: %1").arg(ErrorMessage),
            false,
            true));
    }

    QObject::connect(
        &HealthChecker,
        &BackendHealthChecker::BackendHealthStatusChanged,
        &HealthChecker,
        [&BackendPreflight](BackendAvailability Status)
    {
        BackendPreflight.HandleBackendHealthStatusChanged(Status);
    });
    QObject::connect(
        &HealthChecker,
        &BackendHealthChecker::BackendHealthChecked,
        &HealthChecker,
        [&BackendPreflight](const BackendHealthResult& Result)
    {
        BackendPreflight.HandleBackendHealthChecked(Result);
    });
    QObject::connect(
        &Window,
        &SettingsWindow::BackendHealthCheckRequested,
        &Window,
        [&HealthChecker, &StatusCenter](const QString& BackendApiUrl)
    {
        const QString NormalizedBackendApiUrl = BackendApiUrl.trimmed();
        HealthChecker.Check(NormalizedBackendApiUrl);
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("backend.health"),
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Checking backend from Settings..."),
            false,
            true));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Manual backend health check requested from Settings."),
            NormalizedBackendApiUrl);
    });
    QObject::connect(
        &HealthChecker,
        &BackendHealthChecker::BackendHealthChecked,
        &Window,
        [&Window](const BackendHealthResult& Result)
    {
        Window.SetBackendHealthStatus(Result);
    });

    QObject::connect(
        &ModelValidator,
        &BackendModelValidator::ModelValidationCompleted,
        &ModelValidator,
        [&BackendPreflight](
            int RequestId,
            bool bSucceeded,
            const QString& BackendApiUrl,
            int HttpStatusCode,
            const QString& Message)
    {
        BackendPreflight.HandleModelValidationCompleted(
            RequestId,
            bSucceeded,
            BackendApiUrl,
            HttpStatusCode,
            Message);
    });

    SettingsApplyCoordinator SettingsApply(
        Repository,
        Controller,
        *ReadingFlow,
        TextPreprocess,
        HealthChecker,
        GptSovitsManager,
        BackendServerManager,
        StatusCenter,
        StartupManager,
        RuntimeSettings,
        SettingsApplyBindings {
            NormalizeTtsBackendMode,
            TtsBackendModeToDisplayName,
            bIsHttpBackendMode,
            bShouldWaitForGptSovitsStartup,
            PrintSavedSettings,
            [&ControlPanel, &Lyrics, &Window](const SettingsData& Settings)
            {
                ControlPanel.SetAlwaysOnTop(Settings.System.bAlwaysOnTop);
                Lyrics.SetFontSize(Settings.General.LyricsFontSize);
                Lyrics.SetAlwaysOnTop(Settings.System.bAlwaysOnTop);
                Window.SetAlwaysOnTop(Settings.System.bAlwaysOnTop);
            },
            [&GlobalHotkeyManager, CurrentHotkeyDefinition](const QString& HotkeyText)
            {
                const GlobalHotkeyDefinition UpdatedHotkeyDefinition =
                    BuildGlobalHotkeyDefinition(HotkeyText);
                if (GlobalHotkeyManager.bRegisterHotkey(
                    GlobalHotkeyId,
                    UpdatedHotkeyDefinition.Modifiers,
                    UpdatedHotkeyDefinition.VirtualKey))
                {
                    *CurrentHotkeyDefinition = UpdatedHotkeyDefinition;
                    return SettingsHotkeyApplyResult {
                        true,
                        QString::fromStdWString(GlobalHotkeyManager.Describe()),
                        QString(),
                    };
                }

                return SettingsHotkeyApplyResult {
                    false,
                    QString(),
                    QString::fromStdWString(GlobalHotkeyManager.GetLastErrorMessage()).simplified(),
                };
            },
            [&Controller](const QString& BackendMode)
            {
                Controller.SetTtsClient(CreateTtsClient(BackendMode));
                Controller.SetPlaybackService(CreatePlaybackService(BackendMode));
            },
            [&ModelRepository, &ControlPanel, &Controller, &RuntimeSettings, ReadingFlow,
                SelectionCoordinator, BuildDisplayedRuntimeSelection, RefreshPendingSelectionStatus]()
            {
                std::vector<MaidWhisper::Domain::CharacterLibraryEntry> RefreshedEntries =
                    ModelRepository.ScanCharacters();
                ControlPanel.SetModelLibraryEntries(RefreshedEntries);
                SelectionCoordinator->UpdateDraftSelection(
                    BuildDisplayedRuntimeSelection(),
                    ControlPanel.GetCurrentSegmentationLevel());
                RefreshPendingSelectionStatus();
                if (SelectionCoordinator->bHasPendingSelection())
                {
                    return;
                }

                const MaidWhisper::Domain::TtsSynthesisOptions RefreshedOptions =
                    BuildDisplayedRuntimeSelection();
                const SegmentationLevel RefreshedLevel =
                    ControlPanel.GetCurrentSegmentationLevel();
                SelectionCoordinator->AcceptDraftSelection(RefreshedOptions, RefreshedLevel);
                Controller.SetPlaybackRate(RefreshedOptions.PlaybackRate);
                Controller.UpdateSynthesisOptions(RefreshedOptions);
                ReadingFlow->SetCurrentSegmentationLevel(RefreshedLevel);
            },
        });
    QObject::connect(
        &Window,
        &SettingsWindow::SettingsSaved,
        &Window,
        [&SettingsApply](const SettingsData& SavedData)
    {
        SettingsApply.Apply(SavedData);
    });
    if (!bShouldWaitForGptSovitsStartup(InitialSettings)
        && bIsHttpBackendMode(InitialSettings)
        && !InitialSettings.General.bAutoStartBackendServer)
    {
        QTimer::singleShot(0, &HealthChecker, [&HealthChecker, InitialSettings]()
        {
            HealthChecker.Check(InitialSettings.General.BackendApiUrl);
        });
    }

    auto TryStartPendingCapturedInput =
        [&RuntimeSettings, &ReadingImport, StartReadingFromImportedText]()
    {
        QString PendingText;
        if (!ReadingImport.TryConsumePendingCapturedInput(PendingText))
        {
            return false;
        }

        StartReadingFromImportedText(
            PendingText,
            QStringLiteral("Deferred hotkey capture started from play button"),
            true,
            QStringLiteral("none"));
        return true;
    };
    ConnectControllerToUi(
        Controller,
        StatusCenter,
        ControlPanel,
        Lyrics,
        Window,
        Repository,
        RuntimeSettings,
        *SelectionCoordinator,
        TryStartPendingCapturedInput,
        SchedulePanelStatePersist);
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::SynthesisSelectionChangeRequested,
        &ControlPanel,
        [&ControlPanel, SelectionCoordinator, BuildDisplayedRuntimeSelection, RefreshPendingSelectionStatus](
            ReadingSelectionChange /*Change*/,
            const MaidWhisper::Domain::TtsSynthesisOptions& /*Options*/)
    {
        SelectionCoordinator->UpdateDraftSelection(
            BuildDisplayedRuntimeSelection(),
            ControlPanel.GetCurrentSegmentationLevel());
        RefreshPendingSelectionStatus();
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::ApplyPendingSelectionRequested,
        &ControlPanel,
        [&Controller, &BackendPreflight, &GptSovitsManager, &StatusCenter, &RuntimeSettings, &ControlPanel, &Lyrics,
            ReadingFlow, SelectionCoordinator, StartReadingFromImportedText]()
    {
        const QString CapturedSourceLanguageCode = RuntimeSettings.AiOptimize.bTranslationEnabled
            ? MaidWhisper::Parser::TextLanguageScorer::ScoreText(ReadingFlow->GetCapturedSourceText()).PrimaryLanguageCode
            : QString();
        const QString DraftLanguageCode = SelectionCoordinator->GetDraftSelection().SynthesisOptions.LanguageCode;
        const bool bTranslationPreprocessRequired =
            MaidWhisper::App::ReadingTextPreprocessPolicy::bRequiresTranslationPreprocess(
                RuntimeSettings.AiOptimize.bTranslationEnabled,
                CapturedSourceLanguageCode,
                DraftLanguageCode);
        const std::optional<MaidWhisper::App::ReadingSelectionApplyResult> Result =
            SelectionCoordinator->ApplyDraftSelection(
                RuntimeSettings.AiOptimize.bPersonaEnabled,
                RuntimeSettings.AiOptimize.bTranslationEnabled,
                bTranslationPreprocessRequired);
        StatusCenter.ClearStatus(QStringLiteral("reading.selection.pending"));
        if (!Result.has_value())
        {
            return;
        }

        Controller.UpdateSynthesisOptions(Result->Selection.SynthesisOptions);
        Controller.SetPlaybackRate(Result->Selection.SynthesisOptions.PlaybackRate);
        ReadingFlow->SetCurrentSegmentationLevel(Result->Selection.SegmentationLevel);

        if (Result->Restart.Level == ReadingRestartLevel::Ai)
        {
            const QString CapturedSourceText = ReadingFlow->GetCapturedSourceText();
            if (CapturedSourceText.trimmed().isEmpty())
            {
                StatusCenter.AppendLog(
                    AppStatusScope::Reading,
                    AppStatusLevel::Warning,
                    QStringLiteral("Pending reading selection needs AI preprocessing, but no captured source text is available."),
                    QStringLiteral("reading-restart"));
                return;
            }

            StatusCenter.AppendLog(
                AppStatusScope::Reading,
                AppStatusLevel::Loading,
                QStringLiteral("Pending reading selection applied; restarting from captured source text."),
                QStringLiteral("reading-restart"));
            const bool bShouldCaptureSourceText = false;
            const bool bShouldDetectSourceTextLanguage = true;
            StartReadingFromImportedText(
                CapturedSourceText,
                QStringLiteral("Applied AI-sensitive reading selection"),
                false,
                QStringLiteral("none"),
                bShouldCaptureSourceText,
                bShouldDetectSourceTextLanguage);
            return;
        }

        const QString CurrentReadingText = ReadingFlow->GetCurrentReadingText();
        if (CurrentReadingText.trimmed().isEmpty())
        {
            StatusCenter.AppendLog(
                AppStatusScope::Reading,
                AppStatusLevel::Ready,
                QStringLiteral("Pending reading selection applied without restarting because no active text exists."),
                QStringLiteral("reading-restart"));
            return;
        }

        if (Result->Restart.Level == ReadingRestartLevel::Segment)
        {
            ResetReadingFlowState(
                Controller,
                StatusCenter,
                ControlPanel,
                Lyrics,
                *ReadingFlow,
                QStringLiteral("Applied segmentation selection"),
                false);
            StatusCenter.UpsertStatus(BuildAppStatusItem(
                QStringLiteral("reading.session.current"),
                AppStatusScope::Reading,
                AppStatusLevel::Loading,
                QStringLiteral("Re-segmenting text..."),
                true,
                false));
            StatusCenter.AppendLog(
                AppStatusScope::Reading,
                AppStatusLevel::Loading,
                QStringLiteral("Pending reading selection applied; restarting segmentation."),
                QStringLiteral("reading-restart"));
            BackendPreflight.TryStartReadingSession(
                CurrentReadingText,
                Result->Selection.SegmentationLevel);
            return;
        }

        if (!GptSovitsManager.EnsureReadyForReading())
        {
            StatusCenter.AppendLog(
                AppStatusScope::Backend,
                AppStatusLevel::Loading,
                QStringLiteral("Pending synthesis restart is waking managed GPT-SoVITS runtime first."),
                QStringLiteral("gpt-sovits"));
            BackendPreflight.TryStartReadingSession(
                CurrentReadingText,
                Result->Selection.SegmentationLevel);
            return;
        }

        Controller.RestartSynthesis(Result->Restart.Position);
        StatusCenter.AppendLog(
            AppStatusScope::Reading,
            AppStatusLevel::Ready,
            Result->Restart.Position == ReadingRestartPosition::FromBeginning
                ? QStringLiteral("Pending reading selection applied; restarting audio generation from the beginning.")
                : QStringLiteral("Pending reading selection applied; restarting audio generation from the current segment."),
            QStringLiteral("reading-restart"));
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::ContinueReadingRequested,
        &ControlPanel,
        [&TextPreprocess]()
    {
        TextPreprocess.ContinuePendingLanguageMismatch();
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::RetryBackendRequested,
        &ControlPanel,
        [&BackendPreflight]()
    {
        BackendPreflight.RetryBackend();
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::ClipboardImportRequested,
        &ControlPanel,
        [&ControlPanel, &RuntimeSettings, &ReadingImport, StartReadingFromImportedText]()
    {
        ControlPanel.show();
        ControlPanel.BringToFront();

        const QString ClipboardText = ReadingImport.ReadClipboardText();
        if (ClipboardText.isEmpty())
        {
            return;
        }

        StartReadingFromImportedText(
            ClipboardText,
            QStringLiteral("Clipboard text imported"),
            false,
            RuntimeSettings.General.PanelTriggerLanguageStrategy);
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::SplitModeChanged,
        &ControlPanel,
        [&ControlPanel, SelectionCoordinator, BuildDisplayedRuntimeSelection, RefreshPendingSelectionStatus](
            SegmentationLevel /*Level*/,
            const QString& /*ModeId*/)
    {
        SelectionCoordinator->UpdateDraftSelection(
            BuildDisplayedRuntimeSelection(),
            ControlPanel.GetCurrentSegmentationLevel());
        RefreshPendingSelectionStatus();
    });
    QObject::connect(
        &ControlPanel,
        &FloatControlPanel::PanelClosed,
        &ControlPanel,
        [&App, &Controller, &StatusCenter, &ControlPanel, &Lyrics, &TextPreprocess, &RuntimeSettings, ReadingFlow, ClearGeneratedAudioCache]()
    {
        TextPreprocess.CancelPendingWork();
        ResetReadingFlowState(
            Controller,
            StatusCenter,
            ControlPanel,
            Lyrics,
            *ReadingFlow,
            QStringLiteral("FloatControlPanel closed"),
            true);
        ReadingFlow->Clear();
        if (RuntimeSettings.Data.bClearCacheWhenFloatingPanelCloses)
        {
            ClearGeneratedAudioCache(QStringLiteral("cache.panel.close"));
        }
        if (!RuntimeSettings.System.bMinimizeToTrayOnClose)
        {
            App.quit();
            return;
        }

        StatusCenter.AppendLog(
            AppStatusScope::System,
            AppStatusLevel::Ready,
            QStringLiteral("FloatControlPanel closed; MaidWhisper remains available from the system tray and global hotkey."),
            QStringLiteral("tray"));
    });
    ControlPanel.SetModelLibraryEntries(ModelEntries);
    AcceptDisplayedSelection();

    GitHubReleaseUpdateChecker StartupReleaseUpdateChecker;
    int StartupReleaseUpdateRequestId = 0;
    QObject::connect(
        &StartupReleaseUpdateChecker,
        &GitHubReleaseUpdateChecker::UpdateCheckCompleted,
        &App,
        [&StartupReleaseUpdateRequestId, &RuntimeSettings, &Repository, &StatusCenter, &Window](
            const GitHubReleaseUpdateResult& Result)
    {
        if (Result.RequestId != StartupReleaseUpdateRequestId)
        {
            return;
        }

        StartupReleaseUpdateRequestId = 0;
        if (Result.Status == GitHubReleaseUpdateStatus::Failed)
        {
            StatusCenter.AppendDebugLog(
                AppStatusLevel::Warning,
                QStringLiteral("Automatic update check failed: %1").arg(Result.Message),
                QStringLiteral("update"));
            return;
        }

        if (Result.Status == GitHubReleaseUpdateStatus::UpToDate)
        {
            StatusCenter.AppendDebugLog(
                AppStatusLevel::Ready,
                QStringLiteral("Automatic update check completed; app is up to date."),
                QStringLiteral("update"));
            return;
        }

        if (bShouldSuppressAutomaticUpdatePrompt(RuntimeSettings, Result))
        {
            StatusCenter.AppendDebugLog(
                AppStatusLevel::Ready,
                QStringLiteral("Automatic update prompt suppressed by user preference."),
                QStringLiteral("update"));
            return;
        }

        ShowAutomaticUpdatePrompt(&Window, Repository, RuntimeSettings, StatusCenter, Result);
    });
    QTimer::singleShot(2500, &StartupReleaseUpdateChecker, [&StartupReleaseUpdateChecker, &StartupReleaseUpdateRequestId, &RuntimeSettings]()
    {
        if (RuntimeSettings.Update.bDoNotPromptForUpdates || StartupReleaseUpdateRequestId != 0)
        {
            return;
        }

        StartupReleaseUpdateRequestId =
            StartupReleaseUpdateChecker.CheckLatestRelease(QCoreApplication::applicationVersion());
    });

    const QString StartupHotkeyText = GlobalHotkeyManager.GetId() != 0
        ? QString::fromStdWString(GlobalHotkeyManager.Describe())
        : InitialHotkeyDefinition.DisplayText;
    qDebug() << "MaidWhisper client is running in background."
             << "Press" << StartupHotkeyText
             << "to open the floating control panel.";

    return App.exec();
}
