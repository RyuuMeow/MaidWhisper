#include "core/input/input_simulator.h"

#include <windows.h>

#include <array>
#include <chrono>
#include <thread>

namespace MaidWhisper::Core
{
namespace
{

INPUT MakeKeyboardInput(WORD VirtualKey, DWORD Flags)
{
    INPUT Input      = {};
    Input.type       = INPUT_KEYBOARD;
    Input.ki.wVk     = VirtualKey;
    Input.ki.dwFlags = Flags;
    return Input;
}

} // namespace

bool InputSimulator::bWaitUntilReleased(int VirtualKey, int TimeoutMilliseconds)
{
    const std::chrono::steady_clock::time_point Deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(TimeoutMilliseconds);

    do
    {
        if ((GetAsyncKeyState(VirtualKey) & 0x8000) == 0)
        {
            return true;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    while (std::chrono::steady_clock::now() < Deadline);

    return false;
}

bool InputSimulator::bSendCtrlC()
{
    std::array<INPUT, 4> Inputs = {
        MakeKeyboardInput(VK_CONTROL, 0),
        MakeKeyboardInput(0x43, 0),
        MakeKeyboardInput(0x43, KEYEVENTF_KEYUP),
        MakeKeyboardInput(VK_CONTROL, KEYEVENTF_KEYUP),
    };

    const UINT Sent = SendInput(static_cast<UINT>(Inputs.size()), Inputs.data(), sizeof(INPUT));
    return Sent == Inputs.size();
}

} // namespace MaidWhisper::Core
