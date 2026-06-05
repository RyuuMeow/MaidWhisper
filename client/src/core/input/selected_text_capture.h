#pragma once

#include <chrono>
#include <optional>
#include <string>

namespace MaidWhisper::Core
{

class SelectedTextCapture
{
public:
    enum class FailureReason
    {
        None,
        SendInputFailed,
        ClipboardUnchanged,
        ClipboardReadFailed,
        CapturedTextEmpty,
    };

    struct CaptureResult
    {
        std::optional<std::wstring> Text;
        FailureReason Reason = FailureReason::None;
        unsigned long InitialSequence = 0;
        unsigned long FinalSequence = 0;
        bool bSentCopyInput = false;
        bool bClipboardChanged = false;
        bool bClipboardRestored = false;
    };

    explicit SelectedTextCapture(bool bShouldRestoreClipboard = true);

    // === Capture ===
    std::optional<std::wstring> Capture(std::chrono::milliseconds Timeout = std::chrono::milliseconds(500)) const;
    CaptureResult CaptureWithDetails(std::chrono::milliseconds Timeout = std::chrono::milliseconds(500)) const;

private:
    // === Capture Settings ===
    bool bRestoreClipboard = true;
};

} // namespace MaidWhisper::Core
