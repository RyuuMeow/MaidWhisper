#pragma once

#include "domain/backend/backend_status.h"
#include "parser/text/text_segmenter.h"

#include <QString>

#include <functional>

namespace MaidWhisper::Domain
{
struct SettingsData;
}

namespace MaidWhisper::Services
{
class AppStatusCenter;
class BackendHealthChecker;
class BackendModelValidator;
class BackendServerProcessManager;
class GptSovitsProcessManager;
}

namespace MaidWhisper::App
{
class ReadingFlowCoordinator;
class ReadingSessionController;

class ReadingBackendPreflightCoordinator final
{
public:
    ReadingBackendPreflightCoordinator(
        ReadingSessionController&                 Controller,
        ReadingFlowCoordinator&                   ReadingFlow,
        Services::BackendHealthChecker&           HealthChecker,
        Services::BackendModelValidator&          ModelValidator,
        Services::GptSovitsProcessManager&        GptSovitsManager,
        Services::BackendServerProcessManager&    BackendServerManager,
        Services::AppStatusCenter&                StatusCenter,
        const Domain::SettingsData&               RuntimeSettings,
        std::function<bool()>                     IsHttpBackendMode);

    bool TryStartReadingSession(const QString& Text, Parser::SegmentationLevel Level);
    void TrackPendingBackendHealthRequest(int RequestId);
    void RetryBackend();

    void HandleGptSovitsServerStarting();
    void HandleGptSovitsServerReady();
    void HandleGptSovitsServerReadinessFailed(const QString& ApiUrl, const QString& Message);
    void HandleGptSovitsServerFailed(const QString& ApiUrl, const QString& Message);
    void HandleBackendServerStarting();
    void HandleBackendServerFailed(const QString& BackendApiUrl, const QString& Message);
    void HandleBackendHealthStatusChanged(Domain::BackendAvailability Status);
    void HandleBackendHealthChecked(const Domain::BackendHealthResult& Result);
    void HandleModelValidationCompleted(
        int            RequestId,
        bool           bSucceeded,
        const QString& BackendApiUrl,
        int            HttpStatusCode,
        const QString& Message);

private:
    static QString NormalizeBackendApiUrl(const QString& BackendApiUrl);
    void StartModelValidation(const QString& Text, Parser::SegmentationLevel Level, const QString& BackendApiUrl);
    void CancelPendingReadingForBackendFailure(
        const QString& ApiUrl,
        const QString& StatusMessage,
        const QString& LogMessage);

    ReadingSessionController&              Controller;
    ReadingFlowCoordinator&                ReadingFlow;
    Services::BackendHealthChecker&        HealthChecker;
    Services::BackendModelValidator&       ModelValidator;
    Services::GptSovitsProcessManager&     GptSovitsManager;
    Services::BackendServerProcessManager& BackendServerManager;
    Services::AppStatusCenter&             StatusCenter;
    const Domain::SettingsData&            RuntimeSettings;
    std::function<bool()>                   IsHttpBackendMode;
};
}
