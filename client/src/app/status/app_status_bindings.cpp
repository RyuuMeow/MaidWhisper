#include "app/status/app_status_bindings.h"

#include "app/reading/reading_session_controller.h"
#include "core/config/build_config.h"
#include "domain/backend/backend_status.h"
#include "services/backend/backend_health_checker.h"
#include "services/backend/backend_server_process_manager.h"
#include "services/backend/gpt_sovits_process_manager.h"
#include "services/status/app_status_center.h"

#include <QDebug>
#include <QProcess>
#include <QTimer>

#include <memory>

namespace MaidWhisper::App
{
namespace
{
using Domain::AppStatusLevel;
using Domain::AppStatusScope;
using Domain::BackendAvailability;
using Domain::BackendHealthResult;

QString BackendAvailabilityToString(BackendAvailability Status)
{
    switch (Status)
    {
    case BackendAvailability::Unknown:
        return QStringLiteral("Unknown");
    case BackendAvailability::Checking:
        return QStringLiteral("Checking");
    case BackendAvailability::Available:
        return QStringLiteral("Available");
    case BackendAvailability::Unavailable:
        return QStringLiteral("Unavailable");
    }

    return QStringLiteral("Unknown");
}

AppStatusLevel BackendAvailabilityToAppStatusLevel(BackendAvailability Status)
{
    switch (Status)
    {
    case BackendAvailability::Checking:
        return AppStatusLevel::Loading;
    case BackendAvailability::Available:
        return AppStatusLevel::Ready;
    case BackendAvailability::Unavailable:
        return AppStatusLevel::Error;
    case BackendAvailability::Unknown:
        return AppStatusLevel::Warning;
    }

    return AppStatusLevel::Warning;
}

QString PlaybackStatusToString(Domain::PlaybackStatus Status)
{
    switch (Status)
    {
    case Domain::PlaybackStatus::Idle:
        return QStringLiteral("Idle");
    case Domain::PlaybackStatus::Capturing:
        return QStringLiteral("Capturing");
    case Domain::PlaybackStatus::Segmenting:
        return QStringLiteral("Segmenting");
    case Domain::PlaybackStatus::RequestingTts:
        return QStringLiteral("RequestingTts");
    case Domain::PlaybackStatus::Buffering:
        return QStringLiteral("Buffering");
    case Domain::PlaybackStatus::Playing:
        return QStringLiteral("Playing");
    case Domain::PlaybackStatus::Paused:
        return QStringLiteral("Paused");
    case Domain::PlaybackStatus::Completed:
        return QStringLiteral("Completed");
    case Domain::PlaybackStatus::Failed:
        return QStringLiteral("Failed");
    }

    return QStringLiteral("Unknown");
}

const Domain::ReadingSegment* FindSegmentById(const Domain::ReadingSession& Session, const QString& SegmentId)
{
    for (const Domain::ReadingSegment& Segment : Session.Segments)
    {
        if (Segment.SegmentId == SegmentId)
        {
            return &Segment;
        }
    }

    return nullptr;
}

QString FormatSegmentProgressMessage(
    const QString& Prefix,
    int            SegmentIndex,
    int            SegmentCount,
    const QString& Text)
{
    return QStringLiteral("%1 %2/%3: %4")
        .arg(Prefix)
        .arg(SegmentIndex + 1)
        .arg(SegmentCount)
        .arg(Text);
}

QString BuildSegmentContextId(const QString& SessionId, const QString& SegmentId)
{
    return QStringLiteral("%1/%2")
        .arg(SessionId.left(8), SegmentId);
}

QString BuildSegmentLifecycleMessage(
    const QString& Stage,
    int            SegmentIndex,
    int            SegmentCount,
    const QString& Text)
{
    return QStringLiteral("%1 segment %2/%3: %4")
        .arg(Stage)
        .arg(SegmentIndex + 1)
        .arg(SegmentCount)
        .arg(Text);
}

AppStatusLevel PlaybackStatusToAppStatusLevel(Domain::PlaybackStatus Status)
{
    switch (Status)
    {
    case Domain::PlaybackStatus::Idle:
    case Domain::PlaybackStatus::Completed:
        return AppStatusLevel::Ready;
    case Domain::PlaybackStatus::Paused:
    case Domain::PlaybackStatus::Buffering:
        return AppStatusLevel::Warning;
    case Domain::PlaybackStatus::Failed:
        return AppStatusLevel::Error;
    case Domain::PlaybackStatus::Capturing:
    case Domain::PlaybackStatus::Segmenting:
    case Domain::PlaybackStatus::RequestingTts:
    case Domain::PlaybackStatus::Playing:
        return AppStatusLevel::Loading;
    }

    return AppStatusLevel::Warning;
}

QString PlaybackStatusToAppStatusMessage(Domain::PlaybackStatus Status)
{
    switch (Status)
    {
    case Domain::PlaybackStatus::Idle:
        return QStringLiteral("Ready");
    case Domain::PlaybackStatus::Capturing:
        return QStringLiteral("Capturing selected text...");
    case Domain::PlaybackStatus::Segmenting:
        return QStringLiteral("Segmenting text...");
    case Domain::PlaybackStatus::RequestingTts:
        return QStringLiteral("Generating voice...");
    case Domain::PlaybackStatus::Buffering:
        return QStringLiteral("Synthesizing voice...");
    case Domain::PlaybackStatus::Playing:
        return QStringLiteral("Playing");
    case Domain::PlaybackStatus::Paused:
        return QStringLiteral("Paused");
    case Domain::PlaybackStatus::Completed:
        return QStringLiteral("Ready");
    case Domain::PlaybackStatus::Failed:
        return QStringLiteral("Reading failed");
    }

    return QStringLiteral("Unknown status");
}
}

Domain::AppStatusItem BuildAppStatusItem(
    const QString&                         StatusId,
    Domain::AppStatusScope                 Scope,
    Domain::AppStatusLevel                 Level,
    const QString&                         Message,
    bool                                   bPrimary,
    bool                                   bPersistent,
    std::optional<Domain::AppStatusAction> Action)
{
    Domain::AppStatusItem Item;
    Item.StatusId = StatusId;
    Item.Scope    = Scope;
    Item.Level    = Level;
    if (Action.has_value())
    {
        Item.Action = *Action;
    }
    else if (Level == AppStatusLevel::Warning && StatusId == QStringLiteral("reading.language.selection"))
    {
        Item.Action = Domain::AppStatusAction::ContinueReading;
    }
    else if (Level == AppStatusLevel::Error && StatusId == QStringLiteral("reading.session.current"))
    {
        Item.Action = Domain::AppStatusAction::RetryCurrentSegment;
    }
    else if (Level == AppStatusLevel::Error
        && (StatusId == QStringLiteral("reading.backend.preflight")
            || StatusId == QStringLiteral("backend.health")))
    {
        Item.Action = Domain::AppStatusAction::RetryBackend;
    }
    Item.Message     = Message;
    Item.bPrimary    = bPrimary;
    Item.bPersistent = bPersistent;
    return Item;
}

void ConnectBackendHealthStatusBindings(
    Services::BackendHealthChecker& HealthChecker,
    Services::AppStatusCenter&      StatusCenter)
{
    QObject::connect(
        &HealthChecker,
        &Services::BackendHealthChecker::BackendHealthStatusChanged,
        &StatusCenter,
        [&StatusCenter](BackendAvailability Status)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("backend.health"),
            AppStatusScope::Backend,
            BackendAvailabilityToAppStatusLevel(Status),
            Status == BackendAvailability::Checking ? QStringLiteral("Checking backend...") : BackendAvailabilityToString(Status),
            false,
            true));
    });

    QObject::connect(
        &HealthChecker,
        &Services::BackendHealthChecker::BackendHealthChecked,
        &HealthChecker,
        [](const BackendHealthResult& Result)
    {
        qDebug() << "Backend health:"
                 << BackendAvailabilityToString(Result.Status)
                 << Result.BackendApiUrl
                 << Result.HttpStatusCode
                 << Result.Message;
    });

    QObject::connect(
        &HealthChecker,
        &Services::BackendHealthChecker::BackendHealthChecked,
        &StatusCenter,
        [&StatusCenter](const BackendHealthResult& Result)
    {
        const QString Message = Result.Status == BackendAvailability::Available
            ? QStringLiteral("Backend ready")
            : QStringLiteral("Backend unavailable: %1").arg(Result.Message);

        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("backend.health"),
            AppStatusScope::Backend,
            BackendAvailabilityToAppStatusLevel(Result.Status),
            Message,
            false,
            true));
    });
}

void ConnectBackendServerProcessStatusBindings(
    Services::BackendServerProcessManager& ServerProcessManager,
    Services::BackendHealthChecker&        HealthChecker,
    Services::AppStatusCenter&             StatusCenter,
    const std::function<void(int)>&        HandleHealthRequestStarted)
{
    QObject::connect(
        &ServerProcessManager,
        &Services::BackendServerProcessManager::ServerStarting,
        &StatusCenter,
        [&StatusCenter](const QString& BackendApiUrl, const QString& CommandLine)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("backend.server.process"),
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Starting local MaidWhisper Server..."),
            false,
            true));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Starting local server: %1").arg(CommandLine),
            BackendApiUrl);
    });

    QObject::connect(
        &ServerProcessManager,
        &Services::BackendServerProcessManager::ServerStarted,
        &HealthChecker,
        [&StatusCenter, &HealthChecker, HandleHealthRequestStarted](const QString& BackendApiUrl, qint64 ProcessId)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("backend.server.process"),
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Local server started. Waiting for health check..."),
            false,
            true));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Ready,
            QStringLiteral("Local server process started. pid=%1").arg(ProcessId),
            BackendApiUrl);
        QTimer::singleShot(900, &HealthChecker, [&HealthChecker, BackendApiUrl, HandleHealthRequestStarted]()
        {
            const int RequestId = HealthChecker.Check(BackendApiUrl);
            if (HandleHealthRequestStarted)
            {
                HandleHealthRequestStarted(RequestId);
            }
        });
    });

    QObject::connect(
        &ServerProcessManager,
        &Services::BackendServerProcessManager::ServerOutput,
        &StatusCenter,
        [&StatusCenter](const QString& BackendApiUrl, const QString& Text)
    {
        if constexpr (!BuildConfig::IS_SHIPPING)
        {
            StatusCenter.AppendDebugLog(AppStatusLevel::Loading, Text, BackendApiUrl);
        }
    });

    QObject::connect(
        &ServerProcessManager,
        &Services::BackendServerProcessManager::ServerFailed,
        &StatusCenter,
        [&StatusCenter](const QString& BackendApiUrl, const QString& Message)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("backend.server.process"),
            AppStatusScope::Backend,
            AppStatusLevel::Error,
            QStringLiteral("Local server failed: %1").arg(Message),
            false,
            true));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Error,
            QStringLiteral("Local server failed: %1").arg(Message),
            BackendApiUrl);
    });

    QObject::connect(
        &ServerProcessManager,
        &Services::BackendServerProcessManager::ServerStopped,
        &StatusCenter,
        [&StatusCenter](const QString& BackendApiUrl, int ExitCode, QProcess::ExitStatus ExitStatus)
    {
        const bool bCrashed = ExitStatus == QProcess::CrashExit;
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("backend.server.process"),
            AppStatusScope::Backend,
            bCrashed ? AppStatusLevel::Error : AppStatusLevel::Warning,
            QStringLiteral("Local server stopped. exit=%1").arg(ExitCode),
            false,
            true));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            bCrashed ? AppStatusLevel::Error : AppStatusLevel::Warning,
            QStringLiteral("Local server stopped. exit=%1").arg(ExitCode),
            BackendApiUrl);
    });
}

void ConnectGptSovitsProcessStatusBindings(
    Services::GptSovitsProcessManager& GptSovitsManager,
    Services::AppStatusCenter&         StatusCenter)
{
    QObject::connect(
        &GptSovitsManager,
        &Services::GptSovitsProcessManager::ServerStarting,
        &StatusCenter,
        [&StatusCenter](const QString& ApiUrl, const QString& CommandLine)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("gpt_sovits.server.process"),
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Starting GPT-SoVITS..."),
            false,
            true));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Starting GPT-SoVITS: %1").arg(CommandLine),
            ApiUrl);
    });

    QObject::connect(
        &GptSovitsManager,
        &Services::GptSovitsProcessManager::ServerStarted,
        &StatusCenter,
        [&StatusCenter](const QString& ApiUrl, qint64 ProcessId)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("gpt_sovits.server.process"),
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("GPT-SoVITS process started. Waiting for API..."),
            false,
            true));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Ready,
            QStringLiteral("GPT-SoVITS process started. pid=%1").arg(ProcessId),
            ApiUrl);
    });

    QObject::connect(
        &GptSovitsManager,
        &Services::GptSovitsProcessManager::ServerReadinessChecking,
        &StatusCenter,
        [&StatusCenter](const QString& ApiUrl, int ElapsedMs)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("gpt_sovits.server.process"),
            AppStatusScope::Backend,
            AppStatusLevel::Loading,
            QStringLiteral("Waiting for GPT-SoVITS API... %1s").arg(ElapsedMs / 1000),
            false,
            true));
        Q_UNUSED(ApiUrl);
    });

    QObject::connect(
        &GptSovitsManager,
        &Services::GptSovitsProcessManager::ServerReady,
        &StatusCenter,
        [&StatusCenter](const QString& ApiUrl)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("gpt_sovits.server.process"),
            AppStatusScope::Backend,
            AppStatusLevel::Ready,
            QStringLiteral("GPT-SoVITS API ready"),
            false,
            true));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Ready,
            QStringLiteral("GPT-SoVITS API is ready."),
            ApiUrl);
    });

    QObject::connect(
        &GptSovitsManager,
        &Services::GptSovitsProcessManager::ServerReadinessFailed,
        &StatusCenter,
        [&StatusCenter](const QString& ApiUrl, const QString& Message)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("gpt_sovits.server.process"),
            AppStatusScope::Backend,
            AppStatusLevel::Error,
            Message,
            false,
            true));
        StatusCenter.AppendLog(AppStatusScope::Backend, AppStatusLevel::Error, Message, ApiUrl);
    });

    QObject::connect(
        &GptSovitsManager,
        &Services::GptSovitsProcessManager::ServerIdleReleaseScheduled,
        &StatusCenter,
        [&StatusCenter](const QString& ApiUrl, int TimeoutMinutes)
    {
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Ready,
            QStringLiteral("GPT-SoVITS idle release scheduled in %1 minute(s).").arg(TimeoutMinutes),
            ApiUrl);
    });

    QObject::connect(
        &GptSovitsManager,
        &Services::GptSovitsProcessManager::ServerIdleReleased,
        &StatusCenter,
        [&StatusCenter](const QString& ApiUrl)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("gpt_sovits.server.process"),
            AppStatusScope::Backend,
            AppStatusLevel::Ready,
            QStringLiteral("GPT-SoVITS released after idle timeout"),
            false,
            true));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Ready,
            QStringLiteral("Managed GPT-SoVITS runtime released after idle timeout."),
            ApiUrl);
    });

    QObject::connect(
        &GptSovitsManager,
        &Services::GptSovitsProcessManager::ServerOutput,
        &StatusCenter,
        [&StatusCenter](const QString& ApiUrl, const QString& Text)
    {
        const bool bLooksLikeFailure =
            Text.contains(QStringLiteral("Traceback"), Qt::CaseInsensitive) ||
            Text.contains(QStringLiteral("ERROR"), Qt::CaseInsensitive) ||
            Text.contains(QStringLiteral("Error"), Qt::CaseInsensitive) ||
            Text.contains(QStringLiteral("Exception"), Qt::CaseInsensitive) ||
            Text.contains(QStringLiteral("failed"), Qt::CaseInsensitive) ||
            Text.contains(QStringLiteral("not found"), Qt::CaseInsensitive) ||
            Text.contains(QStringLiteral("No module named"), Qt::CaseInsensitive) ||
            Text.contains(QStringLiteral("out of memory"), Qt::CaseInsensitive);
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            bLooksLikeFailure ? AppStatusLevel::Warning : AppStatusLevel::Ready,
            QStringLiteral("[GPT-SoVITS] %1").arg(Text),
            ApiUrl);
    });

    QObject::connect(
        &GptSovitsManager,
        &Services::GptSovitsProcessManager::ServerFailed,
        &StatusCenter,
        [&StatusCenter](const QString& ApiUrl, const QString& Message)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("gpt_sovits.server.process"),
            AppStatusScope::Backend,
            AppStatusLevel::Error,
            QStringLiteral("GPT-SoVITS launch failed: %1").arg(Message),
            false,
            true));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            AppStatusLevel::Error,
            QStringLiteral("GPT-SoVITS launch failed: %1").arg(Message),
            ApiUrl);
    });

    QObject::connect(
        &GptSovitsManager,
        &Services::GptSovitsProcessManager::ServerStopped,
        &StatusCenter,
        [&StatusCenter](const QString& ApiUrl, int ExitCode, QProcess::ExitStatus ExitStatus, const QString& LastOutput)
    {
        const bool bCrashed = ExitStatus == QProcess::CrashExit || ExitCode != 0;
        const QString BaseMessage = QStringLiteral("GPT-SoVITS stopped. exit=%1").arg(ExitCode);
        const QString Message = bCrashed && !LastOutput.trimmed().isEmpty()
            ? QStringLiteral("%1. Last output: %2").arg(BaseMessage, LastOutput)
            : BaseMessage;
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("gpt_sovits.server.process"),
            AppStatusScope::Backend,
            bCrashed ? AppStatusLevel::Error : AppStatusLevel::Warning,
            Message,
            false,
            true));
        StatusCenter.AppendLog(
            AppStatusScope::Backend,
            bCrashed ? AppStatusLevel::Error : AppStatusLevel::Warning,
            Message,
            ApiUrl);
    });
}

void ConnectReadingControllerDebugBindings(ReadingSessionController& Controller)
{
    QObject::connect(&Controller, &ReadingSessionController::SessionCreated, &Controller, [](const Domain::ReadingSession& Session)
    {
        qDebug() << "Controller session created:" << Session.SessionId << "segments:" << Session.Segments.size();
    });

    QObject::connect(&Controller, &ReadingSessionController::PlaybackStatusChanged, &Controller, [](Domain::PlaybackStatus Status)
    {
        qDebug() << "Controller playback status:" << PlaybackStatusToString(Status);
    });

    QObject::connect(&Controller, &ReadingSessionController::SegmentQueued, &Controller, [](const QString& SegmentId, int SegmentIndex, const QString& Text)
    {
        qDebug() << "Controller queued:" << SegmentId << SegmentIndex << Text;
    });

    QObject::connect(&Controller, &ReadingSessionController::SegmentReady, &Controller, [](const QString& SegmentId, const QString& AudioPath, qint64 DurationMs)
    {
        qDebug() << "Controller ready:" << SegmentId << AudioPath << DurationMs << "ms";
    });

    QObject::connect(
        &Controller,
        &ReadingSessionController::SegmentRetrying,
        &Controller,
        [](const QString& SegmentId, int SegmentIndex, int RetryAttempt, int MaxRetryCount, const QString& Message)
    {
        qDebug() << "Controller retrying:" << SegmentId << SegmentIndex << RetryAttempt << "/" << MaxRetryCount << Message;
    });

    QObject::connect(&Controller, &ReadingSessionController::SegmentSkipped, &Controller, [](const QString& SegmentId, int SegmentIndex, const QString& Message)
    {
        qDebug() << "Controller skipped:" << SegmentId << SegmentIndex << Message;
    });

    QObject::connect(&Controller, &ReadingSessionController::CurrentSegmentChanged, &Controller, [](const QString& SegmentId, int SegmentIndex, const QString& Text)
    {
        qDebug() << "Controller playing:" << SegmentId << SegmentIndex << Text;
    });

    QObject::connect(&Controller, &ReadingSessionController::SegmentPlaybackPositionChanged, &Controller, [](const QString& SegmentId, qint64 PositionMs)
    {
        Q_UNUSED(SegmentId);
        Q_UNUSED(PositionMs);
    });

    QObject::connect(&Controller, &ReadingSessionController::SessionCompleted, &Controller, [](const QString& SessionId)
    {
        qDebug() << "Controller session completed:" << SessionId;
    });

    QObject::connect(&Controller, &ReadingSessionController::SessionCancelled, &Controller, [](const QString& SessionId, const QString& Reason)
    {
        qDebug() << "Controller session cancelled:" << SessionId << Reason;
    });
}

void ConnectReadingControllerStatusBindings(
    ReadingSessionController&  Controller,
    Services::AppStatusCenter& StatusCenter)
{
    auto ManualRetryCount = std::make_shared<int>(0);
    auto AutoRetryCount   = std::make_shared<int>(0);
    auto SkippedCount     = std::make_shared<int>(0);

    QObject::connect(&Controller, &ReadingSessionController::DebugTrace, &StatusCenter, [&StatusCenter](const QString& Message, const QString& ContextId)
    {
        StatusCenter.AppendDebugLog(AppStatusLevel::Loading, Message, ContextId);
    });

    QObject::connect(&Controller, &ReadingSessionController::SessionCreated, &StatusCenter, [&StatusCenter, ManualRetryCount, AutoRetryCount, SkippedCount](const Domain::ReadingSession& Session)
    {
        *ManualRetryCount = 0;
        *AutoRetryCount   = 0;
        *SkippedCount     = 0;
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("reading.session.current"),
            AppStatusScope::Reading,
            AppStatusLevel::Loading,
            QStringLiteral("Reading session created: %1 segments").arg(static_cast<int>(Session.Segments.size())),
            true,
            false));

        StatusCenter.ClearStatus(QStringLiteral("tts.segment.current"));
    });

    QObject::connect(&Controller, &ReadingSessionController::PlaybackStatusChanged, &StatusCenter, [&StatusCenter](Domain::PlaybackStatus Status)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("reading.session.current"),
            AppStatusScope::Reading,
            PlaybackStatusToAppStatusLevel(Status),
            PlaybackStatusToAppStatusMessage(Status),
            true,
            false));
    });

    QObject::connect(&Controller, &ReadingSessionController::SessionCancelled, &StatusCenter, [&StatusCenter](const QString& SessionId, const QString& Reason)
    {
        StatusCenter.ClearStatus(QStringLiteral("tts.segment.current"));
        StatusCenter.ClearStatus(QStringLiteral("reading.segment.skipped"));
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("reading.session.current"),
            AppStatusScope::Reading,
            AppStatusLevel::Warning,
            QStringLiteral("Reading session cancelled: %1").arg(Reason),
            true,
            false));
        StatusCenter.AppendLog(
            AppStatusScope::Reading,
            AppStatusLevel::Warning,
            QStringLiteral("Session cancelled: %1").arg(Reason),
            SessionId.left(8));
    });

    QObject::connect(
        &Controller,
        &ReadingSessionController::SegmentQueued,
        &StatusCenter,
        [&Controller, &StatusCenter](const QString& SegmentId, int SegmentIndex, const QString& Text)
    {
        const Domain::ReadingSession& Session = Controller.GetSession();
        const int SegmentCount = static_cast<int>(Session.Segments.size());
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("tts.segment.current"),
            AppStatusScope::Tts,
            AppStatusLevel::Loading,
            FormatSegmentProgressMessage(QStringLiteral("Generating voice"), SegmentIndex, SegmentCount, Text),
            false,
            false));
        StatusCenter.AppendLog(
            AppStatusScope::Tts,
            AppStatusLevel::Loading,
            BuildSegmentLifecycleMessage(QStringLiteral("Queued"), SegmentIndex, SegmentCount, Text),
            BuildSegmentContextId(Session.SessionId, SegmentId));
    });

    QObject::connect(
        &Controller,
        &ReadingSessionController::SegmentReady,
        &StatusCenter,
        [&Controller, &StatusCenter](const QString& SegmentId, const QString& /*AudioPath*/, qint64 /*DurationMs*/)
    {
        const Domain::ReadingSession& Session      = Controller.GetSession();
        const Domain::ReadingSegment* ReadySegment = FindSegmentById(Session, SegmentId);
        if (ReadySegment == nullptr)
        {
            StatusCenter.AppendLog(
                AppStatusScope::Tts,
                AppStatusLevel::Warning,
                QStringLiteral("Audio ready for unknown segment: %1").arg(SegmentId));
            return;
        }

        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("tts.segment.current"),
            AppStatusScope::Tts,
            AppStatusLevel::Ready,
            FormatSegmentProgressMessage(
                QStringLiteral("Audio ready"),
                ReadySegment->Index,
                static_cast<int>(Session.Segments.size()),
                ReadySegment->Text),
            false,
            false));
        StatusCenter.AppendLog(
            AppStatusScope::Tts,
            AppStatusLevel::Ready,
            BuildSegmentLifecycleMessage(
                QStringLiteral("Ready"),
                ReadySegment->Index,
                static_cast<int>(Session.Segments.size()),
                ReadySegment->Text),
            BuildSegmentContextId(Session.SessionId, SegmentId));
    });

    QObject::connect(
        &Controller,
        &ReadingSessionController::InitialPreloadProgressChanged,
        &StatusCenter,
        [&StatusCenter](int ReadyCount, int TargetCount)
    {
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("tts.segment.current"),
            AppStatusScope::Tts,
            AppStatusLevel::Loading,
            QStringLiteral("Preloading voice %1/%2 segments...")
                .arg(ReadyCount)
                .arg(TargetCount),
            false,
            false));
    });

    QObject::connect(
        &Controller,
        &ReadingSessionController::SegmentRetrying,
        &StatusCenter,
        [&Controller, &StatusCenter, AutoRetryCount](const QString& SegmentId, int SegmentIndex, int RetryAttempt, int MaxRetryCount, const QString& Message)
    {
        ++(*AutoRetryCount);
        const Domain::ReadingSession& Session = Controller.GetSession();
        const Domain::ReadingSegment* Segment = FindSegmentById(Session, SegmentId);
        const QString Text = Segment != nullptr ? Segment->Text : SegmentId;

        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("tts.segment.current"),
            AppStatusScope::Tts,
            AppStatusLevel::Warning,
            QStringLiteral("Retrying voice %1/%2 for segment %3/%4: %5")
                .arg(RetryAttempt)
                .arg(MaxRetryCount)
                .arg(SegmentIndex + 1)
                .arg(static_cast<int>(Session.Segments.size()))
                .arg(Text),
            false,
            false));
        StatusCenter.AppendLog(
            AppStatusScope::Tts,
            AppStatusLevel::Warning,
            QStringLiteral("Retrying segment %1/%2 attempt %3/%4: %5")
                .arg(SegmentIndex + 1)
                .arg(static_cast<int>(Session.Segments.size()))
                .arg(RetryAttempt)
                .arg(MaxRetryCount)
                .arg(Message),
            BuildSegmentContextId(Session.SessionId, SegmentId));
    });

    QObject::connect(
        &Controller,
        &ReadingSessionController::SegmentRetryRequested,
        &StatusCenter,
        [&Controller, &StatusCenter, ManualRetryCount](const QString& SegmentId, int SegmentIndex, const QString& Text)
    {
        ++(*ManualRetryCount);
        const Domain::ReadingSession& Session = Controller.GetSession();
        const int SegmentCount = static_cast<int>(Session.Segments.size());
        StatusCenter.ClearStatus(QStringLiteral("tts.segment.current"));
        StatusCenter.ClearStatus(QStringLiteral("reading.segment.skipped"));
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("reading.session.current"),
            AppStatusScope::Reading,
            AppStatusLevel::Loading,
            QStringLiteral("Retrying segment %1/%2: %3")
                .arg(SegmentIndex + 1)
                .arg(SegmentCount)
                .arg(Text),
            true,
            false));
        StatusCenter.AppendLog(
            AppStatusScope::Reading,
            AppStatusLevel::Loading,
            BuildSegmentLifecycleMessage(
                QStringLiteral("Manual retry requested for"),
                SegmentIndex,
                SegmentCount,
                Text),
            BuildSegmentContextId(Session.SessionId, SegmentId));
    });

    QObject::connect(
        &Controller,
        &ReadingSessionController::SegmentSkipped,
        &StatusCenter,
        [&Controller, &StatusCenter, SkippedCount](const QString& SegmentId, int SegmentIndex, const QString& Message)
    {
        ++(*SkippedCount);
        const Domain::ReadingSession& Session = Controller.GetSession();
        const int SegmentCount = static_cast<int>(Session.Segments.size());
        const QString SegmentPosition = SegmentIndex >= 0
            ? QStringLiteral("%1/%2").arg(SegmentIndex + 1).arg(SegmentCount)
            : QStringLiteral("unknown");
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("reading.segment.skipped"),
            AppStatusScope::Reading,
            AppStatusLevel::Warning,
            QStringLiteral("Skipped segment %1; continuing playback. %2").arg(SegmentPosition, Message),
            false,
            false));
        StatusCenter.AppendLog(
            AppStatusScope::Reading,
            AppStatusLevel::Warning,
            QStringLiteral("Skipped segment %1: %2").arg(SegmentPosition, Message),
            BuildSegmentContextId(Session.SessionId, SegmentId));
    });

    QObject::connect(
        &Controller,
        &ReadingSessionController::CurrentSegmentChanged,
        &StatusCenter,
        [&Controller, &StatusCenter](const QString& SegmentId, int SegmentIndex, const QString& Text)
    {
        const Domain::ReadingSession& Session = Controller.GetSession();
        const int SegmentCount = static_cast<int>(Session.Segments.size());
        StatusCenter.ClearStatus(QStringLiteral("reading.segment.skipped"));
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("reading.session.current"),
            AppStatusScope::Reading,
            AppStatusLevel::Loading,
            QStringLiteral("Playing %1/%2: %3").arg(SegmentIndex + 1).arg(SegmentCount).arg(Text),
            true,
            false));
        StatusCenter.AppendLog(
            AppStatusScope::Reading,
            AppStatusLevel::Loading,
            BuildSegmentLifecycleMessage(QStringLiteral("Playing"), SegmentIndex, SegmentCount, Text),
            BuildSegmentContextId(Session.SessionId, SegmentId));
    });

    QObject::connect(&Controller, &ReadingSessionController::ErrorOccurred, &StatusCenter, [&StatusCenter](const QString& Message)
    {
        StatusCenter.ClearStatus(QStringLiteral("tts.segment.current"));
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("reading.session.current"),
            AppStatusScope::Reading,
            AppStatusLevel::Error,
            QStringLiteral("Reading failed: %1").arg(Message),
            true,
            false));
    });

    QObject::connect(&Controller, &ReadingSessionController::SessionCompleted, &StatusCenter, [&StatusCenter, ManualRetryCount, AutoRetryCount, SkippedCount](const QString& SessionId)
    {
        StatusCenter.ClearStatus(QStringLiteral("tts.segment.current"));
        StatusCenter.ClearStatus(QStringLiteral("reading.segment.skipped"));
        StatusCenter.UpsertStatus(BuildAppStatusItem(
            QStringLiteral("reading.session.current"),
            AppStatusScope::Reading,
            AppStatusLevel::Ready,
            QStringLiteral("Ready"),
            true,
            false));
        StatusCenter.AppendLog(
            AppStatusScope::Reading,
            *SkippedCount > 0 ? AppStatusLevel::Warning : AppStatusLevel::Ready,
            QStringLiteral("Session completed: manual retries=%1, auto retries=%2, skipped=%3")
                .arg(*ManualRetryCount)
                .arg(*AutoRetryCount)
                .arg(*SkippedCount),
            SessionId.left(8));
    });
}

void ConnectStatusPresentationBindings(
    Services::AppStatusCenter&                           StatusCenter,
    QObject&                                             SnapshotContext,
    const std::function<void(const Domain::AppStatusSnapshot&)>& PresentSnapshot,
    QObject&                                             LogContext,
    const std::function<void(const Domain::AppLogEvent&)>&       AppendLogEvent)
{
    QObject::connect(
        &StatusCenter,
        &Services::AppStatusCenter::StatusSnapshotChanged,
        &SnapshotContext,
        PresentSnapshot);
    QObject::connect(
        &StatusCenter,
        &Services::AppStatusCenter::LogEventAdded,
        &LogContext,
        AppendLogEvent);
    PresentSnapshot(StatusCenter.GetCurrentSnapshot());
}
}
