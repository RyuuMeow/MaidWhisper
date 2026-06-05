#pragma once

#include "domain/reading/reading_session.h"
#include "services/reading/segment_audio_cache.h"

#include <QString>

#include <optional>
#include <vector>

namespace MaidWhisper::Services
{
class SegmentPlaylist final
{
public:
    // === Session ===
    void LoadSession(const Domain::ReadingSession& Session);
    void Clear();

    // === Navigation ===
    bool SetCurrentSegmentId(const QString& SegmentId);
    QString GetCurrentSegmentId() const;
    std::optional<QString> GetNextSegmentId() const;
    std::optional<QString> GetPreviousSegmentId() const;

    // === Readiness ===
    bool bIsCurrentSegmentReady(const SegmentAudioCache& AudioCache, const QString& SynthesisIdentity) const;
    std::optional<Domain::SegmentAudio> FindCurrentAudio(
        const SegmentAudioCache& AudioCache,
        const QString& SynthesisIdentity) const;

private:
    // === Helpers ===
    std::optional<int> FindIndex(const QString& SegmentId) const;

    // === State ===
    QString              SessionId;
    std::vector<QString> SegmentIds;
    int                  CurrentIndex = -1;
};
}
