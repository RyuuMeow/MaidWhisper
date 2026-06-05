#include "core/input/selected_text_capture.h"

#include "core/clipboard/clipboard_reader.h"
#include "core/input/input_simulator.h"

#include <windows.h>

#include <thread>

namespace MaidWhisper::Core
{

SelectedTextCapture::SelectedTextCapture(bool bShouldRestoreClipboard)
    : bRestoreClipboard(bShouldRestoreClipboard)
{
}

std::optional<std::wstring> SelectedTextCapture::Capture(std::chrono::milliseconds Timeout) const
{
    return CaptureWithDetails(Timeout).Text;
}

SelectedTextCapture::CaptureResult SelectedTextCapture::CaptureWithDetails(std::chrono::milliseconds Timeout) const
{
    CaptureResult Result;
    std::optional<ClipboardSnapshot> Snapshot;
    if (bRestoreClipboard)
    {
        Snapshot = ClipboardSnapshot::CaptureUnicodeText();
    }

    const DWORD InitialSequence = ClipboardReader::GetSequenceNumber();
    Result.InitialSequence     = InitialSequence;
    Result.FinalSequence       = InitialSequence;

    if (!InputSimulator::bSendCtrlC())
    {
        Result.Reason = FailureReason::SendInputFailed;
        return Result;
    }
    Result.bSentCopyInput = true;

    const std::chrono::steady_clock::time_point Deadline = std::chrono::steady_clock::now() + Timeout;

    do
    {
        const DWORD CurrentSequence = ClipboardReader::GetSequenceNumber();
        Result.FinalSequence = CurrentSequence;

        if (CurrentSequence != InitialSequence)
        {
            Result.bClipboardChanged = true;
            Result.Text              = ClipboardReader::ReadUnicodeText();
            if (Result.Text.has_value())
            {
                break;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    while (std::chrono::steady_clock::now() < Deadline);

    if (Snapshot.has_value())
    {
        Result.bClipboardRestored = Snapshot->bRestoreUnicodeText();
    }

    if (!Result.bClipboardChanged)
    {
        Result.Reason = FailureReason::ClipboardUnchanged;
        return Result;
    }

    if (!Result.Text.has_value())
    {
        Result.Reason = FailureReason::ClipboardReadFailed;
        return Result;
    }

    if (Result.Text->empty())
    {
        Result.Reason = FailureReason::CapturedTextEmpty;
        return Result;
    }

    Result.Reason = FailureReason::None;
    return Result;
}

} // namespace MaidWhisper::Core
