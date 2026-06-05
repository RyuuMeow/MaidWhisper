#include "app/pipeline/text_segment_stage.h"

#include "parser/text/text_segmenter.h"

namespace MaidWhisper::App
{
QString TextSegmentStage::GetStageName() const
{
    return QStringLiteral("TextSegmentStage");
}

bool TextSegmentStage::bExecute(ReadingPipelineContext& Context)
{
    Context.SegmentTexts = Parser::TextSegmenter::Split(Context.NormalizedText, Context.Level);
    return true;
}
}
