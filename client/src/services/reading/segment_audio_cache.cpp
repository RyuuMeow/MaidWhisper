#include "services/reading/segment_audio_cache.h"

namespace MaidWhisper::Services
{
void SegmentAudioCache::StoreAudio(const Domain::SegmentAudio& Audio)
{
    AudioByKey.insert(BuildKey(Audio.SessionId, Audio.SegmentId, Audio.SynthesisIdentity), Audio);
}

std::optional<Domain::SegmentAudio> SegmentAudioCache::FindAudio(
    const QString& SessionId,
    const QString& SegmentId,
    const QString& SynthesisIdentity) const
{
    const QString Key = BuildKey(SessionId, SegmentId, SynthesisIdentity);
    if (!AudioByKey.contains(Key))
    {
        return std::nullopt;
    }

    return AudioByKey.value(Key);
}

bool SegmentAudioCache::bHasAudio(
    const QString& SessionId,
    const QString& SegmentId,
    const QString& SynthesisIdentity) const
{
    return AudioByKey.contains(BuildKey(SessionId, SegmentId, SynthesisIdentity));
}

void SegmentAudioCache::ClearSession(const QString& SessionId)
{
    const QString Prefix = SessionId + QStringLiteral(":");

    for (auto Iterator = AudioByKey.begin(); Iterator != AudioByKey.end();)
    {
        if (Iterator.key().startsWith(Prefix))
        {
            Iterator = AudioByKey.erase(Iterator);
            continue;
        }

        ++Iterator;
    }
}

void SegmentAudioCache::ClearSegment(const QString& SessionId, const QString& SegmentId)
{
    const QString Prefix = SessionId + QStringLiteral(":") + SegmentId + QStringLiteral(":");

    for (auto Iterator = AudioByKey.begin(); Iterator != AudioByKey.end();)
    {
        if (Iterator.key().startsWith(Prefix))
        {
            Iterator = AudioByKey.erase(Iterator);
            continue;
        }

        ++Iterator;
    }
}

void SegmentAudioCache::ClearAll()
{
    AudioByKey.clear();
}

QString SegmentAudioCache::BuildKey(const QString& SessionId, const QString& SegmentId, const QString& SynthesisIdentity)
{
    return SessionId + QStringLiteral(":") + SegmentId + QStringLiteral(":") + SynthesisIdentity;
}
}
