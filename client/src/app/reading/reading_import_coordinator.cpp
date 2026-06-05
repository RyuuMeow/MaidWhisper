#include "app/reading/reading_import_coordinator.h"

#include "app/reading/reading_flow_coordinator.h"
#include "core/clipboard/clipboard_reader.h"
#include "services/status/app_status_center.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QTimer>

#include <chrono>
#include <optional>
#include <string>

namespace MaidWhisper::App
{
using Core::ClipboardReader;
using Core::SelectedTextCapture;
using Domain::AppStatusItem;
using Domain::AppStatusLevel;
using Domain::AppStatusScope;

ReadingImportCoordinator::ReadingImportCoordinator(
    Services::AppStatusCenter& InStatusCenter,
    ReadingFlowCoordinator&   InReadingFlow)
    : StatusCenter(InStatusCenter)
    , ReadingFlow(InReadingFlow)
{
}

bool ReadingImportCoordinator::bTryBeginSelectedTextCapture()
{
    if (!bSelectedTextCaptureInProgress)
    {
        bSelectedTextCaptureInProgress = true;
        return true;
    }

    UpsertTransientStatus(
        QStringLiteral("capture.selected_text"),
        AppStatusScope::Capture,
        AppStatusLevel::Warning,
        QStringLiteral("Capture already in progress."));
    StatusCenter.AppendLog(
        AppStatusScope::Capture,
        AppStatusLevel::Warning,
        QStringLiteral("Global hotkey ignored because selected-text capture is already in progress."),
        QStringLiteral("hotkey"));
    return false;
}

void ReadingImportCoordinator::EndSelectedTextCapture()
{
    bSelectedTextCaptureInProgress = false;
}

QString ReadingImportCoordinator::CaptureSelectedText()
{
    StatusCenter.AppendDebugLog(
        AppStatusLevel::Loading,
        QStringLiteral("CaptureSelectedTextForReading started: timeout=1200 ms"),
        QStringLiteral("capture"));
    StatusCenter.UpsertStatus(BuildStatusItem(
        QStringLiteral("capture.selected_text"),
        AppStatusScope::Capture,
        AppStatusLevel::Loading,
        QStringLiteral("Capturing selected text...")));

    const SelectedTextCapture Capture;
    const SelectedTextCapture::CaptureResult Result = Capture.CaptureWithDetails(std::chrono::milliseconds(1200));
    StatusCenter.AppendDebugLog(
        AppStatusLevel::Loading,
        QStringLiteral("CaptureSelectedTextForReading completed: hasText=%1 reason=%2 sent=%3 changed=%4 restored=%5 sequence=%6->%7")
            .arg(Result.Text.has_value() ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(CaptureFailureReasonToText(Result.Reason))
            .arg(Result.bSentCopyInput ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(Result.bClipboardChanged ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(Result.bClipboardRestored ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(Result.InitialSequence)
            .arg(Result.FinalSequence),
        QStringLiteral("capture"));
    if (!Result.Text.has_value())
    {
        const QString Reason = CaptureFailureReasonToText(Result.Reason);
        UpsertTransientStatus(
            QStringLiteral("capture.selected_text"),
            AppStatusScope::Capture,
            AppStatusLevel::Warning,
            QStringLiteral("No selected text captured: %1.").arg(Reason));
        StatusCenter.AppendLog(
            AppStatusScope::Capture,
            AppStatusLevel::Warning,
            QStringLiteral(
                "Hotkey capture failed: %1. sent=%2 changed=%3 restored=%4 sequence=%5->%6")
                .arg(Reason)
                .arg(Result.bSentCopyInput ? QStringLiteral("true") : QStringLiteral("false"))
                .arg(Result.bClipboardChanged ? QStringLiteral("true") : QStringLiteral("false"))
                .arg(Result.bClipboardRestored ? QStringLiteral("true") : QStringLiteral("false"))
                .arg(Result.InitialSequence)
                .arg(Result.FinalSequence),
            QStringLiteral("capture"));
        return {};
    }

    const QString Text = QString::fromStdWString(Result.Text.value()).trimmed();
    if (Text.isEmpty())
    {
        UpsertTransientStatus(
            QStringLiteral("capture.selected_text"),
            AppStatusScope::Capture,
            AppStatusLevel::Warning,
            QStringLiteral("Selected text is empty."));
        return {};
    }

    UpsertTransientStatus(
        QStringLiteral("capture.selected_text"),
        AppStatusScope::Capture,
        AppStatusLevel::Ready,
        QStringLiteral("Selected text captured: %1 characters.").arg(Text.length()),
        1400);
    StatusCenter.AppendLog(
        AppStatusScope::Capture,
        AppStatusLevel::Ready,
        QStringLiteral("Captured selected text: %1 characters. sequence=%2->%3 restored=%4")
            .arg(Text.length())
            .arg(Result.InitialSequence)
            .arg(Result.FinalSequence)
            .arg(Result.bClipboardRestored ? QStringLiteral("true") : QStringLiteral("false")),
        QStringLiteral("capture"));
    return Text;
}

QString ReadingImportCoordinator::ReadClipboardText()
{
    StatusCenter.UpsertStatus(BuildStatusItem(
        QStringLiteral("capture.clipboard"),
        AppStatusScope::Capture,
        AppStatusLevel::Loading,
        QStringLiteral("Reading clipboard text...")));

    const std::optional<std::wstring> ClipboardText = ClipboardReader::ReadUnicodeText();
    if (!ClipboardText.has_value())
    {
        StatusCenter.UpsertStatus(BuildStatusItem(
            QStringLiteral("capture.clipboard"),
            AppStatusScope::Capture,
            AppStatusLevel::Warning,
            QStringLiteral("Clipboard does not contain text.")));
        StatusCenter.AppendLog(
            AppStatusScope::Capture,
            AppStatusLevel::Warning,
            QStringLiteral("Clipboard import failed: CF_UNICODETEXT unavailable."),
            QStringLiteral("clipboard"));
        return {};
    }

    const QString Text = QString::fromStdWString(ClipboardText.value()).trimmed();
    if (Text.isEmpty())
    {
        StatusCenter.UpsertStatus(BuildStatusItem(
            QStringLiteral("capture.clipboard"),
            AppStatusScope::Capture,
            AppStatusLevel::Warning,
            QStringLiteral("Clipboard text is empty.")));
        return {};
    }

    StatusCenter.ClearStatus(QStringLiteral("capture.clipboard"));
    StatusCenter.AppendLog(
        AppStatusScope::Capture,
        AppStatusLevel::Ready,
        QStringLiteral("Imported clipboard text: %1 characters.").arg(Text.length()),
        QStringLiteral("clipboard"));
    return Text;
}

bool ReadingImportCoordinator::bShouldStageHotkeyInput(
    bool bControlPanelWasVisible,
    bool bAutoStartReadingAfterHotkeyCapture)
{
    return !bControlPanelWasVisible && !bAutoStartReadingAfterHotkeyCapture;
}

void ReadingImportCoordinator::StageCapturedInput(const QString& Text)
{
    ReadingFlow.StageCapturedInput(Text);
    StatusCenter.UpsertStatus(BuildStatusItem(
        QStringLiteral("capture.pending"),
        AppStatusScope::Capture,
        AppStatusLevel::Warning,
        QCoreApplication::translate("Main", "Text captured. Press Play to start reading.")));
    StatusCenter.AppendLog(
        AppStatusScope::Capture,
        AppStatusLevel::Ready,
        QStringLiteral("Captured selected text for deferred reading start."),
        QStringLiteral("hotkey"));
}

bool ReadingImportCoordinator::TryConsumePendingCapturedInput(QString& Text)
{
    if (!ReadingFlow.bHasPendingCapturedInput())
    {
        return false;
    }

    Text = ReadingFlow.GetPendingCapturedInput();
    ReadingFlow.ClearPendingCapturedInput();
    return !Text.trimmed().isEmpty();
}

QString ReadingImportCoordinator::CaptureFailureReasonToText(SelectedTextCapture::FailureReason Reason)
{
    switch (Reason)
    {
    case SelectedTextCapture::FailureReason::None:
        return QStringLiteral("None");
    case SelectedTextCapture::FailureReason::SendInputFailed:
        return QStringLiteral("SendInput failed");
    case SelectedTextCapture::FailureReason::ClipboardUnchanged:
        return QStringLiteral("Clipboard did not change");
    case SelectedTextCapture::FailureReason::ClipboardReadFailed:
        return QStringLiteral("Clipboard changed, but CF_UNICODETEXT was unavailable");
    case SelectedTextCapture::FailureReason::CapturedTextEmpty:
        return QStringLiteral("Captured text was empty");
    }

    return QStringLiteral("Unknown capture failure");
}

AppStatusItem ReadingImportCoordinator::BuildStatusItem(
    const QString&  StatusId,
    AppStatusScope  Scope,
    AppStatusLevel  Level,
    const QString&  Message)
{
    AppStatusItem Item;
    Item.StatusId    = StatusId;
    Item.Scope       = Scope;
    Item.Level       = Level;
    Item.Message     = Message;
    Item.bPrimary    = true;
    Item.bPersistent = false;
    return Item;
}

void ReadingImportCoordinator::UpsertTransientStatus(
    const QString&  StatusId,
    AppStatusScope  Scope,
    AppStatusLevel  Level,
    const QString&  Message,
    int             DurationMs)
{
    AppStatusItem Item = BuildStatusItem(StatusId, Scope, Level, Message);
    Item.ExpiresAt = QDateTime::currentDateTimeUtc().addMSecs(DurationMs);
    StatusCenter.UpsertStatus(Item);
    Services::AppStatusCenter* StatusCenterPtr = &StatusCenter;
    QTimer::singleShot(DurationMs, &StatusCenter, [StatusCenterPtr, StatusId]()
    {
        StatusCenterPtr->ClearStatus(StatusId);
    });
}
}
