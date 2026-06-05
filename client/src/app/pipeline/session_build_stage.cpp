#include "app/pipeline/session_build_stage.h"

#include "app/reading/reading_session_factory.h"

namespace MaidWhisper::App
{
QString SessionBuildStage::GetStageName() const
{
    return QStringLiteral("SessionBuildStage");
}

bool SessionBuildStage::bExecute(ReadingPipelineContext& Context)
{
    Context.Session = ReadingSessionFactory::CreateFromSegments(Context.NormalizedText, Context.SegmentTexts);
    return true;
}
}
