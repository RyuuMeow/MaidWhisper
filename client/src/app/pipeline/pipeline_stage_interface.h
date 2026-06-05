#pragma once

#include "app/pipeline/reading_pipeline_context.h"

#include <QString>

namespace MaidWhisper::App
{
class PipelineStageInterface
{
public:
    // === Lifecycle ===
    virtual ~PipelineStageInterface() = default;

    // === Stage Execution ===
    virtual QString GetStageName() const = 0;
    virtual bool bExecute(ReadingPipelineContext& Context) = 0;
};
}
