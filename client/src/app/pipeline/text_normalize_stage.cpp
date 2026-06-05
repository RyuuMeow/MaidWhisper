#include "app/pipeline/text_normalize_stage.h"

namespace MaidWhisper::App
{
QString TextNormalizeStage::GetStageName() const
{
    return QStringLiteral("TextNormalizeStage");
}

bool TextNormalizeStage::bExecute(ReadingPipelineContext& Context)
{
    Context.NormalizedText = Context.SourceText;
    Context.NormalizedText.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    Context.NormalizedText.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return true;
}
}
