#include "services/reading/segment_duration_estimator.h"

#include <algorithm>
#include <cmath>

namespace MaidWhisper::Services
{
namespace
{
bool bIsPunctuation(const QChar Character)
{
    return Character.isPunct()
        || Character == QChar(0x3001)
        || Character == QChar(0x3002)
        || Character == QChar(0xFF0C)
        || Character == QChar(0xFF01)
        || Character == QChar(0xFF1F);
}

int CountVisibleCharacters(const QString& Text)
{
    int Count = 0;
    for (const QChar Character : Text)
    {
        if (!Character.isSpace() && !bIsPunctuation(Character))
        {
            ++Count;
        }
    }

    return Count;
}

int CountWords(const QString& Text)
{
    int  Count   = 0;
    bool bInWord = false;

    for (const QChar Character : Text)
    {
        const bool bIsWordCharacter = Character.isLetterOrNumber() || Character == QLatin1Char('\'');
        if (bIsWordCharacter && !bInWord)
        {
            ++Count;
        }

        bInWord = bIsWordCharacter;
    }

    return Count;
}

int CountPunctuation(const QString& Text)
{
    int Count = 0;
    for (const QChar Character : Text)
    {
        if (bIsPunctuation(Character))
        {
            ++Count;
        }
    }

    return Count;
}

const SegmentDurationThresholds& ResolveThresholds(const QString& LanguageCode)
{
    const QString NormalizedCode = LanguageCode.trimmed().toLower();
    if (NormalizedCode.startsWith(QStringLiteral("zh")))
    {
        return SegmentDurationProfiles::Chinese;
    }

    if (NormalizedCode.startsWith(QStringLiteral("ja")))
    {
        return SegmentDurationProfiles::Japanese;
    }

    if (NormalizedCode.startsWith(QStringLiteral("en")))
    {
        return SegmentDurationProfiles::English;
    }

    return SegmentDurationProfiles::Fallback;
}
}

qint64 SegmentDurationEstimator::EstimateDurationMs(
    const QString& Text,
    const QString& LanguageCode,
    double         SynthesisRate)
{
    const SegmentDurationThresholds& Thresholds = ResolveThresholds(LanguageCode);
    const QString NormalizedCode = LanguageCode.trimmed().toLower();
    const int UnitCount = NormalizedCode.startsWith(QStringLiteral("en"))
        ? CountWords(Text)
        : CountVisibleCharacters(Text);
    const int PunctuationCount = CountPunctuation(Text);
    const double SafeSynthesisRate = std::clamp(SynthesisRate, 0.25, 4.0);
    const double EstimatedDurationMs =
        (Thresholds.BaseDurationMs
            + static_cast<double>(UnitCount) * Thresholds.MillisecondsPerUnit
            + static_cast<double>(PunctuationCount) * Thresholds.PunctuationPauseMs)
        / SafeSynthesisRate;

    return std::clamp(
        static_cast<qint64>(std::lround(EstimatedDurationMs)),
        Thresholds.MinimumDurationMs,
        Thresholds.MaximumDurationMs);
}

qint64 SegmentDurationEstimator::ResolveDurationMs(
    const Domain::ReadingSegment& Segment,
    const Domain::TtsSynthesisOptions& Options)
{
    return Segment.DurationMs > 0
        ? Segment.DurationMs
        : EstimateDurationMs(Segment.Text, Options.LanguageCode, Options.SynthesisRate);
}
}
