#include "core/clipboard/clipboard_reader.h"

#include <cstring>

namespace MaidWhisper::Core
{
namespace
{

class ScopedClipboard
{
public:
    ScopedClipboard()
        : bOpened(OpenClipboard(nullptr) != FALSE)
    {
    }

    ~ScopedClipboard()
    {
        if (bOpened)
        {
            CloseClipboard();
        }
    }

    [[nodiscard]] bool bIsOpened() const noexcept
    {
        return bOpened;
    }

private:
    bool bOpened = false;
};

HGLOBAL MakeUnicodeTextMemory(const std::wstring& Text)
{
    const SIZE_T ByteSize = (Text.size() + 1) * sizeof(wchar_t);
    HGLOBAL Memory = GlobalAlloc(GMEM_MOVEABLE, ByteSize);
    if (Memory == nullptr)
    {
        return nullptr;
    }

    void* Target = GlobalLock(Memory);
    if (Target == nullptr)
    {
        GlobalFree(Memory);
        return nullptr;
    }

    std::memcpy(Target, Text.c_str(), ByteSize);
    GlobalUnlock(Memory);
    return Memory;
}

std::optional<std::wstring> ReadUnicodeTextFromOpenedClipboard()
{
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT))
    {
        return std::nullopt;
    }

    HANDLE Handle = GetClipboardData(CF_UNICODETEXT);
    if (Handle == nullptr)
    {
        return std::nullopt;
    }

    const wchar_t* Text = static_cast<const wchar_t*>(GlobalLock(Handle));
    if (Text == nullptr)
    {
        return std::nullopt;
    }

    std::wstring Result(Text);
    GlobalUnlock(Handle);
    return Result;
}

} // namespace

std::optional<ClipboardSnapshot> ClipboardSnapshot::CaptureUnicodeText()
{
    ScopedClipboard Clipboard;
    if (!Clipboard.bIsOpened())
    {
        return std::nullopt;
    }

    ClipboardSnapshot Snapshot;
    Snapshot.Text = ReadUnicodeTextFromOpenedClipboard();
    return Snapshot;
}

bool ClipboardSnapshot::bRestoreUnicodeText() const
{
    if (!Text.has_value())
    {
        return false;
    }

    ScopedClipboard Clipboard;
    if (!Clipboard.bIsOpened() || !EmptyClipboard())
    {
        return false;
    }

    HGLOBAL Memory = MakeUnicodeTextMemory(*Text);
    if (Memory == nullptr)
    {
        return false;
    }

    if (SetClipboardData(CF_UNICODETEXT, Memory) == nullptr)
    {
        GlobalFree(Memory);
        return false;
    }

    return true;
}

std::optional<std::wstring> ClipboardReader::ReadUnicodeText()
{
    ScopedClipboard Clipboard;
    if (!Clipboard.bIsOpened())
    {
        return std::nullopt;
    }

    return ReadUnicodeTextFromOpenedClipboard();
}

DWORD ClipboardReader::GetSequenceNumber()
{
    return GetClipboardSequenceNumber();
}

} // namespace MaidWhisper::Core
