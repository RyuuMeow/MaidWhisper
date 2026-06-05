#pragma once

#include "domain/reading/reading_session.h"
#include "services/playback/audio_playback_interface.h"

#include <QTimer>

namespace MaidWhisper::Services
{
class MockAudioPlaybackService final : public AudioPlaybackInterface
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit MockAudioPlaybackService(QObject* Parent = nullptr);

    // === Playback ===
    void PlaySegment(const Domain::SegmentAudio& Audio, qint64 StartPositionMs = 0, bool bStartPaused = false) override;
    void Pause() override;
    void Resume() override;
    void Stop() override;
    void SeekToPosition(qint64 PositionMs) override;
    void SeekBy(qint64 OffsetMs) override;
    void SetPlaybackRate(double NewPlaybackRate) override;
    double GetPlaybackRate() const override;
    void SetVoiceRate(double NewVoiceRate) override;
    double GetVoiceRate() const override;
    void SetVolume(double NewVolume) override;
    double GetVolume() const override;
    void SetMuted(bool bNewMuted) override;
    bool bIsMuted() const override;
    qint64 GetCurrentPositionMs() const override;
    qint64 GetCurrentDurationMs() const override;
    bool bCanSeek() const override;

private:
    // === Playback Tick ===
    void HandlePlaybackTick();

    // === State ===
    QTimer               PlaybackTimer;
    Domain::SegmentAudio CurrentAudio;
    qint64               CurrentPositionMs = 0;
    double               PlaybackRate      = 1.0;
    double               VoiceRate         = 1.0;
    double               Volume            = 1.0;
    bool                 bHasCurrentAudio  = false;
    bool                 bIsPaused         = false;
    bool                 bMuted            = false;
};
}
