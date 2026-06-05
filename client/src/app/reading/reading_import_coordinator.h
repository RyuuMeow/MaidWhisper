#pragma once

#include "core/input/selected_text_capture.h"
#include "domain/status/app_status.h"

#include <QString>

namespace MaidWhisper::Services
{
class AppStatusCenter;
}

namespace MaidWhisper::App
{
class ReadingFlowCoordinator;

class ReadingImportCoordinator final
{
public:
    ReadingImportCoordinator(
        Services::AppStatusCenter& StatusCenter,
        ReadingFlowCoordinator&   ReadingFlow);

    // === Selected Text Capture ===
    bool bTryBeginSelectedTextCapture();
    void EndSelectedTextCapture();
    QString CaptureSelectedText();

    // === Clipboard Import ===
    QString ReadClipboardText();

    // === Deferred Reading Start ===
    static bool bShouldStageHotkeyInput(
        bool bControlPanelWasVisible,
        bool bAutoStartReadingAfterHotkeyCapture);
    void StageCapturedInput(const QString& Text);
    bool TryConsumePendingCapturedInput(QString& Text);

private:
    static QString CaptureFailureReasonToText(Core::SelectedTextCapture::FailureReason Reason);
    static Domain::AppStatusItem BuildStatusItem(
        const QString&         StatusId,
        Domain::AppStatusScope Scope,
        Domain::AppStatusLevel Level,
        const QString&         Message);
    void UpsertTransientStatus(
        const QString&         StatusId,
        Domain::AppStatusScope Scope,
        Domain::AppStatusLevel Level,
        const QString&         Message,
        int                    DurationMs = 2200);

    Services::AppStatusCenter& StatusCenter;
    ReadingFlowCoordinator&   ReadingFlow;
    bool                      bSelectedTextCaptureInProgress = false;
};
}
