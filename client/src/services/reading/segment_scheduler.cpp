#include "services/reading/segment_scheduler.h"

#include <algorithm>
#include <cstddef>

namespace MaidWhisper::Services
{
void SegmentScheduler::SetPrefetchCount(int NewPrefetchCount)
{
    PrefetchCount = std::max(0, NewPrefetchCount);
}

int SegmentScheduler::GetPrefetchCount() const
{
    return PrefetchCount;
}

std::vector<Domain::ReadingSegment> SegmentScheduler::GetSegmentsToQueue(const Domain::ReadingSession& Session) const
{
    return GetSegmentsToQueue(Session, PrefetchCount);
}

std::vector<Domain::ReadingSegment> SegmentScheduler::GetSegmentsToQueue(const Domain::ReadingSession& Session, int OverridePrefetchCount) const
{
    std::vector<Domain::ReadingSegment> SegmentsToQueue;

    if (Session.Segments.empty())
    {
        return SegmentsToQueue;
    }

    const int StartIndex = std::max(0, Session.CurrentSegmentIndex);
    const int LastIndex  = std::min(static_cast<int>(Session.Segments.size()) - 1, StartIndex + std::max(0, OverridePrefetchCount));

    for (int SegmentIndex = StartIndex; SegmentIndex <= LastIndex; ++SegmentIndex)
    {
        const Domain::ReadingSegment& Segment = Session.Segments[static_cast<std::size_t>(SegmentIndex)];
        if (bCanQueue(Segment))
        {
            SegmentsToQueue.push_back(Segment);
        }
    }

    return SegmentsToQueue;
}

void SegmentScheduler::MarkQueued(Domain::ReadingSession& Session, const QString& SegmentId) const
{
    Domain::ReadingSegment* Segment = FindSegment(Session, SegmentId);
    if (Segment != nullptr)
    {
        Segment->Status = Domain::SegmentStatus::Queued;
    }
}

void SegmentScheduler::MarkSynthesizing(Domain::ReadingSession& Session, const QString& SegmentId) const
{
    Domain::ReadingSegment* Segment = FindSegment(Session, SegmentId);
    if (Segment != nullptr)
    {
        Segment->Status = Domain::SegmentStatus::Synthesizing;
    }
}

void SegmentScheduler::MarkReady(Domain::ReadingSession& Session, const QString& SegmentId, qint64 DurationMs) const
{
    Domain::ReadingSegment* Segment = FindSegment(Session, SegmentId);
    if (Segment != nullptr)
    {
        Segment->DurationMs = DurationMs;
        Segment->Status     = Domain::SegmentStatus::Ready;
    }
}

void SegmentScheduler::MarkPlaying(Domain::ReadingSession& Session, const QString& SegmentId) const
{
    Domain::ReadingSegment* Segment = FindSegment(Session, SegmentId);
    if (Segment != nullptr)
    {
        Segment->Status = Domain::SegmentStatus::Playing;
    }
}

void SegmentScheduler::MarkPlayed(Domain::ReadingSession& Session, const QString& SegmentId) const
{
    Domain::ReadingSegment* Segment = FindSegment(Session, SegmentId);
    if (Segment != nullptr)
    {
        Segment->Status = Domain::SegmentStatus::Played;
    }
}

void SegmentScheduler::MarkFailed(Domain::ReadingSession& Session, const QString& SegmentId) const
{
    Domain::ReadingSegment* Segment = FindSegment(Session, SegmentId);
    if (Segment != nullptr)
    {
        Segment->Status = Domain::SegmentStatus::Failed;
    }
}

void SegmentScheduler::MarkPending(Domain::ReadingSession& Session, const QString& SegmentId) const
{
    Domain::ReadingSegment* Segment = FindSegment(Session, SegmentId);
    if (Segment != nullptr)
    {
        Segment->DurationMs = 0;
        Segment->Status     = Domain::SegmentStatus::Pending;
    }
}

Domain::ReadingSegment* SegmentScheduler::FindSegment(Domain::ReadingSession& Session, const QString& SegmentId)
{
    for (Domain::ReadingSegment& Segment : Session.Segments)
    {
        if (Segment.SegmentId == SegmentId)
        {
            return &Segment;
        }
    }

    return nullptr;
}

bool SegmentScheduler::bCanQueue(const Domain::ReadingSegment& Segment)
{
    return Segment.Status == Domain::SegmentStatus::Pending;
}
}
