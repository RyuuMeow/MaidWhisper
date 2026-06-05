#pragma once

#include <QString>

namespace MaidWhisper::App
{
class ReadingTextPreprocessPolicy final
{
public:
    static bool bRequiresTranslationPreprocess(
        bool           bTranslationEnabled,
        const QString& InputLanguageCode,
        const QString& TargetLanguageCode);
    static bool bRequiresLlmPreprocess(
        bool           bPersonaEnabled,
        bool           bTranslationEnabled,
        const QString& InputLanguageCode,
        const QString& TargetLanguageCode);
};
}
