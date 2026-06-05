#pragma once

namespace MaidWhisper::Services
{
struct GptSovitsIdleReleaseSchedule
{
    bool bShouldSchedule = false;
    int  TimeoutMinutes  = 0;
    int  DelayMs         = 0;
};

class GptSovitsLifecyclePolicy final
{
public:
    static constexpr int MinimumIdleTimeoutMinutes = 1;
    static constexpr int MaximumIdleTimeoutMinutes = 1440;
    static constexpr int MillisecondsPerMinute     = 60 * 1000;

    static constexpr int StopTimeoutMs             = 1500;
    static constexpr int GracefulShutdownTimeoutMs = 1200;
    static constexpr int ProcessTreeKillTimeoutMs  = 1500;

    static int ClampIdleTimeoutMinutes(int TimeoutMinutes);
    static GptSovitsIdleReleaseSchedule BuildIdleReleaseSchedule(
        bool bManagedRuntimeEnabled,
        bool bReleaseWhenIdle,
        bool bReadingActive,
        bool bProcessRunning,
        int TimeoutMinutes);

    static constexpr int GetMaximumSynchronousShutdownWaitMs()
    {
        return (GracefulShutdownTimeoutMs * 2) + ProcessTreeKillTimeoutMs + (StopTimeoutMs * 2);
    }
};
}
