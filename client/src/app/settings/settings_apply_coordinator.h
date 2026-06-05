#pragma once

#include "domain/settings/settings_data.h"
#include "domain/status/app_status.h"

#include <QString>

#include <functional>

namespace MaidWhisper::Services
{
class AppStatusCenter;
class BackendHealthChecker;
class BackendServerProcessManager;
class GptSovitsProcessManager;
class SettingsRepository;
class WindowsStartupManager;
}

namespace MaidWhisper::App
{
class ReadingFlowCoordinator;
class ReadingSessionController;
class ReadingTextPreprocessCoordinator;

struct SettingsHotkeyApplyResult
{
    bool    bSucceeded = false;
    QString DisplayText;
    QString ErrorMessage;
};

struct SettingsApplyBindings
{
    std::function<QString(const QString&)>               NormalizeTtsBackendMode;
    std::function<QString(const QString&)>               GetTtsBackendDisplayName;
    std::function<bool(const Domain::SettingsData&)>     bIsHttpBackendMode;
    std::function<bool(const Domain::SettingsData&)>     bShouldWaitForGptSovitsStartup;
    std::function<void(const Domain::SettingsData&)>     PrintSavedSettings;
    std::function<void(const Domain::SettingsData&)>     ApplyWindowSettings;
    std::function<SettingsHotkeyApplyResult(const QString&)> ApplyGlobalHotkey;
    std::function<void(const QString&)>                   SwitchTtsBackend;
    std::function<void()>                                 RefreshModelLibraryAndSelection;
};

class SettingsApplyCoordinator final
{
public:
    SettingsApplyCoordinator(
        Services::SettingsRepository&          Repository,
        ReadingSessionController&              Controller,
        ReadingFlowCoordinator&                ReadingFlow,
        ReadingTextPreprocessCoordinator&      TextPreprocess,
        Services::BackendHealthChecker&        HealthChecker,
        Services::GptSovitsProcessManager&     GptSovitsManager,
        Services::BackendServerProcessManager& BackendServerManager,
        Services::AppStatusCenter&             StatusCenter,
        Services::WindowsStartupManager&       StartupManager,
        Domain::SettingsData&                  RuntimeSettings,
        SettingsApplyBindings                  Bindings);

    void Apply(const Domain::SettingsData& SavedData);

private:
    static Domain::AppStatusItem BuildStatusItem(
        const QString&         StatusId,
        Domain::AppStatusScope Scope,
        Domain::AppStatusLevel Level,
        const QString&         Message,
        bool                   bPersistent = false);
    QString NormalizeBackendMode(const QString& BackendMode) const;
    QString GetBackendDisplayName(const QString& BackendMode) const;
    bool bIsHttpMode(const Domain::SettingsData& Settings) const;
    bool bShouldWaitForGptStartup(const Domain::SettingsData& Settings) const;
    void ApplyWindowsStartup();
    void ApplyHotkey();
    void ClearRuntimeStatuses();

    Services::SettingsRepository&          Repository;
    ReadingSessionController&              Controller;
    ReadingFlowCoordinator&                ReadingFlow;
    ReadingTextPreprocessCoordinator&      TextPreprocess;
    Services::BackendHealthChecker&        HealthChecker;
    Services::GptSovitsProcessManager&     GptSovitsManager;
    Services::BackendServerProcessManager& BackendServerManager;
    Services::AppStatusCenter&             StatusCenter;
    Services::WindowsStartupManager&       StartupManager;
    Domain::SettingsData&                  RuntimeSettings;
    SettingsApplyBindings                  Bindings;
};
}
