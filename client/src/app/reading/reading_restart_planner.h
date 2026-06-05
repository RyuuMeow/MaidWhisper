#pragma once

#include "domain/reading/reading_restart.h"

namespace MaidWhisper::App
{
class ReadingRestartPlanner final
{
public:
    static Domain::ReadingRestartDecision Plan(
        Domain::ReadingSelectionChange Change,
        bool bPersonaEnabled,
        bool bTranslationEnabled,
        bool bTranslationPreprocessRequired);
};
}
