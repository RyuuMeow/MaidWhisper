#pragma once

#include "domain/backend/backend_status.h"
#include "parser/text/text_segmenter.h"

#include <QString>

namespace MaidWhisper::App
{
class ReadingFlowCoordinator final
{
public:
    // === Text State ===
    void CaptureSourceText(const QString& Text);
    void UpdateCurrentReadingText(const QString& Text);
    void Clear();
    const QString& GetCapturedSourceText() const;
    const QString& GetCurrentReadingText() const;

    // === Pending Captured Input ===
    void StageCapturedInput(const QString& Text);
    void ClearPendingCapturedInput();
    bool bHasPendingCapturedInput() const;
    const QString& GetPendingCapturedInput() const;

    // === Segmentation ===
    void SetCurrentSegmentationLevel(Parser::SegmentationLevel Level);
    Parser::SegmentationLevel GetCurrentSegmentationLevel() const;

    // === Backend Preflight ===
    void SetLastBackendHealthResult(const Domain::BackendHealthResult& Result);
    void UpdateBackendHealthStatus(Domain::BackendAvailability Status);
    const Domain::BackendHealthResult& GetLastBackendHealthResult() const;
    void SetBackendStartupInProgress(bool bInProgress);
    bool bIsBackendStartupInProgress() const;

    // === Pending Reading Start ===
    void QueuePendingReadingStart(const QString& Text, Parser::SegmentationLevel Level);
    void CancelPendingReadingStart();
    bool bHasPendingReadingStart() const;
    const QString& GetPendingReadingText() const;
    Parser::SegmentationLevel GetPendingReadingLevel() const;

    void SetPendingBackendHealthRequestId(int RequestId);
    void ClearPendingBackendHealthRequestId();
    int GetPendingBackendHealthRequestId() const;
    bool bIsExpectedBackendHealthRequest(int RequestId) const;

    void SetPendingModelValidationRequestId(int RequestId);
    void ClearPendingModelValidationRequestId();
    int GetPendingModelValidationRequestId() const;
    bool bIsExpectedModelValidationRequest(int RequestId) const;

    // === LLM Preprocess ===
    void SetPendingLlmPreprocessRequestId(int RequestId);
    void ClearPendingLlmPreprocessRequestId();
    bool bIsExpectedLlmPreprocessRequest(int RequestId) const;

private:
    QString                   CapturedSourceText;
    QString                   CurrentReadingText;
    QString                   PendingCapturedInput;
    Parser::SegmentationLevel CurrentSegmentationLevel = Parser::SegmentationLevel::MixedPause;
    Domain::BackendHealthResult LastBackendHealthResult;
    QString                   PendingReadingText;
    Parser::SegmentationLevel PendingReadingLevel = Parser::SegmentationLevel::MixedPause;
    int                       PendingBackendHealthRequestId = 0;
    int                       PendingModelValidationRequestId = 0;
    int                       PendingLlmPreprocessRequestId = 0;
    bool                      bPendingReadingStart = false;
    bool                      bBackendStartupInProgress = false;
};
}
