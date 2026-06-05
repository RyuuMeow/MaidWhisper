#pragma once

#include "domain/reading/reading_restart.h"
#include "domain/tts/tts_request.h"
#include "parser/text/text_segmenter.h"

#include <optional>

namespace MaidWhisper::App
{
struct ReadingSelectionState
{
    Domain::TtsSynthesisOptions SynthesisOptions;
    Parser::SegmentationLevel   SegmentationLevel = Parser::SegmentationLevel::MixedPause;
};

struct ReadingSelectionApplyResult
{
    ReadingSelectionState           Selection;
    Domain::ReadingRestartDecision Restart;
};

class ReadingSelectionCoordinator final
{
public:
    // === Selection State ===
    void Initialize(const Domain::TtsSynthesisOptions& Options, Parser::SegmentationLevel Level);
    void UpdateDraftSelection(const Domain::TtsSynthesisOptions& Options, Parser::SegmentationLevel Level);
    void UpdateImmediatePlaybackRate(double PlaybackRate);
    void AcceptDraftSelection(const Domain::TtsSynthesisOptions& Options, Parser::SegmentationLevel Level);
    std::optional<ReadingSelectionApplyResult> ApplyDraftSelection(
        bool bPersonaEnabled,
        bool bTranslationEnabled,
        bool bTranslationPreprocessRequired);

    bool bIsInitialized() const;
    bool bHasPendingSelection() const;
    const ReadingSelectionState& GetDraftSelection() const;
    const ReadingSelectionState& GetAppliedSelection() const;

private:
    Domain::ReadingRestartDecision BuildPendingRestartDecision(
        bool bPersonaEnabled,
        bool bTranslationEnabled,
        bool bTranslationPreprocessRequired) const;

    ReadingSelectionState DraftSelection;
    ReadingSelectionState AppliedSelection;
    bool                  bInitialized = false;
};
}
