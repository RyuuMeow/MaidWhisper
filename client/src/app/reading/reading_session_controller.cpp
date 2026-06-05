#include "app/reading/reading_session_controller.h"

#include "app/pipeline/pipeline_runner.h"
#include "app/pipeline/session_build_stage.h"
#include "app/pipeline/text_normalize_stage.h"
#include "app/pipeline/text_segment_stage.h"
#include "services/playback/audio_playback_interface.h"
#include "services/playback/mock_audio_playback_service.h"
#include "services/reading/segment_duration_estimator.h"
#include "services/tts/mock_tts_client.h"
#include "services/tts/tts_client_interface.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

namespace MaidWhisper::App
{
namespace
{
constexpr int    DeferredSessionSeekDelayMs = 140;

ReadingPipelineContext BuildReadingSession(const QString& Text, Parser::SegmentationLevel Level)
{
    ReadingPipelineContext Context;
    Context.SourceText = Text;
    Context.Level      = Level;

    PipelineRunner Pipeline;
    Pipeline.AddStage(std::make_unique<TextNormalizeStage>());
    Pipeline.AddStage(std::make_unique<TextSegmentStage>());
    Pipeline.AddStage(std::make_unique<SessionBuildStage>());

    return Pipeline.Run(Context);
}

QString BuildSegmentContextId(const QString& SessionId, const QString& SegmentId)
{
    return QStringLiteral("%1/%2").arg(SessionId.left(8), SegmentId);
}

bool bIsPermanentTtsFailure(const QString& Message)
{
    return Message.contains(QStringLiteral("(400)")) ||
        Message.contains(QStringLiteral("Bad Request"), Qt::CaseInsensitive) ||
        Message.contains(QStringLiteral("Missing pthModelPath"), Qt::CaseInsensitive) ||
        Message.contains(QStringLiteral("Missing ckptModelPath"), Qt::CaseInsensitive) ||
        Message.contains(QStringLiteral("Missing referenceAudioPath"), Qt::CaseInsensitive) ||
        Message.contains(QStringLiteral("Missing referenceText"), Qt::CaseInsensitive) ||
        Message.contains(QStringLiteral("does not exist"), Qt::CaseInsensitive);
}
}

ReadingSessionController::ReadingSessionController(QObject* Parent)
    : ReadingSessionController(
          std::make_unique<Services::MockTtsClient>(),
          std::make_unique<Services::MockAudioPlaybackService>(),
          Parent)
{
}

ReadingSessionController::ReadingSessionController(
    std::unique_ptr<Services::TtsClientInterface> NewTtsClient,
    std::unique_ptr<Services::AudioPlaybackInterface> NewPlaybackService,
    QObject* Parent)
    : QObject(Parent)
    , TtsClient(std::move(NewTtsClient))
    , PlaybackService(std::move(NewPlaybackService))
{
    if (TtsClient == nullptr)
    {
        TtsClient = std::make_unique<Services::MockTtsClient>();
    }

    if (PlaybackService == nullptr)
    {
        PlaybackService = std::make_unique<Services::MockAudioPlaybackService>();
    }

    ConnectTtsClientSignals();

    ConnectPlaybackServiceSignals();

    DeferredSessionSeekTimer.setSingleShot(true);
    DeferredSessionSeekTimer.setInterval(DeferredSessionSeekDelayMs);
    connect(
        &DeferredSessionSeekTimer,
        &QTimer::timeout,
        this,
        &ReadingSessionController::CommitDeferredSessionSeek);
}

ReadingSessionController::~ReadingSessionController() = default;

void ReadingSessionController::StartFromText(const QString& Text, Parser::SegmentationLevel Level)
{
    emit DebugTrace(
        QStringLiteral("StartFromText requested: textLength=%1 level=%2 previousSession=%3 status=%4")
            .arg(Text.length())
            .arg(static_cast<int>(Level))
            .arg(Session.SessionId)
            .arg(static_cast<int>(Session.Status)),
        Session.SessionId);
    Stop(QStringLiteral("Starting a new reading session"));

    const ReadingPipelineContext PipelineContext = BuildReadingSession(Text, Level);
    if (!PipelineContext.bSucceeded)
    {
        emit DebugTrace(
            QStringLiteral("Reading pipeline failed: %1").arg(PipelineContext.ErrorMessage),
            QString());
        SetPlaybackStatus(Domain::PlaybackStatus::Failed);
        emit ErrorOccurred(PipelineContext.ErrorMessage);
        return;
    }

    Session = PipelineContext.Session;
    const Domain::PlaybackStatus InitialStatus = Session.Status;
    Session.Status = Domain::PlaybackStatus::Idle;

    AudioCache.ClearAll();
    TtsRetryCounts.clear();
    SkippedSegmentIds.clear();
    CancelledTtsQueueTokens.clear();
    ClearDeferredSessionSeek();
    bInitialPreloadPending = GetInitialPreloadTargetCount() > 1;
    Playlist.LoadSession(Session);
    RotateTtsQueueToken(QStringLiteral("New reading session"));

    emit DebugTrace(
        QStringLiteral("Reading session built: session=%1 segments=%2 initialStatus=%3")
            .arg(Session.SessionId)
            .arg(static_cast<int>(Session.Segments.size()))
            .arg(static_cast<int>(InitialStatus)),
        Session.SessionId);
    emit SessionCreated(Session);
    SetPlaybackStatus(InitialStatus);

    EnsurePrefetchWindow();
    TryPlayCurrentSegment();
}

void ReadingSessionController::Pause()
{
    if (Session.Status != Domain::PlaybackStatus::Playing)
    {
        return;
    }

    PlaybackService->Pause();
    SetPlaybackStatus(Domain::PlaybackStatus::Paused);
}

void ReadingSessionController::Resume()
{
    if (Session.Status != Domain::PlaybackStatus::Paused)
    {
        return;
    }

    PlaybackService->Resume();
    SetPlaybackStatus(Domain::PlaybackStatus::Playing);
}

void ReadingSessionController::Replay()
{
    if (Session.SessionId.isEmpty() || Session.Segments.empty())
    {
        emit DebugTrace(QStringLiteral("Replay ignored: no active session."), Session.SessionId);
        return;
    }

    emit DebugTrace(
        QStringLiteral("Replay requested: session=%1 segments=%2")
            .arg(Session.SessionId)
            .arg(static_cast<int>(Session.Segments.size())),
        Session.SessionId);
    emit SessionProgressJumpRequested();
    PlaybackService->Stop();
    ActivePlaybackSegmentId.clear();
    bPlaybackStartPending = false;
    bInitialPreloadPending = false;
    CancelServerQueueTokenIfNeeded(DeferredCancelledQueueToken, Session.SessionId);
    ClearDeferredSessionSeek();
    CancelPendingSynthesisForJump(Session.Segments.front().SegmentId, QStringLiteral("Replay session"));
    SetCurrentSegmentId(Session.Segments.front().SegmentId);
    PublishCurrentSegmentPreview(Session.Segments.front().SegmentId, 0);
    bHasPendingSeek        = false;
    bPendingSeekPaused     = false;
    PendingSeekPositionMs  = 0;
    PendingSeekSegmentId.clear();
    emit SessionPlaybackPositionChanged(0, CalculateSessionDurationMs());
    SetPlaybackStatus(Domain::PlaybackStatus::Buffering);
    EnsurePrefetchWindow();
    TryPlayCurrentSegment();
}

void ReadingSessionController::Stop(const QString& Reason)
{
    emit DebugTrace(
        QStringLiteral("Stop requested: session=%1 status=%2 reason=%3")
            .arg(Session.SessionId)
            .arg(static_cast<int>(Session.Status))
            .arg(Reason),
        Session.SessionId);
    PlaybackService->Stop();
    ActivePlaybackSegmentId.clear();
    bPlaybackStartPending = false;
    bInitialPreloadPending = false;
    CancelServerQueueTokenIfNeeded(DeferredCancelledQueueToken, Session.SessionId);
    ClearDeferredSessionSeek();

    bool    bShouldEmitCancellation = false;
    QString CancelledSessionId;
    QString CancelReason;
    if (!Session.SessionId.isEmpty())
    {
        bShouldEmitCancellation =
            Session.Status != Domain::PlaybackStatus::Idle &&
            Session.Status != Domain::PlaybackStatus::Completed;
        CancelledSessionId = Session.SessionId;
        CancelReason = Reason.trimmed().isEmpty()
            ? QStringLiteral("Reading session stopped")
            : Reason.trimmed();

        TtsClient->CancelSession(Session.SessionId);
        AudioCache.ClearSession(Session.SessionId);
        RotateTtsQueueToken(QStringLiteral("Stopping reading session"));
    }

    SetPlaybackStatus(Domain::PlaybackStatus::Idle);
    if (bShouldEmitCancellation)
    {
        emit SessionCancelled(CancelledSessionId, CancelReason);
    }

    Playlist.Clear();
    TtsRetryCounts.clear();
    SkippedSegmentIds.clear();
    CancelledTtsQueueTokens.clear();
    ActivePlaybackSegmentId.clear();
    bPlaybackStartPending = false;
    bHasPendingSeek       = false;
    bInitialPreloadPending = false;
    PendingSeekSegmentId.clear();
    PendingSeekPositionMs = 0;
    bPendingSeekPaused    = false;
    Session = {};
}

void ReadingSessionController::SeekToNextSegment()
{
    const std::optional<QString> NextSegmentId = Playlist.GetNextSegmentId();
    if (!NextSegmentId.has_value())
    {
        emit DebugTrace(QStringLiteral("SeekToNextSegment reached end of playlist."), Session.SessionId);
        CompleteSession();
        return;
    }

    emit DebugTrace(
        QStringLiteral("SeekToNextSegment: from=%1 to=%2")
            .arg(Playlist.GetCurrentSegmentId(), NextSegmentId.value()),
        BuildSegmentContextId(Session.SessionId, NextSegmentId.value()));
    emit SessionProgressJumpRequested();
    PlaybackService->Stop();
    ActivePlaybackSegmentId.clear();
    bPlaybackStartPending = false;
    SetCurrentSegmentId(NextSegmentId.value());
    PublishCurrentSegmentPreview(NextSegmentId.value(), 0);
    ScheduleDeferredSessionSeek(NextSegmentId.value(), 0, false, QStringLiteral("Seek to next segment"));
}

void ReadingSessionController::SeekToPreviousSegment()
{
    const std::optional<QString> PreviousSegmentId = Playlist.GetPreviousSegmentId();
    if (!PreviousSegmentId.has_value())
    {
        emit DebugTrace(QStringLiteral("SeekToPreviousSegment ignored: already at first segment."), Session.SessionId);
        TryPlayCurrentSegment();
        return;
    }

    emit DebugTrace(
        QStringLiteral("SeekToPreviousSegment: from=%1 to=%2")
            .arg(Playlist.GetCurrentSegmentId(), PreviousSegmentId.value()),
        BuildSegmentContextId(Session.SessionId, PreviousSegmentId.value()));
    emit SessionProgressJumpRequested();
    PlaybackService->Stop();
    ActivePlaybackSegmentId.clear();
    bPlaybackStartPending = false;
    SetCurrentSegmentId(PreviousSegmentId.value());
    PublishCurrentSegmentPreview(PreviousSegmentId.value(), 0);
    ScheduleDeferredSessionSeek(PreviousSegmentId.value(), 0, false, QStringLiteral("Seek to previous segment"));
}

void ReadingSessionController::SeekToSegment(int SegmentIndex)
{
    const bool bCanSeekSession =
        Session.Status == Domain::PlaybackStatus::RequestingTts ||
        Session.Status == Domain::PlaybackStatus::Buffering ||
        Session.Status == Domain::PlaybackStatus::Playing ||
        Session.Status == Domain::PlaybackStatus::Paused ||
        Session.Status == Domain::PlaybackStatus::Failed ||
        Session.Status == Domain::PlaybackStatus::Completed;

    if (!bCanSeekSession || SegmentIndex < 0 || SegmentIndex >= static_cast<int>(Session.Segments.size()))
    {
        emit DebugTrace(
            QStringLiteral("SeekToSegment ignored: index=%1 status=%2")
                .arg(SegmentIndex)
                .arg(static_cast<int>(Session.Status)),
            Session.SessionId);
        return;
    }

    const Domain::ReadingSegment& TargetSegment = Session.Segments[static_cast<std::size_t>(SegmentIndex)];
    emit SessionProgressJumpRequested();
    const bool bIsCurrentSegment = Playlist.GetCurrentSegmentId() == TargetSegment.SegmentId;
    if (bIsCurrentSegment && PlaybackService->bCanSeek() &&
        (Session.Status == Domain::PlaybackStatus::Playing || Session.Status == Domain::PlaybackStatus::Paused))
    {
        emit DebugTrace(
            QStringLiteral("SeekToSegment restarting current segment: index=%1 segment=%2")
                .arg(SegmentIndex)
                .arg(TargetSegment.SegmentId),
            BuildSegmentContextId(Session.SessionId, TargetSegment.SegmentId));
        PlaybackService->SeekToPosition(0);
        return;
    }

    const bool bShouldStartPaused =
        Session.Status == Domain::PlaybackStatus::Paused ||
        Session.Status == Domain::PlaybackStatus::Completed;
    emit DebugTrace(
        QStringLiteral("SeekToSegment switching segment: index=%1 target=%2 pendingPaused=%3")
            .arg(SegmentIndex)
            .arg(TargetSegment.SegmentId)
            .arg(bShouldStartPaused ? QStringLiteral("true") : QStringLiteral("false")),
        BuildSegmentContextId(Session.SessionId, TargetSegment.SegmentId));
    PlaybackService->Stop();
    ActivePlaybackSegmentId.clear();
    bPlaybackStartPending = false;
    SetCurrentSegmentId(TargetSegment.SegmentId);
    PublishCurrentSegmentPreview(TargetSegment.SegmentId, 0);
    ScheduleDeferredSessionSeek(TargetSegment.SegmentId, 0, bShouldStartPaused, QStringLiteral("Seek to lyrics segment"));
}

void ReadingSessionController::SeekCurrentSegmentBy(qint64 OffsetMs)
{
    if (Session.Status != Domain::PlaybackStatus::Playing && Session.Status != Domain::PlaybackStatus::Paused)
    {
        return;
    }

    emit SessionProgressJumpRequested();
    PlaybackService->SeekBy(OffsetMs);
}

void ReadingSessionController::SeekCurrentSegmentToRatio(double Ratio)
{
    if (Session.Status != Domain::PlaybackStatus::Playing && Session.Status != Domain::PlaybackStatus::Paused)
    {
        return;
    }

    const double ClampedRatio = std::clamp(Ratio, 0.0, 1.0);
    const qint64 DurationMs   = PlaybackService->GetCurrentDurationMs();
    const qint64 PositionMs   = static_cast<qint64>(static_cast<double>(DurationMs) * ClampedRatio);

    emit SessionProgressJumpRequested();
    PlaybackService->SeekToPosition(PositionMs);
}

void ReadingSessionController::SeekSessionToRatio(double Ratio)
{
    const bool bCanSeekSession =
        Session.Status == Domain::PlaybackStatus::RequestingTts ||
        Session.Status == Domain::PlaybackStatus::Buffering ||
        Session.Status == Domain::PlaybackStatus::Playing ||
        Session.Status == Domain::PlaybackStatus::Paused ||
        Session.Status == Domain::PlaybackStatus::Failed ||
        Session.Status == Domain::PlaybackStatus::Completed;

    if (!bCanSeekSession)
    {
        emit DebugTrace(
            QStringLiteral("SeekSessionToRatio ignored: ratio=%1 status=%2")
                .arg(Ratio)
                .arg(static_cast<int>(Session.Status)),
            Session.SessionId);
        return;
    }

    const qint64 SessionDurationMs = CalculateSessionDurationMs();
    if (SessionDurationMs <= 0)
    {
        emit DebugTrace(QStringLiteral("SeekSessionToRatio ignored: session duration is zero."), Session.SessionId);
        return;
    }

    const double ClampedRatio      = std::clamp(Ratio, 0.0, 1.0);
    const qint64 TargetPositionMs  = static_cast<qint64>(static_cast<double>(SessionDurationMs) * ClampedRatio);
    qint64       AccumulatedMs     = 0;

    for (const Domain::ReadingSegment& Segment : Session.Segments)
    {
        const qint64 SegmentDurationMs  = GetSegmentDurationMs(Segment);
        const qint64 SegmentEndMs       = AccumulatedMs + SegmentDurationMs;
        const bool   bIsLastSegment     = Segment.Index == static_cast<int>(Session.Segments.size()) - 1;
        const bool   bIsTargetSegment   = TargetPositionMs <= SegmentEndMs || bIsLastSegment;
        if (bIsTargetSegment)
        {
            emit SessionProgressJumpRequested();
            const qint64 SegmentPositionMs = std::clamp(TargetPositionMs - AccumulatedMs, qint64(0), SegmentDurationMs);
            const bool   bIsCurrentSegment = Playlist.GetCurrentSegmentId() == Segment.SegmentId;
            const bool   bShouldStartPaused =
                Session.Status == Domain::PlaybackStatus::Paused ||
                Session.Status == Domain::PlaybackStatus::Completed;
            if (bIsCurrentSegment && PlaybackService->bCanSeek() &&
                (Session.Status == Domain::PlaybackStatus::Playing || Session.Status == Domain::PlaybackStatus::Paused))
            {
                emit DebugTrace(
                    QStringLiteral("SeekSessionToRatio in current segment: ratio=%1 segment=%2 position=%3 duration=%4")
                        .arg(ClampedRatio)
                        .arg(Segment.SegmentId)
                        .arg(SegmentPositionMs)
                        .arg(SegmentDurationMs),
                    BuildSegmentContextId(Session.SessionId, Segment.SegmentId));
                PlaybackService->SeekToPosition(SegmentPositionMs);
                return;
            }

            emit DebugTrace(
                    QStringLiteral("SeekSessionToRatio switching segment: ratio=%1 target=%2 position=%3 pendingPaused=%4")
                    .arg(ClampedRatio)
                    .arg(Segment.SegmentId)
                    .arg(SegmentPositionMs)
                    .arg(bShouldStartPaused ? QStringLiteral("true") : QStringLiteral("false")),
                BuildSegmentContextId(Session.SessionId, Segment.SegmentId));
            PlaybackService->Stop();
            ActivePlaybackSegmentId.clear();
            bPlaybackStartPending = false;
            SetCurrentSegmentId(Segment.SegmentId);
            PublishCurrentSegmentPreview(Segment.SegmentId, SegmentPositionMs);
            ScheduleDeferredSessionSeek(
                Segment.SegmentId,
                SegmentPositionMs,
                bShouldStartPaused,
                QStringLiteral("Seek session to ratio"));
            return;
        }

        AccumulatedMs = SegmentEndMs;
    }
}

void ReadingSessionController::SetPlaybackRate(double NewPlaybackRate)
{
    PlaybackRate = std::clamp(NewPlaybackRate, 0.25, 4.0);
    PlaybackService->SetPlaybackRate(PlaybackRate);
}

void ReadingSessionController::SetVolume(double NewVolume)
{
    PlaybackVolume = std::clamp(NewVolume, 0.0, 1.0);
    PlaybackService->SetVolume(PlaybackVolume);
}

void ReadingSessionController::SetMuted(bool bNewMuted)
{
    bPlaybackMuted = bNewMuted;
    PlaybackService->SetMuted(bPlaybackMuted);
}

void ReadingSessionController::RetryCurrentSegment()
{
    if (Session.SessionId.isEmpty() || Session.Segments.empty())
    {
        emit DebugTrace(QStringLiteral("RetryCurrentSegment ignored: no active session."), Session.SessionId);
        return;
    }

    const QString CurrentSegmentId = Playlist.GetCurrentSegmentId();
    const Domain::ReadingSegment* Segment = FindSegment(CurrentSegmentId);
    if (Segment == nullptr)
    {
        emit DebugTrace(
            QStringLiteral("RetryCurrentSegment ignored: current segment not found: %1").arg(CurrentSegmentId),
            Session.SessionId);
        return;
    }

    emit DebugTrace(
        QStringLiteral("RetryCurrentSegment requested: segment=%1 index=%2 textLength=%3")
            .arg(CurrentSegmentId)
            .arg(Segment->Index)
            .arg(Segment->Text.length()),
        BuildSegmentContextId(Session.SessionId, CurrentSegmentId));
    emit SessionProgressJumpRequested();
    PlaybackService->Stop();
    ActivePlaybackSegmentId.clear();
    bPlaybackStartPending = false;
    TtsClient->CancelSegment(Session.SessionId, CurrentSegmentId);
    AudioCache.ClearSegment(Session.SessionId, CurrentSegmentId);
    TtsRetryCounts.remove(CurrentSegmentId);
    SkippedSegmentIds.remove(CurrentSegmentId);
    Scheduler.MarkPending(Session, CurrentSegmentId);
    SetCurrentSegmentId(CurrentSegmentId);
    SetPlaybackStatus(Domain::PlaybackStatus::Buffering);
    emit SegmentRetryRequested(CurrentSegmentId, Segment->Index, Segment->Text);

    const Domain::ReadingSegment* PendingSegment = FindSegment(CurrentSegmentId);
    if (PendingSegment != nullptr)
    {
        RequestSegmentSynthesis(*PendingSegment);
    }
}

void ReadingSessionController::SetSynthesisOptions(const Domain::TtsSynthesisOptions& Options)
{
    const QString PreviousSynthesisIdentity = Domain::BuildTtsSynthesisIdentity(CurrentSynthesisOptions);
    const QString NewSynthesisIdentity      = Domain::BuildTtsSynthesisIdentity(Options);

    UpdateSynthesisOptions(Options);

    if (PreviousSynthesisIdentity != NewSynthesisIdentity)
    {
        ResetSessionForSynthesisIdentityChange(PreviousSynthesisIdentity, NewSynthesisIdentity);
    }
}

void ReadingSessionController::UpdateSynthesisOptions(const Domain::TtsSynthesisOptions& Options)
{
    const QString NewSynthesisIdentity = Domain::BuildTtsSynthesisIdentity(Options);

    emit DebugTrace(
        QStringLiteral("Synthesis options updated: character=%1 language=%2 tone=%3 backend=%4 pth=%5 ckpt=%6 refAudio=%7 synthesisRate=%8 voiceRate=%9 playbackRate=%10 identity=%11")
            .arg(Options.CharacterId)
            .arg(Options.LanguageCode)
            .arg(Options.ToneId)
            .arg(Options.BackendApiUrl)
            .arg(Options.PthModelPath)
            .arg(Options.CkptModelPath)
            .arg(Options.ReferenceAudioPath)
            .arg(Options.SynthesisRate, 0, 'f', 2)
            .arg(Options.VoiceRate, 0, 'f', 2)
            .arg(Options.PlaybackRate, 0, 'f', 2)
            .arg(NewSynthesisIdentity.left(12)),
        Options.CharacterId);
    CurrentSynthesisOptions = Options;
    PlaybackRate = std::clamp(CurrentSynthesisOptions.PlaybackRate, 0.25, 4.0);
    PlaybackService->SetPlaybackRate(PlaybackRate);
    PlaybackService->SetVoiceRate(CurrentSynthesisOptions.VoiceRate);
}

void ReadingSessionController::RestartSynthesis(Domain::ReadingRestartPosition Position)
{
    const QString CurrentSynthesisIdentity = Domain::BuildTtsSynthesisIdentity(CurrentSynthesisOptions);
    ResetSessionForSynthesisIdentityChange(CurrentSynthesisIdentity, CurrentSynthesisIdentity, Position);
}

void ReadingSessionController::SetSegmentRecoveryPolicy(int NewMaxTtsRetryCount, bool bNewAutoSkipFailedSegments)
{
    MaxTtsRetryCount = std::clamp(NewMaxTtsRetryCount, 0, 5);
    bAutoSkipFailedSegments = bNewAutoSkipFailedSegments;
}

void ReadingSessionController::SetPreloadPolicy(int NewInitialPreloadCount, int NewMidReadPrefetchCount)
{
    InitialPreloadCount  = std::clamp(NewInitialPreloadCount, 1, 8);
    MidReadPrefetchCount = std::clamp(NewMidReadPrefetchCount, 0, 8);
    Scheduler.SetPrefetchCount(MidReadPrefetchCount);

    emit DebugTrace(
        QStringLiteral("Preload policy updated: initial=%1 midRead=%2")
            .arg(InitialPreloadCount)
            .arg(MidReadPrefetchCount),
        Session.SessionId);

    if (!Session.SessionId.isEmpty() &&
        (Session.Status == Domain::PlaybackStatus::RequestingTts ||
            Session.Status == Domain::PlaybackStatus::Buffering ||
            Session.Status == Domain::PlaybackStatus::Playing))
    {
        EnsurePrefetchWindow();
    }
}

void ReadingSessionController::SetTtsClient(std::unique_ptr<Services::TtsClientInterface> NewTtsClient)
{
    emit DebugTrace(QStringLiteral("SetTtsClient requested."), Session.SessionId);
    Stop(QStringLiteral("Switching TTS backend"));

    TtsClient = std::move(NewTtsClient);
    if (TtsClient == nullptr)
    {
        TtsClient = std::make_unique<Services::MockTtsClient>();
    }

    ConnectTtsClientSignals();
}

void ReadingSessionController::SetPlaybackService(std::unique_ptr<Services::AudioPlaybackInterface> NewPlaybackService)
{
    emit DebugTrace(QStringLiteral("SetPlaybackService requested."), Session.SessionId);
    Stop(QStringLiteral("Switching playback service"));

    PlaybackService = std::move(NewPlaybackService);
    if (PlaybackService == nullptr)
    {
        PlaybackService = std::make_unique<Services::MockAudioPlaybackService>();
    }

    PlaybackService->SetPlaybackRate(PlaybackRate);
    PlaybackService->SetVoiceRate(CurrentSynthesisOptions.VoiceRate);
    PlaybackService->SetVolume(PlaybackVolume);
    PlaybackService->SetMuted(bPlaybackMuted);
    ConnectPlaybackServiceSignals();
}

const Domain::ReadingSession& ReadingSessionController::GetSession() const
{
    return Session;
}

const Domain::TtsSynthesisOptions& ReadingSessionController::GetSynthesisOptions() const
{
    return CurrentSynthesisOptions;
}

void ReadingSessionController::HandleSegmentSynthesisStarted(const QString& SessionId, const QString& SegmentId)
{
    if (!bIsActiveSession(SessionId))
    {
        emit DebugTrace(
            QStringLiteral("Ignoring synthesis-start for stale session: session=%1 segment=%2 active=%3")
                .arg(SessionId, SegmentId, Session.SessionId),
            BuildSegmentContextId(SessionId, SegmentId));
        return;
    }

    emit DebugTrace(
        QStringLiteral("Segment synthesis started: segment=%1").arg(SegmentId),
        BuildSegmentContextId(SessionId, SegmentId));
    Scheduler.MarkSynthesizing(Session, SegmentId);
}

void ReadingSessionController::HandleSegmentSynthesized(const Domain::SegmentAudio& Audio)
{
    if (!bIsActiveSession(Audio.SessionId))
    {
        emit DebugTrace(
            QStringLiteral("Ignoring synthesized audio for stale session: session=%1 segment=%2 active=%3")
                .arg(Audio.SessionId, Audio.SegmentId, Session.SessionId),
            BuildSegmentContextId(Audio.SessionId, Audio.SegmentId));
        return;
    }

    const QString CurrentSynthesisIdentity = Domain::BuildTtsSynthesisIdentity(CurrentSynthesisOptions);
    if (Audio.SynthesisIdentity != CurrentSynthesisIdentity)
    {
        emit DebugTrace(
            QStringLiteral("Ignoring synthesized audio for stale synthesis identity: segment=%1 got=%2 current=%3")
                .arg(Audio.SegmentId)
                .arg(Audio.SynthesisIdentity.left(12))
                .arg(CurrentSynthesisIdentity.left(12)),
            BuildSegmentContextId(Audio.SessionId, Audio.SegmentId));
        return;
    }

    if (!Audio.QueueToken.isEmpty() && Audio.QueueToken != CurrentTtsQueueToken)
    {
        emit DebugTrace(
            QStringLiteral("Ignoring synthesized audio for stale queue token: segment=%1 got=%2 current=%3")
                .arg(Audio.SegmentId)
                .arg(Audio.QueueToken)
                .arg(CurrentTtsQueueToken),
            BuildSegmentContextId(Audio.SessionId, Audio.SegmentId));
        return;
    }

    emit DebugTrace(
        QStringLiteral("Segment synthesized: segment=%1 duration=%2 identity=%3 token=%4 audio=%5")
            .arg(Audio.SegmentId)
            .arg(Audio.DurationMs)
            .arg(Audio.SynthesisIdentity.left(12))
            .arg(Audio.QueueToken)
            .arg(Audio.AudioPath),
        BuildSegmentContextId(Audio.SessionId, Audio.SegmentId));
    AudioCache.StoreAudio(Audio);
    TtsRetryCounts.remove(Audio.SegmentId);
    Scheduler.MarkReady(Session, Audio.SegmentId, Audio.DurationMs);

    emit SegmentReady(Audio.SegmentId, Audio.AudioPath, Audio.DurationMs);

    EnsurePrefetchWindow();
    if (Session.Status == Domain::PlaybackStatus::Buffering || Session.Status == Domain::PlaybackStatus::RequestingTts)
    {
        TryPlayCurrentSegment();
    }
}

void ReadingSessionController::HandleSegmentSynthesisFailed(const QString& SessionId, const QString& SegmentId, const QString& Message)
{
    if (!bIsActiveSession(SessionId))
    {
        emit DebugTrace(
            QStringLiteral("Ignoring synthesis-failed for stale session: session=%1 segment=%2 active=%3 message=%4")
                .arg(SessionId, SegmentId, Session.SessionId, Message),
            BuildSegmentContextId(SessionId, SegmentId));
        return;
    }

    const Domain::ReadingSegment* Segment = FindSegment(SegmentId);
    if (Segment == nullptr)
    {
        emit ErrorOccurred(QStringLiteral("TTS failed for unknown segment %1: %2").arg(SegmentId, Message));
        return;
    }

    if (!bIsSegmentAwaitingSynthesis(*Segment))
    {
        emit DebugTrace(
            QStringLiteral("Ignoring synthesis-failed for stale segment state: segment=%1 status=%2 message=%3")
                .arg(SegmentId)
                .arg(static_cast<int>(Segment->Status))
                .arg(Message),
            BuildSegmentContextId(SessionId, SegmentId));
        return;
    }

    const bool bShouldRetryFailure = !bIsPermanentTtsFailure(Message);
    const int CurrentRetryCount = TtsRetryCounts.value(SegmentId, 0);
    if (bShouldRetryFailure && CurrentRetryCount < MaxTtsRetryCount)
    {
        const int NextRetryAttempt = CurrentRetryCount + 1;
        emit DebugTrace(
            QStringLiteral("Segment synthesis failed; retrying: segment=%1 attempt=%2/%3 message=%4")
                .arg(SegmentId)
                .arg(NextRetryAttempt)
                .arg(MaxTtsRetryCount)
                .arg(Message),
            BuildSegmentContextId(SessionId, SegmentId));
        TtsRetryCounts.insert(SegmentId, NextRetryAttempt);
        emit SegmentRetrying(SegmentId, Segment->Index, NextRetryAttempt, MaxTtsRetryCount, Message);
        RequestSegmentSynthesis(*Segment, false);
        return;
    }

    const QString FailureMessage = bShouldRetryFailure
        ? QStringLiteral("TTS failed after %1 retries: %2").arg(MaxTtsRetryCount).arg(Message)
        : QStringLiteral("TTS request rejected: %1").arg(Message);
    if (bAutoSkipFailedSegments)
    {
        SkipSegmentAndContinue(SegmentId, FailureMessage);
        return;
    }

    Scheduler.MarkFailed(Session, SegmentId);
    emit DebugTrace(
        QStringLiteral("Segment synthesis failed permanently: segment=%1 retries=%2 permanent=%3 message=%4")
            .arg(SegmentId)
            .arg(MaxTtsRetryCount)
            .arg(!bShouldRetryFailure ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(Message),
        BuildSegmentContextId(SessionId, SegmentId));
    SetPlaybackStatus(Domain::PlaybackStatus::Failed);
    emit ErrorOccurred(FailureMessage);
}

void ReadingSessionController::HandleSegmentPlaybackStarted(const QString& SegmentId)
{
    if (ActivePlaybackSegmentId != SegmentId)
    {
        emit DebugTrace(
            QStringLiteral("Ignoring stale playback-start: segment=%1 active=%2")
                .arg(SegmentId, ActivePlaybackSegmentId),
            BuildSegmentContextId(Session.SessionId, SegmentId));
        return;
    }

    ActivePlaybackSegmentId = SegmentId;
    bPlaybackStartPending  = false;
    emit DebugTrace(
        QStringLiteral("Segment playback started: segment=%1 status=%2")
            .arg(SegmentId)
            .arg(static_cast<int>(Session.Status)),
        BuildSegmentContextId(Session.SessionId, SegmentId));
    Scheduler.MarkPlaying(Session, SegmentId);
    SetPlaybackStatus(Domain::PlaybackStatus::Playing);

    const Domain::ReadingSegment* Segment = FindSegment(SegmentId);
    if (Segment != nullptr)
    {
        emit CurrentSegmentChanged(Segment->SegmentId, Segment->Index, Segment->Text);
    }
}

void ReadingSessionController::HandleSegmentPlaybackPositionChanged(const QString& SegmentId, qint64 PositionMs)
{
    if (ActivePlaybackSegmentId != SegmentId)
    {
        emit DebugTrace(
            QStringLiteral("Ignoring stale playback-position: segment=%1 active=%2 position=%3")
                .arg(SegmentId)
                .arg(ActivePlaybackSegmentId)
                .arg(PositionMs),
            BuildSegmentContextId(Session.SessionId, SegmentId));
        return;
    }

    const qint64 SessionPositionMs = CalculateSessionPositionMs(SegmentId, PositionMs);
    const qint64 SessionDurationMs = CalculateSessionDurationMs();

    emit SegmentPlaybackPositionChanged(SegmentId, PositionMs);
    emit SessionPlaybackPositionChanged(SessionPositionMs, SessionDurationMs);
}

void ReadingSessionController::HandleSegmentPlaybackFinished(const QString& SegmentId)
{
    if (ActivePlaybackSegmentId != SegmentId)
    {
        emit DebugTrace(
            QStringLiteral("Ignoring stale playback-finish: segment=%1 active=%2")
                .arg(SegmentId, ActivePlaybackSegmentId),
            BuildSegmentContextId(Session.SessionId, SegmentId));
        return;
    }

    if (ActivePlaybackSegmentId == SegmentId)
    {
        ActivePlaybackSegmentId.clear();
        bPlaybackStartPending = false;
    }

    emit DebugTrace(
        QStringLiteral("Segment playback finished: segment=%1").arg(SegmentId),
        BuildSegmentContextId(Session.SessionId, SegmentId));
    Scheduler.MarkPlayed(Session, SegmentId);

    const std::optional<QString> NextSegmentId = Playlist.GetNextSegmentId();
    if (!NextSegmentId.has_value())
    {
        CompleteSession();
        return;
    }

    SetCurrentSegmentId(NextSegmentId.value());
    EnsurePrefetchWindow();
    TryPlayCurrentSegment();
}

void ReadingSessionController::HandlePlaybackErrorOccurred(const QString& SegmentId, const QString& Message)
{
    if (Session.SessionId.isEmpty())
    {
        emit DebugTrace(
            QStringLiteral("Playback error ignored: no active session. segment=%1 message=%2")
                .arg(SegmentId, Message),
            SegmentId);
        return;
    }

    emit DebugTrace(
        QStringLiteral("Playback error: segment=%1 message=%2")
            .arg(SegmentId, Message),
        BuildSegmentContextId(Session.SessionId, SegmentId));
    if (ActivePlaybackSegmentId == SegmentId)
    {
        ActivePlaybackSegmentId.clear();
        bPlaybackStartPending = false;
    }

    const QString FailureMessage = QStringLiteral("Playback failed: %1").arg(Message);
    if (bAutoSkipFailedSegments)
    {
        SkipSegmentAndContinue(SegmentId, FailureMessage);
        return;
    }

    Scheduler.MarkFailed(Session, SegmentId);
    SetPlaybackStatus(Domain::PlaybackStatus::Failed);
    emit ErrorOccurred(FailureMessage);
}

void ReadingSessionController::EnsurePrefetchWindow()
{
    if (Session.SessionId.isEmpty())
    {
        emit DebugTrace(QStringLiteral("EnsurePrefetchWindow ignored: no active session."), QString());
        return;
    }

    int EffectivePrefetchCount = Scheduler.GetPrefetchCount();
    if (bInitialPreloadPending)
    {
        EffectivePrefetchCount = std::max(EffectivePrefetchCount, GetInitialPreloadTargetCount() - 1);
    }

    const std::vector<Domain::ReadingSegment> SegmentsToQueue = Scheduler.GetSegmentsToQueue(Session, EffectivePrefetchCount);
    emit DebugTrace(
        QStringLiteral("EnsurePrefetchWindow: currentIndex=%1 queueCount=%2 total=%3 prefetch=%4 initialPending=%5")
            .arg(Session.CurrentSegmentIndex)
            .arg(static_cast<int>(SegmentsToQueue.size()))
            .arg(static_cast<int>(Session.Segments.size()))
            .arg(EffectivePrefetchCount)
            .arg(bInitialPreloadPending ? QStringLiteral("true") : QStringLiteral("false")),
        Session.SessionId);
    for (const Domain::ReadingSegment& Segment : SegmentsToQueue)
    {
        RequestSegmentSynthesis(Segment);
    }
}

void ReadingSessionController::ConnectTtsClientSignals()
{
    connect(TtsClient.get(), &Services::TtsClientInterface::SegmentSynthesisStarted, this, &ReadingSessionController::HandleSegmentSynthesisStarted);
    connect(TtsClient.get(), &Services::TtsClientInterface::SegmentSynthesized, this, &ReadingSessionController::HandleSegmentSynthesized);
    connect(TtsClient.get(), &Services::TtsClientInterface::SegmentSynthesisFailed, this, &ReadingSessionController::HandleSegmentSynthesisFailed);
    connect(TtsClient.get(), &Services::TtsClientInterface::DebugTrace, this, &ReadingSessionController::DebugTrace);
}

void ReadingSessionController::ConnectPlaybackServiceSignals()
{
    connect(PlaybackService.get(), &Services::AudioPlaybackInterface::SegmentPlaybackStarted, this, &ReadingSessionController::HandleSegmentPlaybackStarted);
    connect(PlaybackService.get(), &Services::AudioPlaybackInterface::SegmentPlaybackPositionChanged, this, &ReadingSessionController::HandleSegmentPlaybackPositionChanged);
    connect(PlaybackService.get(), &Services::AudioPlaybackInterface::SegmentPlaybackFinished, this, &ReadingSessionController::HandleSegmentPlaybackFinished);
    connect(PlaybackService.get(), &Services::AudioPlaybackInterface::PlaybackErrorOccurred, this, &ReadingSessionController::HandlePlaybackErrorOccurred);
    connect(PlaybackService.get(), &Services::AudioPlaybackInterface::DebugTrace, this, &ReadingSessionController::DebugTrace);
}

void ReadingSessionController::TryPlayCurrentSegment()
{
    if (Session.SessionId.isEmpty() || Session.Segments.empty())
    {
        emit DebugTrace(QStringLiteral("TryPlayCurrentSegment completed: no active segments."), Session.SessionId);
        CompleteSession();
        return;
    }

    const QString CurrentSegmentId = Playlist.GetCurrentSegmentId();
    const Domain::ReadingSegment* CurrentSegment = FindSegment(CurrentSegmentId);
    if (bInitialPreloadPending)
    {
        if (!bIsInitialPreloadReady())
        {
            const int ReadyCount = CountReadyInitialPreloadSegments();
            const int TargetCount = GetInitialPreloadTargetCount();
            emit DebugTrace(
                QStringLiteral("TryPlayCurrentSegment waiting for initial preload: ready=%1 target=%2 current=%3")
                    .arg(ReadyCount)
                    .arg(TargetCount)
                    .arg(CurrentSegmentId),
                Session.SessionId);
            emit InitialPreloadProgressChanged(ReadyCount, TargetCount);
            SetPlaybackStatus(Domain::PlaybackStatus::Buffering);
            EnsurePrefetchWindow();
            return;
        }

        emit DebugTrace(
            QStringLiteral("Initial preload ready: ready=%1 target=%2")
                .arg(CountReadyInitialPreloadSegments())
                .arg(GetInitialPreloadTargetCount()),
            Session.SessionId);
        bInitialPreloadPending = false;
    }

    if (CurrentSegment != nullptr && CurrentSegment->Status == Domain::SegmentStatus::Failed)
    {
        if (bAutoSkipFailedSegments)
        {
            emit DebugTrace(
                QStringLiteral("TryPlayCurrentSegment skipping failed current segment: %1").arg(CurrentSegmentId),
                BuildSegmentContextId(Session.SessionId, CurrentSegmentId));
            SkipSegmentAndContinue(CurrentSegmentId, QStringLiteral("Segment is marked failed."));
            return;
        }

        emit DebugTrace(
            QStringLiteral("TryPlayCurrentSegment failed: current segment is marked failed: %1").arg(CurrentSegmentId),
            BuildSegmentContextId(Session.SessionId, CurrentSegmentId));
        SetPlaybackStatus(Domain::PlaybackStatus::Failed);
        emit ErrorOccurred(QStringLiteral("Segment is marked failed: %1").arg(CurrentSegmentId));
        return;
    }

    const QString CurrentSynthesisIdentity = Domain::BuildTtsSynthesisIdentity(CurrentSynthesisOptions);
    const std::optional<Domain::SegmentAudio> CurrentAudio = Playlist.FindCurrentAudio(AudioCache, CurrentSynthesisIdentity);
    if (!CurrentAudio.has_value())
    {
        emit DebugTrace(
            QStringLiteral("TryPlayCurrentSegment waiting for audio cache: segment=%1 status=%2")
                .arg(CurrentSegmentId)
                .arg(CurrentSegment != nullptr ? static_cast<int>(CurrentSegment->Status) : -1),
            BuildSegmentContextId(Session.SessionId, CurrentSegmentId));
        SetPlaybackStatus(Domain::PlaybackStatus::Buffering);
        EnsurePrefetchWindow();
        return;
    }

    const bool bIsSameSegmentPlaybackInFlight =
        ActivePlaybackSegmentId == CurrentAudio->SegmentId &&
        (bPlaybackStartPending || Session.Status == Domain::PlaybackStatus::Playing || Session.Status == Domain::PlaybackStatus::Paused);
    if (bIsSameSegmentPlaybackInFlight)
    {
        emit DebugTrace(
            QStringLiteral("TryPlayCurrentSegment ignored duplicate play request: segment=%1 pending=%2 status=%3")
                .arg(CurrentAudio->SegmentId)
                .arg(bPlaybackStartPending ? QStringLiteral("true") : QStringLiteral("false"))
                .arg(static_cast<int>(Session.Status)),
            BuildSegmentContextId(Session.SessionId, CurrentAudio->SegmentId));
        return;
    }

    qint64 StartPositionMs = 0;
    bool   bStartPaused    = false;
    if (bHasPendingSeek && PendingSeekSegmentId == CurrentAudio->SegmentId)
    {
        emit DebugTrace(
            QStringLiteral("TryPlayCurrentSegment applying pending seek: segment=%1 position=%2 paused=%3")
                .arg(CurrentAudio->SegmentId)
                .arg(PendingSeekPositionMs)
                .arg(bPendingSeekPaused ? QStringLiteral("true") : QStringLiteral("false")),
            BuildSegmentContextId(Session.SessionId, CurrentAudio->SegmentId));
        StartPositionMs      = PendingSeekPositionMs;
        bStartPaused         = bPendingSeekPaused;
        bHasPendingSeek      = false;
        bPendingSeekPaused   = false;
        PendingSeekPositionMs = 0;
        PendingSeekSegmentId.clear();
    }

    emit DebugTrace(
        QStringLiteral("TryPlayCurrentSegment starting playback: segment=%1 start=%2 paused=%3 audio=%4 duration=%5")
            .arg(CurrentAudio->SegmentId)
            .arg(StartPositionMs)
            .arg(bStartPaused ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(CurrentAudio->AudioPath)
            .arg(CurrentAudio->DurationMs),
        BuildSegmentContextId(Session.SessionId, CurrentAudio->SegmentId));
    ActivePlaybackSegmentId = CurrentAudio->SegmentId;
    bPlaybackStartPending   = true;
    PlaybackService->PlaySegment(CurrentAudio.value(), StartPositionMs, bStartPaused);
    if (bStartPaused)
    {
        SetPlaybackStatus(Domain::PlaybackStatus::Paused);
    }
}

void ReadingSessionController::RequestSegmentSynthesis(const Domain::ReadingSegment& Segment, bool bShouldEmitQueued)
{
    if (CurrentTtsQueueToken.isEmpty())
    {
        RotateTtsQueueToken(QStringLiteral("First synthesis request"));
    }

    const QString SynthesisIdentity = Domain::BuildTtsSynthesisIdentity(CurrentSynthesisOptions);
    emit DebugTrace(
        QStringLiteral("RequestSegmentSynthesis: segment=%1 index=%2 emitQueued=%3 statusBefore=%4 character=%5 language=%6 tone=%7 identity=%8 token=%9")
            .arg(Segment.SegmentId)
            .arg(Segment.Index)
            .arg(bShouldEmitQueued ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(static_cast<int>(Segment.Status))
            .arg(CurrentSynthesisOptions.CharacterId)
            .arg(CurrentSynthesisOptions.LanguageCode)
            .arg(CurrentSynthesisOptions.ToneId)
            .arg(SynthesisIdentity.left(12))
            .arg(CurrentTtsQueueToken),
        BuildSegmentContextId(Segment.SessionId, Segment.SegmentId));
    Scheduler.MarkQueued(Session, Segment.SegmentId);
    if (bShouldEmitQueued)
    {
        emit SegmentQueued(Segment.SegmentId, Segment.Index, Segment.Text);
    }

    Domain::TtsSegmentRequest Request;
    Request.RequestId = QStringLiteral("%1:%2").arg(Segment.SessionId, Segment.SegmentId);
    Request.Segment   = Segment;
    Request.Options   = CurrentSynthesisOptions;
    Request.SynthesisIdentity = SynthesisIdentity;
    Request.QueueToken        = CurrentTtsQueueToken;

    TtsClient->RequestSegment(Request);
}

void ReadingSessionController::ScheduleDeferredSessionSeek(
    const QString& TargetSegmentId,
    qint64 TargetPositionMs,
    bool bShouldStartPaused,
    const QString& Reason)
{
    if (Session.SessionId.isEmpty())
    {
        return;
    }

    if (!bHasDeferredSessionSeek)
    {
        bInitialPreloadPending = false;
        DeferredCancelledQueueToken = CurrentTtsQueueToken;
        TtsClient->CancelSession(Session.SessionId);
        CancelServerQueueTokenIfNeeded(
            DeferredCancelledQueueToken,
            BuildSegmentContextId(Session.SessionId, TargetSegmentId));
        if (!CurrentTtsQueueToken.isEmpty())
        {
            RotateTtsQueueToken(QStringLiteral("%1 preview").arg(Reason));
        }

        const int ResetSegmentCount = ResetPendingSynthesisSegments();
        emit DebugTrace(
            QStringLiteral("Deferred session seek cancelled active queue: target=%1 reset=%2 reason=%3 token=%4")
                .arg(TargetSegmentId)
                .arg(ResetSegmentCount)
                .arg(Reason)
                .arg(CurrentTtsQueueToken),
            BuildSegmentContextId(Session.SessionId, TargetSegmentId));
    }

    DeferredSeekSegmentId       = TargetSegmentId;
    DeferredSeekPositionMs      = TargetPositionMs;
    bDeferredSeekPaused         = bShouldStartPaused;
    DeferredSeekReason          = Reason;
    bHasDeferredSessionSeek     = true;
    PendingSeekSegmentId        = TargetSegmentId;
    PendingSeekPositionMs       = TargetPositionMs;
    bPendingSeekPaused          = bShouldStartPaused;
    bHasPendingSeek             = true;

    SetPlaybackStatus(Domain::PlaybackStatus::Buffering);
    DeferredSessionSeekTimer.start();

    emit DebugTrace(
        QStringLiteral("Deferred session seek queued: target=%1 position=%2 paused=%3 reason=%4")
            .arg(TargetSegmentId)
            .arg(TargetPositionMs)
            .arg(bShouldStartPaused ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(Reason),
        BuildSegmentContextId(Session.SessionId, TargetSegmentId));
}

void ReadingSessionController::CommitDeferredSessionSeek()
{
    if (!bHasDeferredSessionSeek || Session.SessionId.isEmpty())
    {
        ClearDeferredSessionSeek();
        return;
    }

    const QString TargetSegmentId       = DeferredSeekSegmentId;
    const qint64  TargetPositionMs      = DeferredSeekPositionMs;
    const bool    bShouldStartPaused    = bDeferredSeekPaused;
    const QString Reason                = DeferredSeekReason;
    const QString CancelledQueueToken   = DeferredCancelledQueueToken;

    bHasDeferredSessionSeek = false;
    DeferredSeekSegmentId.clear();
    DeferredSeekPositionMs = 0;
    bDeferredSeekPaused    = false;
    DeferredSeekReason.clear();
    DeferredCancelledQueueToken.clear();

    CancelServerQueueTokenIfNeeded(CancelledQueueToken, BuildSegmentContextId(Session.SessionId, TargetSegmentId));
    const int ResetSegmentCount = ResetPendingSynthesisSegments();

    PendingSeekSegmentId   = TargetSegmentId;
    PendingSeekPositionMs  = TargetPositionMs;
    bPendingSeekPaused     = bShouldStartPaused;
    bHasPendingSeek        = true;

    emit DebugTrace(
        QStringLiteral("Deferred session seek committed: target=%1 position=%2 reset=%3 reason=%4 token=%5")
            .arg(TargetSegmentId)
            .arg(TargetPositionMs)
            .arg(ResetSegmentCount)
            .arg(Reason)
            .arg(CurrentTtsQueueToken),
        BuildSegmentContextId(Session.SessionId, TargetSegmentId));

    EnsurePrefetchWindow();
    TryPlayCurrentSegment();
}

void ReadingSessionController::ClearDeferredSessionSeek()
{
    DeferredSessionSeekTimer.stop();
    bHasDeferredSessionSeek = false;
    DeferredSeekSegmentId.clear();
    DeferredSeekReason.clear();
    DeferredCancelledQueueToken.clear();
    DeferredSeekPositionMs = 0;
    bDeferredSeekPaused    = false;
}

void ReadingSessionController::CancelPendingSynthesisForJump(const QString& TargetSegmentId, const QString& Reason)
{
    if (Session.SessionId.isEmpty())
    {
        return;
    }

    const QString CancelledQueueToken = CurrentTtsQueueToken;
    bInitialPreloadPending = false;
    TtsClient->CancelSession(Session.SessionId);
    CancelServerQueueTokenIfNeeded(CancelledQueueToken, BuildSegmentContextId(Session.SessionId, TargetSegmentId));
    RotateTtsQueueToken(Reason);

    const int ResetSegmentCount = ResetPendingSynthesisSegments();

    emit DebugTrace(
        QStringLiteral("Cancelled pending synthesis for jump: target=%1 reset=%2 reason=%3 token=%4")
            .arg(TargetSegmentId)
            .arg(ResetSegmentCount)
            .arg(Reason)
            .arg(CurrentTtsQueueToken),
        BuildSegmentContextId(Session.SessionId, TargetSegmentId));
}

void ReadingSessionController::CancelServerQueueTokenIfNeeded(const QString& QueueToken, const QString& ContextId)
{
    if (QueueToken.isEmpty() || CancelledTtsQueueTokens.contains(QueueToken))
    {
        return;
    }

    CancelledTtsQueueTokens.insert(QueueToken);
    emit DebugTrace(
        QStringLiteral("Server queue-token cancel requested: token=%1").arg(QueueToken),
        ContextId);
    TtsClient->CancelQueueToken(Session.SessionId, QueueToken, CurrentSynthesisOptions.BackendApiUrl);
}

int ReadingSessionController::ResetPendingSynthesisSegments()
{
    int ResetSegmentCount = 0;
    for (Domain::ReadingSegment& Segment : Session.Segments)
    {
        const bool bIsPendingSynthesis =
            Segment.Status == Domain::SegmentStatus::Queued ||
            Segment.Status == Domain::SegmentStatus::Synthesizing;
        if (!bIsPendingSynthesis)
        {
            continue;
        }

        TtsRetryCounts.remove(Segment.SegmentId);
        Scheduler.MarkPending(Session, Segment.SegmentId);
        ++ResetSegmentCount;
    }

    emit DebugTrace(
        QStringLiteral("Reset pending synthesis segments: reset=%1").arg(ResetSegmentCount),
        Session.SessionId);
    return ResetSegmentCount;
}

void ReadingSessionController::RotateTtsQueueToken(const QString& Reason)
{
    ++TtsQueueGeneration;
    CurrentTtsQueueToken = QStringLiteral("%1:%2").arg(Session.SessionId, QString::number(TtsQueueGeneration));

    emit DebugTrace(
        QStringLiteral("TTS queue token rotated: token=%1 reason=%2")
            .arg(CurrentTtsQueueToken, Reason),
        Session.SessionId);
}

void ReadingSessionController::PublishCurrentSegmentPreview(const QString& SegmentId, qint64 SegmentPositionMs)
{
    const Domain::ReadingSegment* Segment = FindSegment(SegmentId);
    if (Segment == nullptr)
    {
        return;
    }

    const qint64 SafeSegmentPositionMs =
        std::clamp(SegmentPositionMs, qint64(0), GetSegmentDurationMs(*Segment));

    emit CurrentSegmentChanged(Segment->SegmentId, Segment->Index, Segment->Text);
    emit SegmentPlaybackPositionChanged(Segment->SegmentId, SafeSegmentPositionMs);
    emit SessionPlaybackPositionChanged(
        CalculateSessionPositionMs(Segment->SegmentId, SafeSegmentPositionMs),
        CalculateSessionDurationMs());
}

void ReadingSessionController::ResetSessionForSynthesisIdentityChange(
    const QString& PreviousSynthesisIdentity,
    const QString& NewSynthesisIdentity,
    Domain::ReadingRestartPosition Position)
{
    if (Session.SessionId.isEmpty() || Session.Segments.empty())
    {
        return;
    }

    const Domain::PlaybackStatus PreviousStatus = Session.Status;
    emit SessionProgressJumpRequested();
    emit DebugTrace(
        QStringLiteral("Synthesis identity changed: previous=%1 current=%2 status=%3; invalidating session audio.")
            .arg(PreviousSynthesisIdentity.left(12))
            .arg(NewSynthesisIdentity.left(12))
            .arg(static_cast<int>(PreviousStatus)),
        Session.SessionId);

    const QString CancelledQueueToken = CurrentTtsQueueToken;
    TtsClient->CancelSession(Session.SessionId);
    CancelServerQueueTokenIfNeeded(CancelledQueueToken, Session.SessionId);
    RotateTtsQueueToken(QStringLiteral("Synthesis identity changed"));
    AudioCache.ClearSession(Session.SessionId);
    TtsRetryCounts.clear();
    SkippedSegmentIds.clear();
    PlaybackService->Stop();
    ActivePlaybackSegmentId.clear();
    bPlaybackStartPending = false;
    bHasPendingSeek       = false;
    PendingSeekSegmentId.clear();
    PendingSeekPositionMs = 0;
    bPendingSeekPaused    = false;

    for (Domain::ReadingSegment& Segment : Session.Segments)
    {
        Segment.DurationMs = 0;
        Segment.Status     = Domain::SegmentStatus::Pending;
    }

    if (Position == Domain::ReadingRestartPosition::FromBeginning)
    {
        Playlist.SetCurrentSegmentId(Session.Segments.front().SegmentId);
    }

    PublishCurrentSegmentPreview(Playlist.GetCurrentSegmentId(), 0);

    const bool bShouldResumeReading =
        PreviousStatus == Domain::PlaybackStatus::RequestingTts ||
        PreviousStatus == Domain::PlaybackStatus::Buffering ||
        PreviousStatus == Domain::PlaybackStatus::Playing ||
        PreviousStatus == Domain::PlaybackStatus::Paused ||
        PreviousStatus == Domain::PlaybackStatus::Failed;

    if (!bShouldResumeReading)
    {
        SetPlaybackStatus(Domain::PlaybackStatus::Idle);
        return;
    }

    SetPlaybackStatus(Domain::PlaybackStatus::Buffering);
    EnsurePrefetchWindow();
    TryPlayCurrentSegment();
}

void ReadingSessionController::SkipSegmentAndContinue(const QString& SegmentId, const QString& Message)
{
    const Domain::ReadingSegment* Segment = FindSegment(SegmentId);
    const int SegmentIndex = Segment != nullptr ? Segment->Index : -1;

    TtsRetryCounts.remove(SegmentId);
    Scheduler.MarkFailed(Session, SegmentId);
    emit DebugTrace(
        QStringLiteral("SkipSegmentAndContinue: segment=%1 index=%2 message=%3")
            .arg(SegmentId)
            .arg(SegmentIndex)
            .arg(Message),
        BuildSegmentContextId(Session.SessionId, SegmentId));
    if (!SkippedSegmentIds.contains(SegmentId))
    {
        SkippedSegmentIds.insert(SegmentId);
        emit SegmentSkipped(SegmentId, SegmentIndex, Message);
    }

    if (Playlist.GetCurrentSegmentId() != SegmentId)
    {
        if (bInitialPreloadPending && bIsInitialPreloadReady())
        {
            TryPlayCurrentSegment();
        }

        return;
    }

    const std::optional<QString> NextSegmentId = Playlist.GetNextSegmentId();
    if (!NextSegmentId.has_value())
    {
        CompleteSession();
        return;
    }

    SetCurrentSegmentId(NextSegmentId.value());
    ActivePlaybackSegmentId.clear();
    bPlaybackStartPending = false;
    SetPlaybackStatus(Domain::PlaybackStatus::Buffering);
    EnsurePrefetchWindow();
    TryPlayCurrentSegment();
}

void ReadingSessionController::CompleteSession()
{
    emit DebugTrace(
        QStringLiteral("CompleteSession: session=%1 duration=%2")
            .arg(Session.SessionId)
            .arg(CalculateSessionDurationMs()),
        Session.SessionId);
    PlaybackService->Stop();
    ActivePlaybackSegmentId.clear();
    bPlaybackStartPending = false;
    SetPlaybackStatus(Domain::PlaybackStatus::Completed);
    emit SessionPlaybackPositionChanged(CalculateSessionDurationMs(), CalculateSessionDurationMs());

    if (!Session.SessionId.isEmpty())
    {
        emit SessionCompleted(Session.SessionId);
    }
}

void ReadingSessionController::SetPlaybackStatus(Domain::PlaybackStatus NewStatus)
{
    if (Session.Status == NewStatus)
    {
        return;
    }

    emit DebugTrace(
        QStringLiteral("Playback status changed: %1 -> %2")
            .arg(static_cast<int>(Session.Status))
            .arg(static_cast<int>(NewStatus)),
        Session.SessionId);
    Session.Status = NewStatus;
    emit PlaybackStatusChanged(Session.Status);
}

int ReadingSessionController::CountReadyInitialPreloadSegments() const
{
    const int TargetCount = GetInitialPreloadTargetCount();
    const QString SynthesisIdentity = Domain::BuildTtsSynthesisIdentity(CurrentSynthesisOptions);

    int ReadyCount = 0;
    for (int SegmentIndex = 0; SegmentIndex < TargetCount; ++SegmentIndex)
    {
        const Domain::ReadingSegment& Segment = Session.Segments[static_cast<std::size_t>(SegmentIndex)];
        const bool bHasReadyAudio = AudioCache.bHasAudio(Session.SessionId, Segment.SegmentId, SynthesisIdentity);
        const bool bCanTreatFailedAsReady = bAutoSkipFailedSegments && Segment.Status == Domain::SegmentStatus::Failed;
        if (!bHasReadyAudio && !bCanTreatFailedAsReady)
        {
            continue;
        }

        ++ReadyCount;
    }

    return ReadyCount;
}

int ReadingSessionController::GetInitialPreloadTargetCount() const
{
    if (Session.Segments.empty())
    {
        return 0;
    }

    return std::min(InitialPreloadCount, static_cast<int>(Session.Segments.size()));
}

bool ReadingSessionController::bIsInitialPreloadReady() const
{
    const int TargetCount = GetInitialPreloadTargetCount();
    return TargetCount <= 1 || CountReadyInitialPreloadSegments() >= TargetCount;
}

qint64 ReadingSessionController::GetSegmentDurationMs(const Domain::ReadingSegment& Segment) const
{
    return Services::SegmentDurationEstimator::ResolveDurationMs(Segment, CurrentSynthesisOptions);
}

qint64 ReadingSessionController::CalculateSessionDurationMs() const
{
    qint64 DurationMs = 0;
    for (const Domain::ReadingSegment& Segment : Session.Segments)
    {
        DurationMs += GetSegmentDurationMs(Segment);
    }

    return DurationMs;
}

qint64 ReadingSessionController::CalculateSessionPositionMs(const QString& SegmentId, qint64 SegmentPositionMs) const
{
    qint64 PositionMs = 0;
    for (const Domain::ReadingSegment& Segment : Session.Segments)
    {
        if (Segment.SegmentId == SegmentId)
        {
            return PositionMs + std::clamp(SegmentPositionMs, qint64(0), GetSegmentDurationMs(Segment));
        }

        PositionMs += GetSegmentDurationMs(Segment);
    }

    return PositionMs;
}

bool ReadingSessionController::bIsActiveSession(const QString& SessionId) const
{
    return !Session.SessionId.isEmpty() && Session.SessionId == SessionId;
}

bool ReadingSessionController::bIsSegmentAwaitingSynthesis(const Domain::ReadingSegment& Segment) const
{
    return Segment.Status == Domain::SegmentStatus::Queued ||
        Segment.Status == Domain::SegmentStatus::Synthesizing;
}

bool ReadingSessionController::SetCurrentSegmentId(const QString& SegmentId)
{
    if (!Playlist.SetCurrentSegmentId(SegmentId))
    {
        emit DebugTrace(
            QStringLiteral("SetCurrentSegmentId failed: playlist rejected segment=%1").arg(SegmentId),
            BuildSegmentContextId(Session.SessionId, SegmentId));
        return false;
    }

    const int SegmentIndex = FindSegmentIndex(SegmentId);
    if (SegmentIndex < 0)
    {
        emit DebugTrace(
            QStringLiteral("SetCurrentSegmentId failed: segment not found=%1").arg(SegmentId),
            BuildSegmentContextId(Session.SessionId, SegmentId));
        return false;
    }

    emit DebugTrace(
        QStringLiteral("Current segment set: segment=%1 index=%2")
            .arg(SegmentId)
            .arg(SegmentIndex),
        BuildSegmentContextId(Session.SessionId, SegmentId));
    Session.CurrentSegmentIndex = SegmentIndex;
    return true;
}

int ReadingSessionController::FindSegmentIndex(const QString& SegmentId) const
{
    for (int SegmentIndex = 0; SegmentIndex < static_cast<int>(Session.Segments.size()); ++SegmentIndex)
    {
        if (Session.Segments[static_cast<std::size_t>(SegmentIndex)].SegmentId == SegmentId)
        {
            return SegmentIndex;
        }
    }

    return -1;
}

const Domain::ReadingSegment* ReadingSessionController::FindSegment(const QString& SegmentId) const
{
    const int SegmentIndex = FindSegmentIndex(SegmentId);
    if (SegmentIndex < 0)
    {
        return nullptr;
    }

    return &Session.Segments[static_cast<std::size_t>(SegmentIndex)];
}
}
