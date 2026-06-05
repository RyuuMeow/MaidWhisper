#include "app/reading/reading_text_preprocess_coordinator.h"

#include "app/reading/reading_flow_coordinator.h"
#include "app/reading/reading_text_preprocess_policy.h"
#include "services/status/app_status_center.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QTimer>

#include <utility>

namespace MaidWhisper::App
{
using Domain::AppStatusAction;
using Domain::AppStatusItem;
using Domain::AppStatusLevel;
using Domain::AppStatusScope;
using Services::LlmTextPreprocessRequest;
using Services::LlmTextPreprocessResult;

ReadingTextPreprocessCoordinator::ReadingTextPreprocessCoordinator(
    Services::AppStatusCenter&          InStatusCenter,
    ReadingFlowCoordinator&            InReadingFlow,
    Services::LlmTextPreprocessor&      InLlmPreprocessor,
    const Domain::SettingsData&         InRuntimeSettings,
    ReadingTextPreprocessUiBindings     InUiBindings,
    std::function<void(const QString&)> InStartPreparedReading)
    : StatusCenter(InStatusCenter)
    , ReadingFlow(InReadingFlow)
    , LlmPreprocessor(InLlmPreprocessor)
    , RuntimeSettings(InRuntimeSettings)
    , UiBindings(std::move(InUiBindings))
    , StartPreparedReading(std::move(InStartPreparedReading))
{
}

void ReadingTextPreprocessCoordinator::BeginImportedText(
    const QString& Text,
    const QString& LanguageStrategy,
    bool           bShouldApplyLanguageHint)
{
    const QString TrimmedText = Text.trimmed();
    if (TrimmedText.isEmpty())
    {
        return;
    }

    ClearPendingLanguageMismatch();
    StatusCenter.ClearStatus(QStringLiteral("reading.language.selection"));
    const QString Strategy = NormalizeLanguageSelectionStrategy(LanguageStrategy);
    const QString InputLanguageCode = bShouldApplyLanguageHint && UiBindings.ApplyTextLanguageHint
        ? UiBindings.ApplyTextLanguageHint(TrimmedText, Strategy)
        : QString();
    if (UiBindings.AcceptDisplayedSelection)
    {
        UiBindings.AcceptDisplayedSelection();
    }

    const QString CurrentLanguageCode = UiBindings.GetCurrentLanguageCode
        ? UiBindings.GetCurrentLanguageCode()
        : QString();
    const bool bHasCompleteLanguage = UiBindings.bHasCompleteLanguage
        && UiBindings.bHasCompleteLanguage(CurrentLanguageCode);
    const bool bInputLanguageMatchesCurrentSelection =
        !InputLanguageCode.trimmed().isEmpty()
        && InputLanguageCode == CurrentLanguageCode
        && bHasCompleteLanguage;
    if (bShouldApplyLanguageHint
        && !bInputLanguageMatchesCurrentSelection
        && !RuntimeSettings.AiOptimize.bTranslationEnabled)
    {
        StatusCenter.UpsertStatus(BuildStatusItem(
            QStringLiteral("reading.language.selection"),
            AppStatusScope::Reading,
            AppStatusLevel::Warning,
            QCoreApplication::translate("Main", "The selected language does not match the input language and AI translation is disabled. Continue reading?"),
            AppStatusAction::ContinueReading));
        StatusCenter.AppendLog(
            AppStatusScope::Reading,
            AppStatusLevel::Warning,
            QStringLiteral("Input language does not match the selected character language and AI translation is disabled."),
            QStringLiteral("detected=%1 selected=%2")
                .arg(InputLanguageCode.trimmed().isEmpty() ? QStringLiteral("unknown") : InputLanguageCode)
                .arg(CurrentLanguageCode.trimmed().isEmpty() ? QStringLiteral("unknown") : CurrentLanguageCode));
        PendingLanguageMismatchText              = TrimmedText;
        PendingLanguageMismatchInputLanguageCode = InputLanguageCode;
        bHasPendingLanguageMismatch              = true;
        return;
    }

    ContinueAfterLanguageSelection(TrimmedText, InputLanguageCode);
}

bool ReadingTextPreprocessCoordinator::ContinuePendingLanguageMismatch()
{
    if (!bHasPendingLanguageMismatch)
    {
        StatusCenter.ClearStatus(QStringLiteral("reading.language.selection"));
        return false;
    }

    const QString Text              = PendingLanguageMismatchText;
    const QString InputLanguageCode = PendingLanguageMismatchInputLanguageCode;
    ClearPendingLanguageMismatch();
    StatusCenter.ClearStatus(QStringLiteral("reading.language.selection"));
    ContinueAfterLanguageSelection(Text, InputLanguageCode);
    return true;
}

void ReadingTextPreprocessCoordinator::CancelPendingWork()
{
    ReadingFlow.ClearPendingLlmPreprocessRequestId();
    LlmPreprocessor.CancelAll();
    ClearPendingLanguageMismatch();
    ClearPendingLlmState();
    StatusCenter.ClearStatus(QStringLiteral("reading.language.selection"));
}

void ReadingTextPreprocessCoordinator::HandleTextPreprocessCompleted(const LlmTextPreprocessResult& Result)
{
    if (!ReadingFlow.bIsExpectedLlmPreprocessRequest(Result.RequestId))
    {
        StatusCenter.AppendDebugLog(
            AppStatusLevel::Warning,
            QStringLiteral("Ignored stale LLM text preprocessing result: request=%1").arg(Result.RequestId),
            QStringLiteral("llm"));
        return;
    }

    const LlmPreprocessStage CompletedStage = PendingLlmStage;
    ReadingFlow.ClearPendingLlmPreprocessRequestId();
    if (Result.bCancelled)
    {
        ClearPendingLlmState();
        StatusCenter.ClearStatus(QStringLiteral("reading.ai.optimize"));
        return;
    }

    if (!Result.bSucceeded)
    {
        const bool bCanUseTranslatedText =
            CompletedStage == LlmPreprocessStage::PersonaAfterTranslation
            && !Result.OriginalText.trimmed().isEmpty();
        const QString FallbackLog = bCanUseTranslatedText
            ? QStringLiteral("AI character voice preprocessing fallback to translated text: %1").arg(Result.Message)
            : QStringLiteral("LLM text preprocessing fallback to original text: %1").arg(Result.Message);
        StatusCenter.AppendLog(
            AppStatusScope::Reading,
            AppStatusLevel::Warning,
            FallbackLog,
            QStringLiteral("llm"));
        StartPreparedReading(Result.OriginalText);
        UpsertTransientStatus(
            QStringLiteral("reading.ai.optimize.error"),
            AppStatusScope::Reading,
            AppStatusLevel::Error,
            bCanUseTranslatedText
                ? QStringLiteral("AI character voice unavailable; reading translated text. %1").arg(Result.Message)
                : QStringLiteral("AI unavailable; reading original text. %1").arg(Result.Message),
            4200);
        ClearPendingLlmState();
        StatusCenter.ClearStatus(QStringLiteral("reading.ai.optimize"));
        return;
    }

    if (CompletedStage == LlmPreprocessStage::TranslationBeforePersona)
    {
        StatusCenter.AppendLog(
            AppStatusScope::Reading,
            AppStatusLevel::Ready,
            QStringLiteral("AI translation preprocessing completed; applying character voice."),
            QStringLiteral("llm"));
        LlmTextPreprocessRequest PersonaRequest = BuildLlmRequest(
            Result.ProcessedText,
            PendingTwoStageTargetLanguageCode,
            true,
            false);
        PersonaRequest.Personality = PendingTwoStagePersonality;
        PendingLlmStage = LlmPreprocessStage::PersonaAfterTranslation;
        StartLlmPreprocess(
            PersonaRequest,
            QStringLiteral("Applying character voice..."),
            QStringLiteral("AI character voice preprocessing started after translation."));
        return;
    }

    StatusCenter.ClearStatus(QStringLiteral("reading.ai.optimize"));
    StatusCenter.AppendLog(
        AppStatusScope::Reading,
        AppStatusLevel::Ready,
        CompletedStage == LlmPreprocessStage::PersonaAfterTranslation
            ? QStringLiteral("AI translation and character voice preprocessing completed.")
            : (CompletedStage == LlmPreprocessStage::TranslationOnly
                ? QStringLiteral("AI translation preprocessing completed.")
                : QStringLiteral("AI character voice preprocessing completed.")),
        QStringLiteral("llm"));
    StatusCenter.AppendDebugLog(
        AppStatusLevel::Ready,
        QStringLiteral("LLM text preprocessing output: original=%1 chars processed=%2 chars")
            .arg(Result.OriginalText.length())
            .arg(Result.ProcessedText.length()),
        QStringLiteral("llm"));
    StartPreparedReading(Result.ProcessedText);
    ClearPendingLlmState();
}

QString ReadingTextPreprocessCoordinator::NormalizeLanguageSelectionStrategy(const QString& Strategy)
{
    return Strategy == QStringLiteral("language-config-first")
        ? QStringLiteral("language-config-first")
        : QStringLiteral("none");
}

AppStatusItem ReadingTextPreprocessCoordinator::BuildStatusItem(
    const QString&  StatusId,
    AppStatusScope  Scope,
    AppStatusLevel  Level,
    const QString&  Message,
    AppStatusAction Action)
{
    AppStatusItem Item;
    Item.StatusId    = StatusId;
    Item.Scope       = Scope;
    Item.Level       = Level;
    Item.Action      = Action;
    Item.Message     = Message;
    Item.bPrimary    = true;
    Item.bPersistent = false;
    return Item;
}

void ReadingTextPreprocessCoordinator::UpsertTransientStatus(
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

void ReadingTextPreprocessCoordinator::ContinueAfterLanguageSelection(
    const QString& TrimmedText,
    const QString& InputLanguageCode)
{
    const QString TargetLanguageCode = UiBindings.GetCurrentLanguageCode
        ? UiBindings.GetCurrentLanguageCode()
        : QString();
    const bool bTranslationPreprocessRequired =
        ReadingTextPreprocessPolicy::bRequiresTranslationPreprocess(
            RuntimeSettings.AiOptimize.bTranslationEnabled,
            InputLanguageCode,
            TargetLanguageCode);
    if (RuntimeSettings.AiOptimize.bTranslationEnabled && !bTranslationPreprocessRequired)
    {
        StatusCenter.AppendDebugLog(
            AppStatusLevel::Ready,
            QStringLiteral("Skipped AI translation because input already matches target language: %1.")
                .arg(TargetLanguageCode),
            QStringLiteral("llm"));
    }

    if (!ReadingTextPreprocessPolicy::bRequiresLlmPreprocess(
            RuntimeSettings.AiOptimize.bPersonaEnabled,
            RuntimeSettings.AiOptimize.bTranslationEnabled,
            InputLanguageCode,
            TargetLanguageCode))
    {
        StartPreparedReading(TrimmedText);
        return;
    }

    const bool bPersonaPreprocessRequired = RuntimeSettings.AiOptimize.bPersonaEnabled;
    if (bPersonaPreprocessRequired && bTranslationPreprocessRequired)
    {
        PendingTwoStageTargetLanguageCode = TargetLanguageCode;
        PendingTwoStagePersonality = UiBindings.GetCurrentCharacterPersonality
            ? UiBindings.GetCurrentCharacterPersonality()
            : QString();
        PendingLlmStage = LlmPreprocessStage::TranslationBeforePersona;
        StartLlmPreprocess(
            BuildLlmRequest(
                TrimmedText,
                TargetLanguageCode,
                false,
                true),
            QStringLiteral("Translating text..."),
            QStringLiteral("AI translation preprocessing started before character voice."));
        StatusCenter.AppendLog(
            AppStatusScope::Reading,
            AppStatusLevel::Loading,
            QStringLiteral("AI translation requested: detected=%1 target=%2.")
                .arg(InputLanguageCode.trimmed().isEmpty() ? QStringLiteral("unknown") : InputLanguageCode)
                .arg(TargetLanguageCode),
            QStringLiteral("llm"));
        return;
    }

    LlmTextPreprocessRequest Request = BuildLlmRequest(
        TrimmedText,
        TargetLanguageCode,
        bPersonaPreprocessRequired,
        bTranslationPreprocessRequired);
    PendingLlmStage = Request.bTranslationEnabled
        ? LlmPreprocessStage::TranslationOnly
        : LlmPreprocessStage::PersonaOnly;
    StartLlmPreprocess(
        Request,
        Request.bTranslationEnabled
            ? QStringLiteral("Translating text...")
            : QStringLiteral("Applying character voice..."),
        Request.bTranslationEnabled
            ? QStringLiteral("AI translation preprocessing started.")
            : QStringLiteral("AI character voice preprocessing started."));
    if (Request.bTranslationEnabled)
    {
        StatusCenter.AppendLog(
            AppStatusScope::Reading,
            AppStatusLevel::Loading,
            QStringLiteral("AI translation requested: detected=%1 target=%2.")
                .arg(InputLanguageCode.trimmed().isEmpty() ? QStringLiteral("unknown") : InputLanguageCode)
                .arg(Request.TargetLanguageCode),
            QStringLiteral("llm"));
    }
}

LlmTextPreprocessRequest ReadingTextPreprocessCoordinator::BuildLlmRequest(
    const QString& Text,
    const QString& TargetLanguageCode,
    bool           bPersonaEnabled,
    bool           bTranslationEnabled) const
{
    LlmTextPreprocessRequest Request;
    Request.ProviderId          = RuntimeSettings.AiOptimize.Provider;
    Request.EndpointUrl         = RuntimeSettings.AiOptimize.EndpointUrl;
    Request.ModelName           = RuntimeSettings.AiOptimize.ModelName;
    Request.ApiKey              = RuntimeSettings.AiOptimize.ApiKey;
    Request.SystemPromptId      = RuntimeSettings.AiOptimize.SystemPromptId;
    Request.OriginalText        = Text;
    Request.Personality         = bPersonaEnabled && UiBindings.GetCurrentCharacterPersonality
        ? UiBindings.GetCurrentCharacterPersonality()
        : QString();
    Request.PersonaCreativityLevel = RuntimeSettings.AiOptimize.PersonaCreativityLevel;
    Request.TargetLanguageCode  = TargetLanguageCode;
    Request.ChinesePreference   = RuntimeSettings.AiOptimize.ChinesePreference;
    Request.bPersonaEnabled     = bPersonaEnabled;
    Request.bTranslationEnabled = bTranslationEnabled;
    Request.TimeoutMs           = RuntimeSettings.AiOptimize.TimeoutMs;
    return Request;
}

void ReadingTextPreprocessCoordinator::StartLlmPreprocess(
    const LlmTextPreprocessRequest& Request,
    const QString&                  StatusMessage,
    const QString&                  LogMessage)
{
    StatusCenter.UpsertStatus(BuildStatusItem(
        QStringLiteral("reading.ai.optimize"),
        AppStatusScope::Reading,
        AppStatusLevel::Loading,
        StatusMessage));
    StatusCenter.AppendLog(
        AppStatusScope::Reading,
        AppStatusLevel::Loading,
        LogMessage,
        QStringLiteral("llm"));
    ReadingFlow.SetPendingLlmPreprocessRequestId(LlmPreprocessor.Preprocess(Request));
}

void ReadingTextPreprocessCoordinator::ClearPendingLanguageMismatch()
{
    PendingLanguageMismatchText.clear();
    PendingLanguageMismatchInputLanguageCode.clear();
    bHasPendingLanguageMismatch = false;
}

void ReadingTextPreprocessCoordinator::ClearPendingLlmState()
{
    PendingTwoStageTargetLanguageCode.clear();
    PendingTwoStagePersonality.clear();
    PendingLlmStage = LlmPreprocessStage::None;
}
}
