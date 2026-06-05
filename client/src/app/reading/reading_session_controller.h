#pragma once

#include "domain/reading/reading_restart.h"
#include "domain/reading/reading_session.h"
#include "domain/tts/tts_request.h"
#include "parser/text/text_segmenter.h"
#include "services/reading/segment_audio_cache.h"
#include "services/reading/segment_playlist.h"
#include "services/reading/segment_scheduler.h"

#include <QObject>
#include <QHash>
#include <QSet>
#include <QString>
#include <QTimer>

#include <memory>

namespace MaidWhisper::Services
{
class AudioPlaybackInterface;
class TtsClientInterface;
}

namespace MaidWhisper::App
{
class ReadingSessionController final : public QObject
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit ReadingSessionController(QObject* Parent = nullptr);
    ReadingSessionController(
        std::unique_ptr<Services::TtsClientInterface> NewTtsClient,
        std::unique_ptr<Services::AudioPlaybackInterface> NewPlaybackService,
        QObject* Parent = nullptr);
    ~ReadingSessionController() override;

    // === Session Control ===
    void StartFromText(const QString& Text, Parser::SegmentationLevel Level = Parser::SegmentationLevel::MixedPause);
    void Pause();
    void Resume();
    void Replay();
    void Stop(const QString& Reason = QString());
    void SeekToNextSegment();
    void SeekToPreviousSegment();
    void SeekToSegment(int SegmentIndex);
    void SeekCurrentSegmentBy(qint64 OffsetMs);
    void SeekCurrentSegmentToRatio(double Ratio);
    void SeekSessionToRatio(double Ratio);
    void SetPlaybackRate(double NewPlaybackRate);
    void SetVolume(double NewVolume);
    void SetMuted(bool bNewMuted);
    void RetryCurrentSegment();
    void SetSynthesisOptions(const Domain::TtsSynthesisOptions& Options);
    void UpdateSynthesisOptions(const Domain::TtsSynthesisOptions& Options);
    void RestartSynthesis(Domain::ReadingRestartPosition Position);
    void SetSegmentRecoveryPolicy(int NewMaxTtsRetryCount, bool bNewAutoSkipFailedSegments);
    void SetPreloadPolicy(int NewInitialPreloadCount, int NewMidReadPrefetchCount);
    void SetTtsClient(std::unique_ptr<Services::TtsClientInterface> NewTtsClient);
    void SetPlaybackService(std::unique_ptr<Services::AudioPlaybackInterface> NewPlaybackService);

    // === State ===
    const Domain::ReadingSession& GetSession() const;
    const Domain::TtsSynthesisOptions& GetSynthesisOptions() const;

signals:
    void SessionCreated(const MaidWhisper::Domain::ReadingSession& Session);
    void PlaybackStatusChanged(MaidWhisper::Domain::PlaybackStatus Status);
    void SegmentQueued(const QString& SegmentId, int SegmentIndex, const QString& Text);
    void SegmentReady(const QString& SegmentId, const QString& AudioPath, qint64 DurationMs);
    void InitialPreloadProgressChanged(int ReadyCount, int TargetCount);
    void CurrentSegmentChanged(const QString& SegmentId, int SegmentIndex, const QString& Text);
    void SegmentPlaybackPositionChanged(const QString& SegmentId, qint64 PositionMs);
    void SessionProgressJumpRequested();
    void SessionPlaybackPositionChanged(qint64 PositionMs, qint64 DurationMs);
    void SessionCancelled(const QString& SessionId, const QString& Reason);
    void SegmentRetryRequested(const QString& SegmentId, int SegmentIndex, const QString& Text);
    void SegmentRetrying(const QString& SegmentId, int SegmentIndex, int RetryAttempt, int MaxRetryCount, const QString& Message);
    void SegmentSkipped(const QString& SegmentId, int SegmentIndex, const QString& Message);
    void SessionCompleted(const QString& SessionId);
    void ErrorOccurred(const QString& Message);
    void DebugTrace(const QString& Message, const QString& ContextId);

private slots:
    // === TTS Events ===
    void HandleSegmentSynthesisStarted(const QString& SessionId, const QString& SegmentId);
    void HandleSegmentSynthesized(const MaidWhisper::Domain::SegmentAudio& Audio);
    void HandleSegmentSynthesisFailed(const QString& SessionId, const QString& SegmentId, const QString& Message);

    // === Playback Events ===
    void HandleSegmentPlaybackStarted(const QString& SegmentId);
    void HandleSegmentPlaybackPositionChanged(const QString& SegmentId, qint64 PositionMs);
    void HandleSegmentPlaybackFinished(const QString& SegmentId);
    void HandlePlaybackErrorOccurred(const QString& SegmentId, const QString& Message);

private:
    // === Flow ===
    void ConnectTtsClientSignals();
    void ConnectPlaybackServiceSignals();
    void EnsurePrefetchWindow();
    void RequestSegmentSynthesis(const Domain::ReadingSegment& Segment, bool bShouldEmitQueued = true);
    void TryPlayCurrentSegment();
    void ScheduleDeferredSessionSeek(
        const QString& TargetSegmentId,
        qint64 TargetPositionMs,
        bool bShouldStartPaused,
        const QString& Reason);
    void CommitDeferredSessionSeek();
    void ClearDeferredSessionSeek();
    void CancelPendingSynthesisForJump(const QString& TargetSegmentId, const QString& Reason);
    void CancelServerQueueTokenIfNeeded(const QString& QueueToken, const QString& ContextId);
    int ResetPendingSynthesisSegments();
    void RotateTtsQueueToken(const QString& Reason);
    void PublishCurrentSegmentPreview(const QString& SegmentId, qint64 SegmentPositionMs);
    void ResetSessionForSynthesisIdentityChange(
        const QString& PreviousSynthesisIdentity,
        const QString& NewSynthesisIdentity,
        Domain::ReadingRestartPosition Position = Domain::ReadingRestartPosition::PreserveCurrentSegment);
    void SkipSegmentAndContinue(const QString& SegmentId, const QString& Message);
    void CompleteSession();
    void SetPlaybackStatus(Domain::PlaybackStatus NewStatus);
    int CountReadyInitialPreloadSegments() const;
    int GetInitialPreloadTargetCount() const;
    bool bIsInitialPreloadReady() const;
    qint64 GetSegmentDurationMs(const Domain::ReadingSegment& Segment) const;
    qint64 CalculateSessionDurationMs() const;
    qint64 CalculateSessionPositionMs(const QString& SegmentId, qint64 SegmentPositionMs) const;

    // === Segment Helpers ===
    bool bIsActiveSession(const QString& SessionId) const;
    bool bIsSegmentAwaitingSynthesis(const Domain::ReadingSegment& Segment) const;
    bool SetCurrentSegmentId(const QString& SegmentId);
    int FindSegmentIndex(const QString& SegmentId) const;
    const Domain::ReadingSegment* FindSegment(const QString& SegmentId) const;

    // === State ===
    Domain::ReadingSession                            Session;
    Services::SegmentScheduler                        Scheduler;
    Services::SegmentAudioCache                       AudioCache;
    Services::SegmentPlaylist                         Playlist;
    std::unique_ptr<Services::TtsClientInterface>     TtsClient;
    std::unique_ptr<Services::AudioPlaybackInterface> PlaybackService;
    QTimer                                            DeferredSessionSeekTimer;
    QHash<QString, int>                               TtsRetryCounts;
    QSet<QString>                                     SkippedSegmentIds;
    QSet<QString>                                     CancelledTtsQueueTokens;
    QString                                           ActivePlaybackSegmentId;
    QString                                           PendingSeekSegmentId;
    QString                                           DeferredSeekSegmentId;
    QString                                           DeferredSeekReason;
    QString                                           DeferredCancelledQueueToken;
    qint64                                            PendingSeekPositionMs = 0;
    qint64                                            DeferredSeekPositionMs = 0;
    Domain::TtsSynthesisOptions                       CurrentSynthesisOptions;
    QString                                           CurrentTtsQueueToken;
    double                                            PlaybackRate            = 1.0;
    double                                            PlaybackVolume          = 1.0;
    int                                               MaxTtsRetryCount       = 2;
    int                                               InitialPreloadCount    = 1;
    int                                               MidReadPrefetchCount   = 3;
    int                                               TtsQueueGeneration     = 0;
    bool                                              bHasPendingSeek        = false;
    bool                                              bHasDeferredSessionSeek = false;
    bool                                              bPendingSeekPaused     = false;
    bool                                              bDeferredSeekPaused    = false;
    bool                                              bPlaybackStartPending  = false;
    bool                                              bInitialPreloadPending = false;
    bool                                              bAutoSkipFailedSegments = true;
    bool                                              bPlaybackMuted         = false;
};
}
