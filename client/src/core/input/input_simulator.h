#pragma once

namespace MaidWhisper::Core
{

class InputSimulator
{
public:
    // === Keyboard Input ===
    static bool bWaitUntilReleased(int VirtualKey, int TimeoutMilliseconds = 800);
    static bool bSendCtrlC();
};

} // namespace MaidWhisper::Core
