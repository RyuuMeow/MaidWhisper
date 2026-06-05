#include "app/reading/reading_flow_coordinator.h"

namespace MaidWhisper::App
{
void ReadingFlowCoordinator::CaptureSourceText(const QString& Text)
{
    CapturedSourceText = Text.trimmed();
}

void ReadingFlowCoordinator::UpdateCurrentReadingText(const QString& Text)
{
    CurrentReadingText = Text.trimmed();
}

void ReadingFlowCoordinator::Clear()
{
    CapturedSourceText.clear();
    CurrentReadingText.clear();
    PendingCapturedInput.clear();
    CurrentSegmentationLevel = Parser::SegmentationLevel::MixedPause;
}

const QString& ReadingFlowCoordinator::GetCapturedSourceText() const
{
    return CapturedSourceText;
}

const QString& ReadingFlowCoordinator::GetCurrentReadingText() const
{
    return CurrentReadingText;
}

void ReadingFlowCoordinator::StageCapturedInput(const QString& Text)
{
    PendingCapturedInput = Text.trimmed();
}

void ReadingFlowCoordinator::ClearPendingCapturedInput()
{
    PendingCapturedInput.clear();
}

bool ReadingFlowCoordinator::bHasPendingCapturedInput() const
{
    return !PendingCapturedInput.trimmed().isEmpty();
}

const QString& ReadingFlowCoordinator::GetPendingCapturedInput() const
{
    return PendingCapturedInput;
}

void ReadingFlowCoordinator::SetCurrentSegmentationLevel(Parser::SegmentationLevel Level)
{
    CurrentSegmentationLevel = Level;
}

Parser::SegmentationLevel ReadingFlowCoordinator::GetCurrentSegmentationLevel() const
{
    return CurrentSegmentationLevel;
}

void ReadingFlowCoordinator::SetLastBackendHealthResult(const Domain::BackendHealthResult& Result)
{
    LastBackendHealthResult = Result;
}

void ReadingFlowCoordinator::UpdateBackendHealthStatus(Domain::BackendAvailability Status)
{
    LastBackendHealthResult.Status = Status;
}

const Domain::BackendHealthResult& ReadingFlowCoordinator::GetLastBackendHealthResult() const
{
    return LastBackendHealthResult;
}

void ReadingFlowCoordinator::SetBackendStartupInProgress(bool bInProgress)
{
    bBackendStartupInProgress = bInProgress;
}

bool ReadingFlowCoordinator::bIsBackendStartupInProgress() const
{
    return bBackendStartupInProgress;
}

void ReadingFlowCoordinator::QueuePendingReadingStart(const QString& Text, Parser::SegmentationLevel Level)
{
    bPendingReadingStart = true;
    PendingReadingText   = Text.trimmed();
    PendingReadingLevel  = Level;
}

void ReadingFlowCoordinator::CancelPendingReadingStart()
{
    bPendingReadingStart = false;
    PendingReadingText.clear();
    PendingReadingLevel = Parser::SegmentationLevel::MixedPause;
    ClearPendingBackendHealthRequestId();
    ClearPendingModelValidationRequestId();
}

bool ReadingFlowCoordinator::bHasPendingReadingStart() const
{
    return bPendingReadingStart && !PendingReadingText.trimmed().isEmpty();
}

const QString& ReadingFlowCoordinator::GetPendingReadingText() const
{
    return PendingReadingText;
}

Parser::SegmentationLevel ReadingFlowCoordinator::GetPendingReadingLevel() const
{
    return PendingReadingLevel;
}

void ReadingFlowCoordinator::SetPendingBackendHealthRequestId(int RequestId)
{
    PendingBackendHealthRequestId = RequestId;
}

void ReadingFlowCoordinator::ClearPendingBackendHealthRequestId()
{
    PendingBackendHealthRequestId = 0;
}

int ReadingFlowCoordinator::GetPendingBackendHealthRequestId() const
{
    return PendingBackendHealthRequestId;
}

bool ReadingFlowCoordinator::bIsExpectedBackendHealthRequest(int RequestId) const
{
    return PendingBackendHealthRequestId == 0 || PendingBackendHealthRequestId == RequestId;
}

void ReadingFlowCoordinator::SetPendingModelValidationRequestId(int RequestId)
{
    PendingModelValidationRequestId = RequestId;
}

void ReadingFlowCoordinator::ClearPendingModelValidationRequestId()
{
    PendingModelValidationRequestId = 0;
}

int ReadingFlowCoordinator::GetPendingModelValidationRequestId() const
{
    return PendingModelValidationRequestId;
}

bool ReadingFlowCoordinator::bIsExpectedModelValidationRequest(int RequestId) const
{
    return PendingModelValidationRequestId != 0 && PendingModelValidationRequestId == RequestId;
}

void ReadingFlowCoordinator::SetPendingLlmPreprocessRequestId(int RequestId)
{
    PendingLlmPreprocessRequestId = RequestId;
}

void ReadingFlowCoordinator::ClearPendingLlmPreprocessRequestId()
{
    PendingLlmPreprocessRequestId = 0;
}

bool ReadingFlowCoordinator::bIsExpectedLlmPreprocessRequest(int RequestId) const
{
    return PendingLlmPreprocessRequestId != 0 && PendingLlmPreprocessRequestId == RequestId;
}

}
