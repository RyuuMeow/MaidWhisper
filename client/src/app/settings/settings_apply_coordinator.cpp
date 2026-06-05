#include "app/settings/settings_apply_coordinator.h"

#include "app/reading/reading_flow_coordinator.h"
#include "app/reading/reading_session_controller.h"
#include "app/reading/reading_text_preprocess_coordinator.h"
#include "domain/status/app_status.h"
#include "services/backend/backend_health_checker.h"
#include "services/backend/backend_server_process_manager.h"
#include "services/backend/gpt_sovits_process_manager.h"
#include "services/settings/settings_repository.h"
#include "services/status/app_status_center.h"
#include "services/system/windows_startup_manager.h"

#include <QDebug>

#include <utility>

namespace MaidWhisper::App
{
using Domain::AppStatusItem;
using Domain::AppStatusLevel;
using Domain::AppStatusScope;

SettingsApplyCoordinator::SettingsApplyCoordinator(
    Services::SettingsRepository&          InRepository,
    ReadingSessionController&              InController,
    ReadingFlowCoordinator&                InReadingFlow,
    ReadingTextPreprocessCoordinator&      InTextPreprocess,
    Services::BackendHealthChecker&        InHealthChecker,
    Services::GptSovitsProcessManager&     InGptSovitsManager,
    Services::BackendServerProcessManager& InBackendServerManager,
    Services::AppStatusCenter&             InStatusCenter,
    Services::WindowsStartupManager&       InStartupManager,
    Domain::SettingsData&                  InRuntimeSettings,
    SettingsApplyBindings                  InBindings)
    : Repository(InRepository)
    , Controller(InController)
    , ReadingFlow(InReadingFlow)
    , TextPreprocess(InTextPreprocess)
    , HealthChecker(InHealthChecker)
    , GptSovitsManager(InGptSovitsManager)
    , BackendServerManager(InBackendServerManager)
    , StatusCenter(InStatusCenter)
    , StartupManager(InStartupManager)
    , RuntimeSettings(InRuntimeSettings)
    , Bindings(std::move(InBindings))
{
}

void SettingsApplyCoordinator::Apply(const Domain::SettingsData& SavedData)
{
    Domain::SettingsData NormalizedSavedData = SavedData;
    NormalizedSavedData.General.TtsBackendMode =
        NormalizeBackendMode(NormalizedSavedData.General.TtsBackendMode);
    NormalizedSavedData.General.LastSelectedCharacterId =
        RuntimeSettings.General.LastSelectedCharacterId;
    NormalizedSavedData.PanelState = RuntimeSettings.PanelState;

    if (Bindings.PrintSavedSettings)
    {
        Bindings.PrintSavedSettings(NormalizedSavedData);
    }

    if (Repository.Save(NormalizedSavedData))
    {
        qDebug() << "Settings persisted:" << Repository.GetFilePath();
    }
    else
    {
        qWarning() << "Settings save failed:" << Repository.GetLastError();
    }

    const QString PreviousBackendMode =
        NormalizeBackendMode(RuntimeSettings.General.TtsBackendMode);
    RuntimeSettings = NormalizedSavedData;

    ApplyWindowsStartup();
    if (Bindings.ApplyWindowSettings)
    {
        Bindings.ApplyWindowSettings(RuntimeSettings);
    }
    ApplyHotkey();

    Controller.SetSegmentRecoveryPolicy(
        RuntimeSettings.Reading.MaxTtsRetryCount,
        RuntimeSettings.Reading.bAutoSkipFailedSegments);
    Controller.SetPreloadPolicy(
        RuntimeSettings.Reading.InitialPreloadCount,
        RuntimeSettings.Reading.MidReadPrefetchCount);

    const QString CurrentBackendMode =
        NormalizeBackendMode(RuntimeSettings.General.TtsBackendMode);
    if (PreviousBackendMode != CurrentBackendMode)
    {
        StatusCenter.UpsertStatus(BuildStatusItem(
            QStringLiteral("tts.backend.mode"),
            AppStatusScope::Tts,
            AppStatusLevel::Loading,
            QStringLiteral("Switching TTS backend: %1 -> %2")
                .arg(GetBackendDisplayName(PreviousBackendMode))
                .arg(GetBackendDisplayName(CurrentBackendMode)),
            true));
        if (Bindings.SwitchTtsBackend)
        {
            Bindings.SwitchTtsBackend(CurrentBackendMode);
        }
    }

    StatusCenter.UpsertStatus(BuildStatusItem(
        QStringLiteral("tts.backend.mode"),
        AppStatusScope::Tts,
        AppStatusLevel::Ready,
        QStringLiteral("TTS backend: %1").arg(GetBackendDisplayName(CurrentBackendMode)),
        true));

    ReadingFlow.SetLastBackendHealthResult({});
    ReadingFlow.CancelPendingReadingStart();
    TextPreprocess.CancelPendingWork();
    ClearRuntimeStatuses();

    const bool bWaitForGptStartup = bShouldWaitForGptStartup(RuntimeSettings);
    ReadingFlow.SetBackendStartupInProgress(
        bIsHttpMode(RuntimeSettings)
        && (RuntimeSettings.General.bAutoStartBackendServer || bWaitForGptStartup));
    GptSovitsManager.ApplySettings(RuntimeSettings);
    if (!bWaitForGptStartup)
    {
        BackendServerManager.ApplySettings(RuntimeSettings);
        if (bIsHttpMode(RuntimeSettings) && !RuntimeSettings.General.bAutoStartBackendServer)
        {
            HealthChecker.Check(RuntimeSettings.General.BackendApiUrl);
        }
    }

    if (Bindings.RefreshModelLibraryAndSelection)
    {
        Bindings.RefreshModelLibraryAndSelection();
    }
}

AppStatusItem SettingsApplyCoordinator::BuildStatusItem(
    const QString&  StatusId,
    AppStatusScope  Scope,
    AppStatusLevel  Level,
    const QString&  Message,
    bool            bPersistent)
{
    AppStatusItem Item;
    Item.StatusId    = StatusId;
    Item.Scope       = Scope;
    Item.Level       = Level;
    Item.Message     = Message;
    Item.bPrimary    = false;
    Item.bPersistent = bPersistent;
    return Item;
}

QString SettingsApplyCoordinator::NormalizeBackendMode(const QString& BackendMode) const
{
    return Bindings.NormalizeTtsBackendMode
        ? Bindings.NormalizeTtsBackendMode(BackendMode)
        : BackendMode.trimmed().toLower();
}

QString SettingsApplyCoordinator::GetBackendDisplayName(const QString& BackendMode) const
{
    return Bindings.GetTtsBackendDisplayName
        ? Bindings.GetTtsBackendDisplayName(BackendMode)
        : NormalizeBackendMode(BackendMode);
}

bool SettingsApplyCoordinator::bIsHttpMode(const Domain::SettingsData& Settings) const
{
    return Bindings.bIsHttpBackendMode
        ? Bindings.bIsHttpBackendMode(Settings)
        : NormalizeBackendMode(Settings.General.TtsBackendMode) == QStringLiteral("http");
}

bool SettingsApplyCoordinator::bShouldWaitForGptStartup(const Domain::SettingsData& Settings) const
{
    return Bindings.bShouldWaitForGptSovitsStartup
        ? Bindings.bShouldWaitForGptSovitsStartup(Settings)
        : bIsHttpMode(Settings) && Settings.General.bAutoStartGptSovits;
}

void SettingsApplyCoordinator::ApplyWindowsStartup()
{
    if (!StartupManager.Apply(RuntimeSettings.System.bStartWithWindows))
    {
        StatusCenter.AppendLog(
            AppStatusScope::System,
            AppStatusLevel::Warning,
            QStringLiteral("Failed to apply Windows startup registration: %1").arg(StartupManager.GetLastError()),
            QStringLiteral("startup"));
        return;
    }

    StatusCenter.AppendLog(
        AppStatusScope::System,
        AppStatusLevel::Ready,
        RuntimeSettings.System.bStartWithWindows
            ? QStringLiteral("Windows startup registration enabled.")
            : QStringLiteral("Windows startup registration disabled."),
        QStringLiteral("startup"));
}

void SettingsApplyCoordinator::ApplyHotkey()
{
    if (!Bindings.ApplyGlobalHotkey)
    {
        return;
    }

    const SettingsHotkeyApplyResult Result =
        Bindings.ApplyGlobalHotkey(RuntimeSettings.General.Hotkey);
    if (Result.bSucceeded)
    {
        StatusCenter.ClearStatus(QStringLiteral("system.hotkey"));
        StatusCenter.AppendLog(
            AppStatusScope::System,
            AppStatusLevel::Ready,
            QStringLiteral("Global hotkey updated: %1").arg(Result.DisplayText),
            QStringLiteral("hotkey"));
        return;
    }

    StatusCenter.UpsertStatus(BuildStatusItem(
        QStringLiteral("system.hotkey"),
        AppStatusScope::System,
        AppStatusLevel::Warning,
        QStringLiteral("Hotkey unavailable: %1").arg(Result.ErrorMessage),
        true));
}

void SettingsApplyCoordinator::ClearRuntimeStatuses()
{
    StatusCenter.ClearStatus(QStringLiteral("backend.server.process"));
    StatusCenter.ClearStatus(QStringLiteral("reading.model.preflight"));
    StatusCenter.ClearStatus(QStringLiteral("reading.ai.optimize"));
    StatusCenter.ClearStatus(QStringLiteral("reading.ai.optimize.warning"));
    StatusCenter.ClearStatus(QStringLiteral("reading.ai.optimize.error"));
    StatusCenter.ClearStatus(QStringLiteral("gpt_sovits.server.process"));
}
}
