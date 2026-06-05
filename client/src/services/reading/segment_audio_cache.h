#pragma once

#include "domain/reading/reading_session.h"

#include <QHash>
#include <QString>

#include <optional>

namespace MaidWhisper::Services
{
class SegmentAudioCache final
{
public:
    // === Cache ===
    void StoreAudio(const Domain::SegmentAudio& Audio);
    std::optional<Domain::SegmentAudio> FindAudio(
        const QString& SessionId,
        const QString& SegmentId,
        const QString& SynthesisIdentity) const;
    bool bHasAudio(const QString& SessionId, const QString& SegmentId, const QString& SynthesisIdentity) const;

    void ClearSession(const QString& SessionId);
    void ClearSegment(const QString& SessionId, const QString& SegmentId);
    void ClearAll();

private:
    // === Keys ===
    static QString BuildKey(const QString& SessionId, const QString& SegmentId, const QString& SynthesisIdentity);

    // === State ===
    QHash<QString, Domain::SegmentAudio> AudioByKey;
};
}
