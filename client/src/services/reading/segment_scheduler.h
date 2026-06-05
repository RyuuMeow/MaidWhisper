#pragma once

#include "domain/reading/reading_session.h"

#include <QString>

#include <vector>

namespace MaidWhisper::Services
{
class SegmentScheduler final
{
public:
    // === Configuration ===
    void SetPrefetchCount(int NewPrefetchCount);
    int GetPrefetchCount() const;

    // === Scheduling ===
    std::vector<Domain::ReadingSegment> GetSegmentsToQueue(const Domain::ReadingSession& Session) const;
    std::vector<Domain::ReadingSegment> GetSegmentsToQueue(const Domain::ReadingSession& Session, int OverridePrefetchCount) const;

    void MarkQueued(Domain::ReadingSession& Session, const QString& SegmentId) const;
    void MarkSynthesizing(Domain::ReadingSession& Session, const QString& SegmentId) const;
    void MarkReady(Domain::ReadingSession& Session, const QString& SegmentId, qint64 DurationMs) const;
    void MarkPlaying(Domain::ReadingSession& Session, const QString& SegmentId) const;
    void MarkPlayed(Domain::ReadingSession& Session, const QString& SegmentId) const;
    void MarkFailed(Domain::ReadingSession& Session, const QString& SegmentId) const;
    void MarkPending(Domain::ReadingSession& Session, const QString& SegmentId) const;

private:
    // === Helpers ===
    static Domain::ReadingSegment* FindSegment(Domain::ReadingSession& Session, const QString& SegmentId);
    static bool bCanQueue(const Domain::ReadingSegment& Segment);

    // === State ===
    int PrefetchCount = 3;
};
}
