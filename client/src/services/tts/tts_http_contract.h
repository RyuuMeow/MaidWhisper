#pragma once

#include "domain/reading/reading_session.h"
#include "domain/tts/tts_request.h"

#include <QByteArray>
#include <QJsonObject>

namespace MaidWhisper::Services
{
class TtsHttpContract final
{
public:
    // === Request Serialization ===
    static QJsonObject BuildSegmentRequestObject(const Domain::TtsSegmentRequest& Request);
    static QByteArray BuildSegmentRequestJson(const Domain::TtsSegmentRequest& Request, bool bIndented = false);
    static QJsonObject BuildModelValidationRequestObject(
        const Domain::TtsSynthesisOptions& Options,
        const QString& RequestId);
    static QByteArray BuildModelValidationRequestJson(
        const Domain::TtsSynthesisOptions& Options,
        const QString& RequestId,
        bool bIndented = false);

    // === Response Parsing ===
    static bool bTryParseSegmentAudio(const QByteArray& JsonBytes, Domain::SegmentAudio* OutAudio, QString* OutErrorMessage = nullptr);
    static QJsonObject BuildSegmentObject(const Domain::ReadingSegment& Segment);
    static QJsonObject BuildSynthesisOptionsObject(const Domain::TtsSynthesisOptions& Options);
};
}
