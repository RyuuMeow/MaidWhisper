#include "app/reading/reading_text_preprocess_policy.h"

namespace MaidWhisper::App
{
bool ReadingTextPreprocessPolicy::bRequiresTranslationPreprocess(
    const bool     bTranslationEnabled,
    const QString& InputLanguageCode,
    const QString& TargetLanguageCode)
{
    if (!bTranslationEnabled)
    {
        return false;
    }

    const QString NormalizedInputLanguageCode  = InputLanguageCode.trimmed();
    const QString NormalizedTargetLanguageCode = TargetLanguageCode.trimmed();
    return NormalizedInputLanguageCode.isEmpty()
        || NormalizedTargetLanguageCode.isEmpty()
        || NormalizedInputLanguageCode != NormalizedTargetLanguageCode;
}

bool ReadingTextPreprocessPolicy::bRequiresLlmPreprocess(
    const bool     bPersonaEnabled,
    const bool     bTranslationEnabled,
    const QString& InputLanguageCode,
    const QString& TargetLanguageCode)
{
    return bPersonaEnabled
        || bRequiresTranslationPreprocess(
            bTranslationEnabled,
            InputLanguageCode,
            TargetLanguageCode);
}
}
