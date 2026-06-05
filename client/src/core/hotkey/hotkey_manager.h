#pragma once

#include <windows.h>

#include <string>

namespace MaidWhisper::Core
{

class HotkeyManager
{
public:
    HotkeyManager() = default;
    ~HotkeyManager();

    HotkeyManager(const HotkeyManager&) = delete;
    HotkeyManager& operator=(const HotkeyManager&) = delete;

    // === Hotkey Lifecycle ===
    bool bRegisterHotkey(int NewId, UINT NewModifiers, UINT NewVirtualKey);
    void UnregisterHotkey();

    // === Getters ===
    [[nodiscard]] int GetId() const noexcept;
    [[nodiscard]] std::wstring Describe() const;
    [[nodiscard]] std::wstring GetLastErrorMessage() const;

private:
    // === Hotkey State ===
    int   Id         = 0;
    UINT  Modifiers  = 0;
    UINT  VirtualKey = 0;
    DWORD LastError  = ERROR_SUCCESS;
};

} // namespace MaidWhisper::Core
