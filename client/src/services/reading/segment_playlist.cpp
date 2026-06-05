#include "services/reading/segment_playlist.h"

#include <cstddef>

namespace MaidWhisper::Services
{
void SegmentPlaylist::LoadSession(const Domain::ReadingSession& Session)
{
    SessionId = Session.SessionId;
    SegmentIds.clear();
    SegmentIds.reserve(Session.Segments.size());

    for (const Domain::ReadingSegment& Segment : Session.Segments)
    {
        SegmentIds.push_back(Segment.SegmentId);
    }

    CurrentIndex = SegmentIds.empty() ? -1 : 0;
}

void SegmentPlaylist::Clear()
{
    SessionId.clear();
    SegmentIds.clear();
    CurrentIndex = -1;
}

bool SegmentPlaylist::SetCurrentSegmentId(const QString& SegmentId)
{
    const std::optional<int> FoundIndex = FindIndex(SegmentId);
    if (!FoundIndex.has_value())
    {
        return false;
    }

    CurrentIndex = FoundIndex.value();
    return true;
}

QString SegmentPlaylist::GetCurrentSegmentId() const
{
    if (CurrentIndex < 0 || CurrentIndex >= static_cast<int>(SegmentIds.size()))
    {
        return {};
    }

    return SegmentIds[static_cast<std::size_t>(CurrentIndex)];
}

std::optional<QString> SegmentPlaylist::GetNextSegmentId() const
{
    const int NextIndex = CurrentIndex + 1;
    if (NextIndex < 0 || NextIndex >= static_cast<int>(SegmentIds.size()))
    {
        return std::nullopt;
    }

    return SegmentIds[static_cast<std::size_t>(NextIndex)];
}

std::optional<QString> SegmentPlaylist::GetPreviousSegmentId() const
{
    const int PreviousIndex = CurrentIndex - 1;
    if (PreviousIndex < 0 || PreviousIndex >= static_cast<int>(SegmentIds.size()))
    {
        return std::nullopt;
    }

    return SegmentIds[static_cast<std::size_t>(PreviousIndex)];
}

bool SegmentPlaylist::bIsCurrentSegmentReady(const SegmentAudioCache& AudioCache, const QString& SynthesisIdentity) const
{
    const QString CurrentSegmentId = GetCurrentSegmentId();
    if (CurrentSegmentId.isEmpty())
    {
        return false;
    }

    return AudioCache.bHasAudio(SessionId, CurrentSegmentId, SynthesisIdentity);
}

std::optional<Domain::SegmentAudio> SegmentPlaylist::FindCurrentAudio(
    const SegmentAudioCache& AudioCache,
    const QString& SynthesisIdentity) const
{
    const QString CurrentSegmentId = GetCurrentSegmentId();
    if (CurrentSegmentId.isEmpty())
    {
        return std::nullopt;
    }

    return AudioCache.FindAudio(SessionId, CurrentSegmentId, SynthesisIdentity);
}

std::optional<int> SegmentPlaylist::FindIndex(const QString& SegmentId) const
{
    for (int SegmentIndex = 0; SegmentIndex < static_cast<int>(SegmentIds.size()); ++SegmentIndex)
    {
        if (SegmentIds[static_cast<std::size_t>(SegmentIndex)] == SegmentId)
        {
            return SegmentIndex;
        }
    }

    return std::nullopt;
}
}
