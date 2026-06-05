#pragma once

#include "domain/reading/reading_session.h"

#include <QObject>
#include <QString>

namespace MaidWhisper::Services
{
class AudioPlaybackInterface : public QObject
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit AudioPlaybackInterface(QObject* Parent = nullptr)
        : QObject(Parent)
    {
    }

    ~AudioPlaybackInterface() override = default;

    // === Playback ===
    virtual void PlaySegment(const Domain::SegmentAudio& Audio, qint64 StartPositionMs = 0, bool bStartPaused = false) = 0;
    virtual void Pause() = 0;
    virtual void Resume() = 0;
    virtual void Stop() = 0;
    virtual void SeekToPosition(qint64 PositionMs) = 0;
    virtual void SeekBy(qint64 OffsetMs) = 0;
    virtual void SetPlaybackRate(double NewPlaybackRate) = 0;
    virtual double GetPlaybackRate() const = 0;
    virtual void SetVoiceRate(double NewVoiceRate) = 0;
    virtual double GetVoiceRate() const = 0;
    virtual void SetVolume(double NewVolume) = 0;
    virtual double GetVolume() const = 0;
    virtual void SetMuted(bool bNewMuted) = 0;
    virtual bool bIsMuted() const = 0;
    virtual qint64 GetCurrentPositionMs() const = 0;
    virtual qint64 GetCurrentDurationMs() const = 0;
    virtual bool bCanSeek() const = 0;

signals:
    void SegmentPlaybackStarted(const QString& SegmentId);
    void SegmentPlaybackPositionChanged(const QString& SegmentId, qint64 PositionMs);
    void SegmentPlaybackFinished(const QString& SegmentId);
    void PlaybackPaused();
    void PlaybackResumed();
    void PlaybackStopped();
    void PlaybackErrorOccurred(const QString& SegmentId, const QString& Message);
    void DebugTrace(const QString& Message, const QString& ContextId);
};
}
