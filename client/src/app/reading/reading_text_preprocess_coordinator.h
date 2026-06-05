#pragma once

#include "domain/settings/settings_data.h"
#include "domain/status/app_status.h"
#include "services/llm/llm_text_preprocessor.h"

#include <QString>

#include <functional>

namespace MaidWhisper::Services
{
class AppStatusCenter;
}

namespace MaidWhisper::App
{
class ReadingFlowCoordinator;

struct ReadingTextPreprocessUiBindings
{
    std::function<QString(const QString&, const QString&)> ApplyTextLanguageHint;
    std::function<void()>                                  AcceptDisplayedSelection;
    std::function<QString()>                               GetCurrentLanguageCode;
    std::function<bool(const QString&)>                    bHasCompleteLanguage;
    std::function<QString()>                               GetCurrentCharacterPersonality;
};

class ReadingTextPreprocessCoordinator final
{
public:
    ReadingTextPreprocessCoordinator(
        Services::AppStatusCenter&                   StatusCenter,
        ReadingFlowCoordinator&                     ReadingFlow,
        Services::LlmTextPreprocessor&               LlmPreprocessor,
        const Domain::SettingsData&                  RuntimeSettings,
        ReadingTextPreprocessUiBindings              UiBindings,
        std::function<void(const QString&)>           StartPreparedReading);

    // === Reading Start ===
    void BeginImportedText(
        const QString& Text,
        const QString& LanguageStrategy,
        bool           bShouldApplyLanguageHint);
    bool ContinuePendingLanguageMismatch();
    void CancelPendingWork();

    // === LLM Completion ===
    void HandleTextPreprocessCompleted(const Services::LlmTextPreprocessResult& Result);

private:
    static QString NormalizeLanguageSelectionStrategy(const QString& Strategy);
    static Domain::AppStatusItem BuildStatusItem(
        const QString&         StatusId,
        Domain::AppStatusScope Scope,
        Domain::AppStatusLevel Level,
        const QString&         Message,
        Domain::AppStatusAction Action = Domain::AppStatusAction::None);
    void UpsertTransientStatus(
        const QString&         StatusId,
        Domain::AppStatusScope Scope,
        Domain::AppStatusLevel Level,
        const QString&         Message,
        int                    DurationMs);
    void ContinueAfterLanguageSelection(
        const QString& TrimmedText,
        const QString& InputLanguageCode);
    Services::LlmTextPreprocessRequest BuildLlmRequest(
        const QString& Text,
        const QString& TargetLanguageCode,
        bool           bPersonaEnabled,
        bool           bTranslationEnabled) const;
    void StartLlmPreprocess(
        const Services::LlmTextPreprocessRequest& Request,
        const QString&                            StatusMessage,
        const QString&                            LogMessage);
    void ClearPendingLanguageMismatch();
    void ClearPendingLlmState();

    enum class LlmPreprocessStage
    {
        None,
        TranslationOnly,
        PersonaOnly,
        TranslationBeforePersona,
        PersonaAfterTranslation
    };

    Services::AppStatusCenter&         StatusCenter;
    ReadingFlowCoordinator&           ReadingFlow;
    Services::LlmTextPreprocessor&     LlmPreprocessor;
    const Domain::SettingsData&        RuntimeSettings;
    ReadingTextPreprocessUiBindings    UiBindings;
    std::function<void(const QString&)> StartPreparedReading;
    QString                            PendingLanguageMismatchText;
    QString                            PendingLanguageMismatchInputLanguageCode;
    QString                            PendingTwoStageTargetLanguageCode;
    QString                            PendingTwoStagePersonality;
    bool                               bHasPendingLanguageMismatch = false;
    LlmPreprocessStage                 PendingLlmStage = LlmPreprocessStage::None;
};
}
