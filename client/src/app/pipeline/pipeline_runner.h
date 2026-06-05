#pragma once

#include "app/pipeline/pipeline_stage_interface.h"

#include <memory>
#include <vector>

namespace MaidWhisper::App
{
class PipelineRunner final
{
public:
    // === Stage Management ===
    void AddStage(std::unique_ptr<PipelineStageInterface> Stage);
    void ClearStages();

    // === Execution ===
    ReadingPipelineContext Run(ReadingPipelineContext Context) const;

private:
    // === Stages ===
    std::vector<std::unique_ptr<PipelineStageInterface>> Stages;
};
}
