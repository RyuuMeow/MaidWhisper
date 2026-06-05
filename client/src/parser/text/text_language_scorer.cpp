#include "parser/text/text_language_scorer.h"

#include <QChar>

#include <algorithm>

namespace MaidWhisper::Parser
{
namespace
{
bool bIsLatinLetterOrDigit(const QChar Character)
{
    const ushort Code = Character.unicode();
    return (Code >= u'a' && Code <= u'z') ||
           (Code >= u'A' && Code <= u'Z') ||
           (Code >= u'0' && Code <= u'9');
}

bool bIsCjkIdeograph(const QChar Character)
{
    const ushort Code = Character.unicode();
    return (Code >= 0x3400 && Code <= 0x4DBF) ||
           (Code >= 0x4E00 && Code <= 0x9FFF) ||
           (Code >= 0xF900 && Code <= 0xFAFF);
}

bool bIsJapaneseKana(const QChar Character)
{
    const ushort Code = Character.unicode();
    return (Code >= 0x3040 && Code <= 0x309F) ||
           (Code >= 0x30A0 && Code <= 0x30FF) ||
           (Code >= 0x31F0 && Code <= 0x31FF) ||
           (Code >= 0xFF66 && Code <= 0xFF9F);
}

int GetSampleIndex(const int TextLength, const int SampleIndex, const int SampleCount)
{
    if (SampleCount <= 1)
    {
        return 0;
    }

    return static_cast<int>((static_cast<qint64>(TextLength - 1) * SampleIndex) / (SampleCount - 1));
}
}

TextLanguageDetectionResult TextLanguageScorer::ScoreText(const QString& Text, const int MaxSampleCharacters)
{
    TextLanguageDetectionResult Result;
    Result.Scores =
    {
        { QStringLiteral("zh"), 0.0 },
        { QStringLiteral("ja"), 0.0 },
        { QStringLiteral("en"), 0.0 }
    };

    const QString TrimmedText = Text.trimmed();
    if (TrimmedText.isEmpty())
    {
        Result.PrimaryLanguageCode = QStringLiteral("zh");
        return Result;
    }

    const int TextLength = TrimmedText.length();
    const int SampleCount = std::clamp(MaxSampleCharacters, 1, TextLength);
    Result.SampledCharacterCount = SampleCount;

    double ChineseScore = 0.0;
    double JapaneseScore = 0.0;
    double EnglishScore = 0.0;

    for (int SampleIndex = 0; SampleIndex < SampleCount; ++SampleIndex)
    {
        const QChar Character = TrimmedText.at(GetSampleIndex(TextLength, SampleIndex, SampleCount));
        if (bIsJapaneseKana(Character))
        {
            JapaneseScore += 3.0;
            continue;
        }

        if (bIsCjkIdeograph(Character))
        {
            ChineseScore += 1.0;
            JapaneseScore += 0.35;
            continue;
        }

        if (bIsLatinLetterOrDigit(Character))
        {
            EnglishScore += 1.2;
        }
    }

    Result.Scores[0].Score = ChineseScore;
    Result.Scores[1].Score = JapaneseScore;
    Result.Scores[2].Score = EnglishScore;

    const TextLanguageScore* BestScore = &Result.Scores.front();
    for (const TextLanguageScore& Score : Result.Scores)
    {
        if (Score.Score > BestScore->Score)
        {
            BestScore = &Score;
        }
    }

    Result.PrimaryLanguageCode = BestScore->Score > 0.0 ? BestScore->LanguageCode : QStringLiteral("zh");
    return Result;
}
}
