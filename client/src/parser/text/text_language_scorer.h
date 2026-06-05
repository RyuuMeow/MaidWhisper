#pragma once

#include <QString>

#include <vector>

namespace MaidWhisper::Parser
{
struct TextLanguageScore
{
    QString LanguageCode;
    double  Score = 0.0;
};

struct TextLanguageDetectionResult
{
    QString                        PrimaryLanguageCode;
    std::vector<TextLanguageScore> Scores;
    int                            SampledCharacterCount = 0;
};

class TextLanguageScorer final
{
public:
    static TextLanguageDetectionResult ScoreText(const QString& Text, int MaxSampleCharacters = 512);
};
}
