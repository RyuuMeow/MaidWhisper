#include "app/pipeline/pipeline_runner.h"

namespace MaidWhisper::App
{
void PipelineRunner::AddStage(std::unique_ptr<PipelineStageInterface> Stage)
{
    if (Stage == nullptr)
    {
        return;
    }

    Stages.push_back(std::move(Stage));
}

void PipelineRunner::ClearStages()
{
    Stages.clear();
}

ReadingPipelineContext PipelineRunner::Run(ReadingPipelineContext Context) const
{
    for (const std::unique_ptr<PipelineStageInterface>& Stage : Stages)
    {
        if (Stage == nullptr)
        {
            continue;
        }

        if (!Stage->bExecute(Context))
        {
            Context.bSucceeded = false;
            Context.ErrorStage = Stage->GetStageName();
            if (Context.ErrorMessage.isEmpty())
            {
                Context.ErrorMessage = QStringLiteral("Reading pipeline stage failed.");
            }

            return Context;
        }
    }

    Context.bSucceeded = true;
    return Context;
}
}
