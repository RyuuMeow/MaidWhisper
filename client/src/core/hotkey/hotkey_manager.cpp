#include "core/hotkey/hotkey_manager.h"

#include <sstream>

namespace MaidWhisper::Core
{
namespace
{

std::wstring FormatWindowsError(DWORD ErrorCode)
{
    if (ErrorCode == ERROR_SUCCESS)
    {
        return L"";
    }

    LPWSTR Buffer = nullptr;
    const DWORD Size = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        ErrorCode,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&Buffer),
        0,
        nullptr);

    std::wstring Message = Size > 0 && Buffer != nullptr ? std::wstring(Buffer, Size) : L"Unknown Windows error";
    if (Buffer != nullptr)
    {
        LocalFree(Buffer);
    }

    return Message;
}

std::wstring GetVirtualKeyName(UINT VirtualKey)
{
    UINT ScanCode = MapVirtualKeyW(VirtualKey, MAPVK_VK_TO_VSC);
    LONG LParam   = static_cast<LONG>(ScanCode << 16);

    wchar_t Name[128] = {};
    if (GetKeyNameTextW(LParam, Name, static_cast<int>(_countof(Name))) > 0)
    {
        return Name;
    }

    std::wstringstream Fallback;
    Fallback << L"VK_" << VirtualKey;
    return Fallback.str();
}

} // namespace

HotkeyManager::~HotkeyManager()
{
    UnregisterHotkey();
}

bool HotkeyManager::bRegisterHotkey(int NewId, UINT NewModifiers, UINT NewVirtualKey)
{
    UnregisterHotkey();

    Id         = NewId;
    Modifiers  = NewModifiers;
    VirtualKey = NewVirtualKey;

    if (!RegisterHotKey(nullptr, Id, Modifiers, VirtualKey))
    {
        LastError  = GetLastError();
        Id         = 0;
        Modifiers  = 0;
        VirtualKey = 0;
        return false;
    }

    LastError = ERROR_SUCCESS;
    return true;
}

void HotkeyManager::UnregisterHotkey()
{
    if (Id != 0)
    {
        UnregisterHotKey(nullptr, Id);
        Id         = 0;
        Modifiers  = 0;
        VirtualKey = 0;
    }
}

int HotkeyManager::GetId() const noexcept
{
    return Id;
}

std::wstring HotkeyManager::Describe() const
{
    std::wstring Text;
    if ((Modifiers & MOD_CONTROL) != 0)
    {
        Text += L"Ctrl+";
    }
    if ((Modifiers & MOD_ALT) != 0)
    {
        Text += L"Alt+";
    }
    if ((Modifiers & MOD_SHIFT) != 0)
    {
        Text += L"Shift+";
    }
    if ((Modifiers & MOD_WIN) != 0)
    {
        Text += L"Win+";
    }

    Text += GetVirtualKeyName(VirtualKey);
    return Text;
}

std::wstring HotkeyManager::GetLastErrorMessage() const
{
    return FormatWindowsError(LastError);
}

} // namespace MaidWhisper::Core
