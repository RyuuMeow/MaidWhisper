#include "app/reading/reading_backend_preflight_coordinator.h"

#include "app/reading/reading_flow_coordinator.h"
#include "app/reading/reading_session_controller.h"
#include "domain/settings/settings_data.h"
#include "domain/status/app_status.h"
#include "services/backend/backend_health_checker.h"
#include "services/backend/backend_model_validator.h"
#include "services/backend/backend_server_process_manager.h"
#include "services/backend/gpt_sovits_process_manager.h"
#include "services/status/app_status_center.h"

#include <utility>

namespace MaidWhisper::App
{
namespace
{
using Domain::AppStatusAction;
using Domain::AppStatusItem;
using Domain::AppStatusLevel;
using Domain::AppStatusScope;
using Domain::BackendAvailability;

AppStatusItem BuildStatusItem(
    const QString& StatusId,
    AppStatusScope Scope,
    AppStatusLevel Level,
    const QString& Message,
    bool           bPersistent = false)
{
    AppStatusItem Item;
    Item.StatusId    = StatusId;
    Item.Scope       = Scope;
    Item.Level       = Level;
    Item.Message     = Message;
    Item.bPrimary    = true;
    Item.bPersistent = bPersistent;
    if (Level == AppStatusLevel::Error
        && (StatusId == QStringLiteral("reading.backend.preflight")
            || StatusId == QStringLiteral("backend.health")))
    {
        Item.Action = AppStatusAction::RetryBackend;
    }
    return Item;
}
}

ReadingBackendPreflightCoordinator::ReadingBackendPreflightCoordinator(
    ReadingSessionController&              InController,
    ReadingFlowCoordinator&                InReadingFlow,
    Services::BackendHealthChecker&        InHealthChecker,
    Services::BackendModelValidator&       InModelValidator,
    Services::GptSovitsProcessManager&     InGptSovitsManager,
    Services::BackendServerProcessManager& InBackendServerManager,
    Services::AppStatusCenter&             InStatusCenter,
    const Domain::SettingsData&            InRuntimeSettings,
    std::function<bool()>                  InIsHttpBackendMode)
    : Controller(InController)
    , ReadingFlow(InReadingFlow)
    , HealthChecker(InHealthChecker)
    , ModelValidator(InModelValidator)
    , GptSovitsManager(InGptSovitsManager)
    , BackendServerManager(InBackendServerManager)
    , StatusCenter(InStatusCenter)
    , RuntimeSettings(InRuntimeSettings)
    , IsHttpBackendMode(std::move(InIsHttpBackendMode))
{
}

bool ReadingBackendPreflightCoordinator::TryStartReadingSession(
    const QString&             Text,
    Parser::SegmentationLevel  Level)
{
    const QString TrimmedText = Text.trimmed();
    if (TrimmedText.isEmpty())
    {
        StatusCenter.UpsertStatus(BuildStatusItem(
            QStringLiteral("reading.session.current"),
            AppStatusScope::Reading,
            AppStatusLevel::Warning,
            QStringLiteral("No captured text to play.")));
        return false;
    }

    if (!IsHttpBackendMode || !IsHttpBackendMode())
    {
        ReadingFlow.CancelPendingReadingStart();
        Controller.StartFromText(TrimmedText, Level);
        return true;
    }

    const QString BackendApiUrl = NormalizeBackendApiUrl(RuntimeSettings.General.BackendApiUrl);
    if (!GptSovitsManager.EnsureReadyForReading())
    {
        ReadingFlow.QueuePendingReadingStart(TrimmedText, Level);
        ReadingFlow.ClearPendingBackendHealthRequestId();
        ReadingFlow.ClearPendingModelValidationRequestId();
        ReadingFlow.SetBackendStartupInProgress(true);
        StatusCenter.UpsertStatus(BuildStatusItem(
            QStringLiteral("reading.backend.preflight"),
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Waking GPT-SoVITS before reading...")));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Reading start is waiting for managed GPT-SoVITS runtime readiness."),
            BackendApiUrl);
        return false;
    }

    if (ReadingFlow.GetLastBackendHealthResult().Status == BackendAvailability::Available)
    {
        StartModelValidation(TrimmedText, Level, BackendApiUrl);
        return false;
    }

    ReadingFlow.QueuePendingReadingStart(TrimmedText, Level);
    ReadingFlow.ClearPendingModelValidationRequestId();
    if (ReadingFlow.bIsBackendStartupInProgress())
    {
        ReadingFlow.SetPendingBackendHealthRequestId(HealthChecker.Check(BackendApiUrl));
        StatusCenter.UpsertStatus(BuildStatusItem(
            QStringLiteral("reading.backend.preflight"),
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Checking voice backend readiness...")));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Reading start is checking backend startup readiness."),
            BackendApiUrl);
        return false;
    }

    if (ReadingFlow.GetLastBackendHealthResult().Status == BackendAvailability::Checking
        || ReadingFlow.GetLastBackendHealthResult().Status == BackendAvailability::Unknown)
    {
        StatusCenter.UpsertStatus(BuildStatusItem(
            QStringLiteral("reading.backend.preflight"),
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Checking backend before reading...")));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Reading start is waiting for backend health check."),
            BackendApiUrl);
        ReadingFlow.SetPendingBackendHealthRequestId(HealthChecker.Check(BackendApiUrl));
        return false;
    }

    const QString Message = ReadingFlow.GetLastBackendHealthResult().Message.trimmed().isEmpty()
        ? QStringLiteral("Backend unavailable")
        : ReadingFlow.GetLastBackendHealthResult().Message.trimmed();
    StatusCenter.UpsertStatus(BuildStatusItem(
        QStringLiteral("reading.backend.preflight"),
        AppStatusScope::Backend,
        AppStatusLevel::Error,
        QStringLiteral("Cannot start reading: backend unavailable. %1").arg(Message)));
    StatusCenter.AppendLog(
        AppStatusScope::Backend,
        AppStatusLevel::Error,
        QStringLiteral("Reading start blocked because backend is unavailable: %1").arg(Message),
        BackendApiUrl);
    ReadingFlow.ClearPendingBackendHealthRequestId();
    return false;
}

void ReadingBackendPreflightCoordinator::TrackPendingBackendHealthRequest(int RequestId)
{
    if (ReadingFlow.bHasPendingReadingStart())
    {
        ReadingFlow.SetPendingBackendHealthRequestId(RequestId);
    }
}

void ReadingBackendPreflightCoordinator::RetryBackend()
{
    if (!IsHttpBackendMode || !IsHttpBackendMode())
    {
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Warning,
            QStringLiteral("Backend retry ignored because HTTP backend mode is not active."),
            QStringLiteral("backend-retry"));
        return;
    }

    const QString BackendApiUrl    = NormalizeBackendApiUrl(RuntimeSettings.General.BackendApiUrl);
    const bool    bHasPendingReading = ReadingFlow.bHasPendingReadingStart();
    const QString StatusId = bHasPendingReading
        ? QStringLiteral("reading.backend.preflight")
        : QStringLiteral("backend.health");
    const int RequestId = HealthChecker.Check(BackendApiUrl);
    TrackPendingBackendHealthRequest(RequestId);
    StatusCenter.UpsertStatus(BuildStatusItem(
        StatusId,
        AppStatusScope::Backend,
        AppStatusLevel::Loading,
        bHasPendingReading
            ? QStringLiteral("Rechecking backend before reading...")
            : QStringLiteral("Rechecking backend..."),
        true));
    StatusCenter.AppendLog(
        AppStatusScope::Backend,
        AppStatusLevel::Loading,
        bHasPendingReading
            ? QStringLiteral("Retrying backend health check for pending reading.")
            : QStringLiteral("Retrying backend health check."),
        BackendApiUrl);
}

void ReadingBackendPreflightCoordinator::HandleGptSovitsServerStarting()
{
    ReadingFlow.SetBackendStartupInProgress(true);
}

void ReadingBackendPreflightCoordinator::HandleGptSovitsServerReady()
{
    if (!IsHttpBackendMode || !IsHttpBackendMode())
    {
        ReadingFlow.SetBackendStartupInProgress(false);
        return;
    }

    if (RuntimeSettings.General.bAutoStartBackendServer)
    {
        const bool bBackendWasRunning = BackendServerManager.bIsRunning();
        BackendServerManager.ApplySettings(RuntimeSettings);
        if (!bBackendWasRunning)
        {
            return;
        }
    }

    ReadingFlow.SetBackendStartupInProgress(false);
    if (ReadingFlow.bHasPendingReadingStart())
    {
        TryStartReadingSession(
            ReadingFlow.GetPendingReadingText(),
            ReadingFlow.GetPendingReadingLevel());
        return;
    }

    HealthChecker.Check(RuntimeSettings.General.BackendApiUrl);
}

void ReadingBackendPreflightCoordinator::HandleGptSovitsServerReadinessFailed(
    const QString& ApiUrl,
    const QString& Message)
{
    CancelPendingReadingForBackendFailure(
        ApiUrl,
        QStringLiteral("Cannot start reading: GPT-SoVITS unavailable. %1").arg(Message),
        QStringLiteral("Pending reading start cancelled because GPT-SoVITS is unavailable: %1").arg(Message));
}

void ReadingBackendPreflightCoordinator::HandleGptSovitsServerFailed(
    const QString& ApiUrl,
    const QString& Message)
{
    CancelPendingReadingForBackendFailure(
        ApiUrl,
        QStringLiteral("Cannot start reading: GPT-SoVITS launch failed. %1").arg(Message),
        QStringLiteral("Pending reading start cancelled because GPT-SoVITS launch failed: %1").arg(Message));
}

void ReadingBackendPreflightCoordinator::HandleBackendServerStarting()
{
    ReadingFlow.SetBackendStartupInProgress(true);
}

void ReadingBackendPreflightCoordinator::HandleBackendServerFailed(
    const QString& BackendApiUrl,
    const QString& Message)
{
    CancelPendingReadingForBackendFailure(
        BackendApiUrl,
        QStringLiteral("Cannot start reading: local server failed. %1").arg(Message),
        QStringLiteral("Pending reading start cancelled because local server failed: %1").arg(Message));
}

void ReadingBackendPreflightCoordinator::HandleBackendHealthStatusChanged(Domain::BackendAvailability Status)
{
    ReadingFlow.UpdateBackendHealthStatus(Status);
}

void ReadingBackendPreflightCoordinator::HandleBackendHealthChecked(const Domain::BackendHealthResult& Result)
{
    ReadingFlow.SetLastBackendHealthResult(Result);
    ReadingFlow.SetBackendStartupInProgress(false);
    if (Result.Status == BackendAvailability::Available)
    {
        StatusCenter.ClearStatus(QStringLiteral("reading.backend.preflight"));
        StatusCenter.ClearStatus(QStringLiteral("backend.server.process"));
    }

    if (!ReadingFlow.bHasPendingReadingStart())
    {
        return;
    }

    if (!ReadingFlow.bIsExpectedBackendHealthRequest(Result.RequestId))
    {
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Ignoring stale backend health result. request=%1 pending=%2")
                .arg(Result.RequestId)
                .arg(ReadingFlow.GetPendingBackendHealthRequestId()),
            Result.BackendApiUrl);
        return;
    }

    if (Result.Status != BackendAvailability::Available)
    {
        ReadingFlow.SetBackendStartupInProgress(false);
        ReadingFlow.ClearPendingBackendHealthRequestId();
        StatusCenter.UpsertStatus(BuildStatusItem(
            QStringLiteral("reading.backend.preflight"),
            AppStatusScope::Backend,
            AppStatusLevel::Error,
            QStringLiteral("Cannot start reading: backend unavailable. %1").arg(Result.Message)));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Error,
            QStringLiteral("Pending reading start is still waiting because backend is unavailable: %1").arg(Result.Message),
            Result.BackendApiUrl);
        return;
    }

    StatusCenter.ClearStatus(QStringLiteral("reading.backend.preflight"));
    ReadingFlow.ClearPendingBackendHealthRequestId();
    StatusCenter.AppendLog(
        AppStatusScope::Backend,
        AppStatusLevel::Ready,
        QStringLiteral("Backend preflight passed. Starting pending reading session."),
        Result.BackendApiUrl);
    TryStartReadingSession(
        ReadingFlow.GetPendingReadingText(),
        ReadingFlow.GetPendingReadingLevel());
}

void ReadingBackendPreflightCoordinator::HandleModelValidationCompleted(
    int            RequestId,
    bool           bSucceeded,
    const QString& BackendApiUrl,
    int            HttpStatusCode,
    const QString& Message)
{
    if (!ReadingFlow.bHasPendingReadingStart())
    {
        return;
    }

    if (!ReadingFlow.bIsExpectedModelValidationRequest(RequestId))
    {
        StatusCenter.AppendLog(
            AppStatusScope::ModelLibrary,
            AppStatusLevel::Loading,
            QStringLiteral("Ignoring stale model validation result. request=%1 pending=%2")
                .arg(RequestId)
                .arg(ReadingFlow.GetPendingModelValidationRequestId()),
            BackendApiUrl);
        return;
    }

    ReadingFlow.ClearPendingModelValidationRequestId();
    if (!bSucceeded)
    {
        ReadingFlow.CancelPendingReadingStart();
        const QString ErrorMessage = Message.trimmed().isEmpty()
            ? QStringLiteral("Model validation failed.")
            : Message.trimmed();
        StatusCenter.UpsertStatus(BuildStatusItem(
            QStringLiteral("reading.model.preflight"),
            AppStatusScope::ModelLibrary,
            AppStatusLevel::Error,
            QStringLiteral("Cannot start reading: %1").arg(ErrorMessage)));
        StatusCenter.AppendLog(
            AppStatusScope::ModelLibrary,
            AppStatusLevel::Error,
            QStringLiteral("Reading start blocked by model validation. status=%1 message=%2")
                .arg(HttpStatusCode)
                .arg(ErrorMessage),
            BackendApiUrl);
        return;
    }

    StatusCenter.ClearStatus(QStringLiteral("reading.model.preflight"));
    StatusCenter.AppendLog(
        AppStatusScope::ModelLibrary,
        AppStatusLevel::Ready,
        QStringLiteral("Model validation passed before reading start."),
        BackendApiUrl);
    const QString TextToStart = ReadingFlow.GetPendingReadingText();
    const Parser::SegmentationLevel LevelToStart = ReadingFlow.GetPendingReadingLevel();
    ReadingFlow.CancelPendingReadingStart();
    Controller.StartFromText(TextToStart, LevelToStart);
}

QString ReadingBackendPreflightCoordinator::NormalizeBackendApiUrl(const QString& BackendApiUrl)
{
    return BackendApiUrl.trimmed();
}

void ReadingBackendPreflightCoordinator::StartModelValidation(
    const QString&            Text,
    Parser::SegmentationLevel Level,
    const QString&            BackendApiUrl)
{
    ReadingFlow.QueuePendingReadingStart(Text, Level);
    ReadingFlow.ClearPendingBackendHealthRequestId();

    Domain::TtsSynthesisOptions Options = Controller.GetSynthesisOptions();
    Options.BackendApiUrl = BackendApiUrl;
    ReadingFlow.SetPendingModelValidationRequestId(ModelValidator.Validate(Options));
    StatusCenter.UpsertStatus(BuildStatusItem(
        QStringLiteral("reading.model.preflight"),
        AppStatusScope::ModelLibrary,
        AppStatusLevel::Loading,
        QStringLiteral("Validating voice model assets...")));
    StatusCenter.AppendLog(
        AppStatusScope::ModelLibrary,
        AppStatusLevel::Loading,
        QStringLiteral("Reading start is validating model assets before synthesis."),
        BackendApiUrl);
}

void ReadingBackendPreflightCoordinator::CancelPendingReadingForBackendFailure(
    const QString& ApiUrl,
    const QString& StatusMessage,
    const QString& LogMessage)
{
    ReadingFlow.SetBackendStartupInProgress(false);
    if (!ReadingFlow.bHasPendingReadingStart())
    {
        return;
    }

    ReadingFlow.CancelPendingReadingStart();
    StatusCenter.UpsertStatus(BuildStatusItem(
        QStringLiteral("reading.backend.preflight"),
        AppStatusScope::Backend,
        AppStatusLevel::Error,
        StatusMessage));
    StatusCenter.AppendLog(
        AppStatusScope::Backend,
        AppStatusLevel::Error,
        LogMessage,
        ApiUrl);
}
}
