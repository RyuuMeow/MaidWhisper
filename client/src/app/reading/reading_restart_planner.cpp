#include "app/reading/reading_restart_planner.h"

namespace MaidWhisper::App
{
Domain::ReadingRestartDecision ReadingRestartPlanner::Plan(
    Domain::ReadingSelectionChange Change,
    bool bPersonaEnabled,
    bool bTranslationEnabled,
    bool bTranslationPreprocessRequired)
{
    switch (Change)
    {
    case Domain::ReadingSelectionChange::Character:
        if (bPersonaEnabled || bTranslationPreprocessRequired)
        {
            return { Domain::ReadingRestartLevel::Ai, Domain::ReadingRestartPosition::FromBeginning };
        }

        return { Domain::ReadingRestartLevel::Synthesis, Domain::ReadingRestartPosition::PreserveCurrentSegment };

    case Domain::ReadingSelectionChange::Language:
        if (bPersonaEnabled || bTranslationEnabled || bTranslationPreprocessRequired)
        {
            return { Domain::ReadingRestartLevel::Ai, Domain::ReadingRestartPosition::FromBeginning };
        }

        return { Domain::ReadingRestartLevel::Synthesis, Domain::ReadingRestartPosition::FromBeginning };

    case Domain::ReadingSelectionChange::Tone:
    case Domain::ReadingSelectionChange::SynthesisConfig:
        return { Domain::ReadingRestartLevel::Synthesis, Domain::ReadingRestartPosition::PreserveCurrentSegment };

    case Domain::ReadingSelectionChange::SplitMode:
        return { Domain::ReadingRestartLevel::Segment, Domain::ReadingRestartPosition::FromBeginning };
    }

    return { Domain::ReadingRestartLevel::Synthesis, Domain::ReadingRestartPosition::PreserveCurrentSegment };
}
}
