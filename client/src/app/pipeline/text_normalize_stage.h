#pragma once

#include "app/pipeline/pipeline_stage_interface.h"

namespace MaidWhisper::App
{
class TextNormalizeStage final : public PipelineStageInterface
{
public:
    // === PipelineStageInterface ===
    QString GetStageName() const override;
    bool bExecute(ReadingPipelineContext& Context) override;
};
}
