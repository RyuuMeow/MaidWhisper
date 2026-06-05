#include "services/playback/mock_audio_playback_service.h"

#include <algorithm>

namespace MaidWhisper::Services
{
namespace
{
constexpr int PlaybackTickIntervalMs = 80;
constexpr int SimulatedStepMs        = 400;
}

MockAudioPlaybackService::MockAudioPlaybackService(QObject* Parent)
    : AudioPlaybackInterface(Parent)
{
    PlaybackTimer.setInterval(PlaybackTickIntervalMs);
    connect(&PlaybackTimer, &QTimer::timeout, this, &MockAudioPlaybackService::HandlePlaybackTick);
}

void MockAudioPlaybackService::PlaySegment(const Domain::SegmentAudio& Audio, qint64 StartPositionMs, bool bStartPaused)
{
    PlaybackTimer.stop();

    CurrentAudio       = Audio;
    CurrentPositionMs  = std::clamp(StartPositionMs, qint64(0), GetCurrentDurationMs());
    bHasCurrentAudio   = true;
    bIsPaused          = bStartPaused;

    emit SegmentPlaybackStarted(CurrentAudio.SegmentId);
    emit SegmentPlaybackPositionChanged(CurrentAudio.SegmentId, CurrentPositionMs);

    if (bIsPaused)
    {
        emit PlaybackPaused();
        return;
    }

    PlaybackTimer.start();
}

void MockAudioPlaybackService::Pause()
{
    if (!bHasCurrentAudio || bIsPaused)
    {
        return;
    }

    bIsPaused = true;
    PlaybackTimer.stop();
    emit PlaybackPaused();
}

void MockAudioPlaybackService::Resume()
{
    if (!bHasCurrentAudio || !bIsPaused)
    {
        return;
    }

    bIsPaused = false;
    PlaybackTimer.start();
    emit PlaybackResumed();
}

void MockAudioPlaybackService::Stop()
{
    if (!bHasCurrentAudio)
    {
        return;
    }

    PlaybackTimer.stop();
    bHasCurrentAudio  = false;
    bIsPaused         = false;
    CurrentPositionMs = 0;
    emit PlaybackStopped();
}

void MockAudioPlaybackService::SeekToPosition(qint64 PositionMs)
{
    if (!bCanSeek())
    {
        return;
    }

    const qint64 DurationMs = GetCurrentDurationMs();
    CurrentPositionMs      = std::clamp(PositionMs, qint64(0), DurationMs);

    emit SegmentPlaybackPositionChanged(CurrentAudio.SegmentId, CurrentPositionMs);

    if (CurrentPositionMs >= DurationMs && !bIsPaused)
    {
        const QString FinishedSegmentId = CurrentAudio.SegmentId;
        PlaybackTimer.stop();
        bHasCurrentAudio  = false;
        bIsPaused         = false;
        CurrentPositionMs = 0;

        emit SegmentPlaybackFinished(FinishedSegmentId);
    }
}

void MockAudioPlaybackService::SeekBy(qint64 OffsetMs)
{
    SeekToPosition(CurrentPositionMs + OffsetMs);
}

void MockAudioPlaybackService::SetPlaybackRate(double NewPlaybackRate)
{
    PlaybackRate = std::clamp(NewPlaybackRate, 0.25, 4.0);
}

double MockAudioPlaybackService::GetPlaybackRate() const
{
    return PlaybackRate;
}

void MockAudioPlaybackService::SetVoiceRate(double NewVoiceRate)
{
    VoiceRate = std::clamp(NewVoiceRate, 0.6, 1.5);
}

double MockAudioPlaybackService::GetVoiceRate() const
{
    return VoiceRate;
}

void MockAudioPlaybackService::SetVolume(double NewVolume)
{
    Volume = std::clamp(NewVolume, 0.0, 1.0);
}

double MockAudioPlaybackService::GetVolume() const
{
    return Volume;
}

void MockAudioPlaybackService::SetMuted(bool bNewMuted)
{
    bMuted = bNewMuted;
}

bool MockAudioPlaybackService::bIsMuted() const
{
    return bMuted;
}

qint64 MockAudioPlaybackService::GetCurrentPositionMs() const
{
    return CurrentPositionMs;
}

qint64 MockAudioPlaybackService::GetCurrentDurationMs() const
{
    return CurrentAudio.DurationMs > 0 ? CurrentAudio.DurationMs : 1000;
}

bool MockAudioPlaybackService::bCanSeek() const
{
    return bHasCurrentAudio;
}

void MockAudioPlaybackService::HandlePlaybackTick()
{
    if (!bHasCurrentAudio || bIsPaused)
    {
        return;
    }

    const qint64 DurationMs = GetCurrentDurationMs();
    const qint64 StepMs = static_cast<qint64>(
        static_cast<double>(SimulatedStepMs) * PlaybackRate * VoiceRate);

    CurrentPositionMs = std::min(DurationMs, CurrentPositionMs + StepMs);
    emit SegmentPlaybackPositionChanged(CurrentAudio.SegmentId, CurrentPositionMs);

    if (CurrentPositionMs >= DurationMs)
    {
        const QString FinishedSegmentId = CurrentAudio.SegmentId;
        PlaybackTimer.stop();
        bHasCurrentAudio  = false;
        bIsPaused         = false;
        CurrentPositionMs = 0;

        emit SegmentPlaybackFinished(FinishedSegmentId);
    }
}
}
