#pragma once

#include <QByteArray>
#include <QString>

#include <vector>

namespace MaidWhisper::Domain
{
enum class PlaybackStatus
{
    Idle,
    Capturing,
    Segmenting,
    RequestingTts,
    Buffering,
    Playing,
    Paused,
    Completed,
    Failed,
};

enum class SegmentStatus
{
    Pending,
    Queued,
    Synthesizing,
    Ready,
    Playing,
    Played,
    Failed,
};

struct ReadingSegment
{
    QString       SessionId;
    QString       SegmentId;
    int           Index      = 0;
    QString       Text;
    qint64        StartMs    = 0;
    qint64        DurationMs = 0;
    SegmentStatus Status     = SegmentStatus::Pending;
};

struct SegmentAudio
{
    QString    SessionId;
    QString    SegmentId;
    QString    SynthesisIdentity;
    QString    QueueToken;
    QString    AudioPath;
    QByteArray AudioData;
    qint64     DurationMs = 0;
};

struct ReadingSession
{
    QString                     SessionId;
    QString                     SourceText;
    std::vector<ReadingSegment> Segments;
    int                         CurrentSegmentIndex = 0;
    PlaybackStatus              Status              = PlaybackStatus::Idle;
};
}
