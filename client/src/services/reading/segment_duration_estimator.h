#pragma once

#include "domain/reading/reading_session.h"
#include "domain/tts/tts_request.h"

#include <QString>

namespace MaidWhisper::Services
{
struct SegmentDurationThresholds
{
    double BaseDurationMs;
    double MillisecondsPerUnit;
    double PunctuationPauseMs;
    qint64 MinimumDurationMs;
    qint64 MaximumDurationMs;
};

namespace SegmentDurationProfiles
{
inline constexpr SegmentDurationThresholds Chinese{ 260.0, 190.0, 130.0, 600, 18000 };
inline constexpr SegmentDurationThresholds Japanese{ 300.0, 175.0, 140.0, 650, 18000 };
inline constexpr SegmentDurationThresholds English{ 320.0, 330.0, 120.0, 650, 18000 };
inline constexpr SegmentDurationThresholds Fallback{ 280.0, 120.0, 120.0, 600, 18000 };
}

class SegmentDurationEstimator final
{
public:
    static qint64 EstimateDurationMs(
        const QString& Text,
        const QString& LanguageCode,
        double         SynthesisRate);
    static qint64 ResolveDurationMs(
        const Domain::ReadingSegment& Segment,
        const Domain::TtsSynthesisOptions& Options);
};
}
