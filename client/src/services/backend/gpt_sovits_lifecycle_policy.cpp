#include "services/backend/gpt_sovits_lifecycle_policy.h"

#include <algorithm>

namespace MaidWhisper::Services
{
int GptSovitsLifecyclePolicy::ClampIdleTimeoutMinutes(const int TimeoutMinutes)
{
    return std::clamp(TimeoutMinutes, MinimumIdleTimeoutMinutes, MaximumIdleTimeoutMinutes);
}

GptSovitsIdleReleaseSchedule GptSovitsLifecyclePolicy::BuildIdleReleaseSchedule(
    const bool bManagedRuntimeEnabled,
    const bool bReleaseWhenIdle,
    const bool bReadingActive,
    const bool bProcessRunning,
    const int TimeoutMinutes)
{
    GptSovitsIdleReleaseSchedule Schedule;
    Schedule.TimeoutMinutes = ClampIdleTimeoutMinutes(TimeoutMinutes);
    Schedule.DelayMs        = Schedule.TimeoutMinutes * MillisecondsPerMinute;
    Schedule.bShouldSchedule =
        bManagedRuntimeEnabled &&
        bReleaseWhenIdle &&
        !bReadingActive &&
        bProcessRunning;
    return Schedule;
}
}
