#pragma once

#include <windows.h>

#include <optional>
#include <string>

namespace MaidWhisper::Core
{

class ClipboardSnapshot
{
public:
    ClipboardSnapshot() = default;

    // === Clipboard State ===
    static std::optional<ClipboardSnapshot> CaptureUnicodeText();
    bool bRestoreUnicodeText() const;

private:
    // === Stored Data ===
    std::optional<std::wstring> Text;
};

class ClipboardReader
{
public:
    // === Clipboard Reads ===
    static std::optional<std::wstring> ReadUnicodeText();
    static DWORD GetSequenceNumber();
};

} // namespace MaidWhisper::Core
