#include "app/reading/reading_selection_coordinator.h"

#include "app/reading/reading_restart_planner.h"

namespace MaidWhisper::App
{
namespace
{
int GetRestartLevelPriority(Domain::ReadingRestartLevel Level)
{
    switch (Level)
    {
    case Domain::ReadingRestartLevel::Ai:
        return 300;
    case Domain::ReadingRestartLevel::Segment:
        return 200;
    case Domain::ReadingRestartLevel::Synthesis:
        return 100;
    }

    return 0;
}

bool bHasSelectionChange(
    const ReadingSelectionState& Left,
    const ReadingSelectionState& Right,
    Domain::ReadingSelectionChange Change)
{
    switch (Change)
    {
    case Domain::ReadingSelectionChange::Character:
        return Left.SynthesisOptions.CharacterId != Right.SynthesisOptions.CharacterId;
    case Domain::ReadingSelectionChange::Language:
        return Left.SynthesisOptions.LanguageCode != Right.SynthesisOptions.LanguageCode;
    case Domain::ReadingSelectionChange::Tone:
        return Left.SynthesisOptions.ToneId != Right.SynthesisOptions.ToneId;
    case Domain::ReadingSelectionChange::SynthesisConfig:
        return Left.SynthesisOptions.BackendApiUrl != Right.SynthesisOptions.BackendApiUrl
            || Left.SynthesisOptions.PthModelPath != Right.SynthesisOptions.PthModelPath
            || Left.SynthesisOptions.CkptModelPath != Right.SynthesisOptions.CkptModelPath
            || Left.SynthesisOptions.ReferenceAudioPath != Right.SynthesisOptions.ReferenceAudioPath
            || Left.SynthesisOptions.ReferenceText != Right.SynthesisOptions.ReferenceText
            || Left.SynthesisOptions.SynthesisRate != Right.SynthesisOptions.SynthesisRate
            || Left.SynthesisOptions.Temperature != Right.SynthesisOptions.Temperature;
    case Domain::ReadingSelectionChange::SplitMode:
        return Left.SynthesisOptions.SplitMode != Right.SynthesisOptions.SplitMode
            || Left.SegmentationLevel != Right.SegmentationLevel;
    }

    return false;
}
}

void ReadingSelectionCoordinator::Initialize(
    const Domain::TtsSynthesisOptions& Options,
    Parser::SegmentationLevel Level)
{
    AcceptDraftSelection(Options, Level);
}

void ReadingSelectionCoordinator::UpdateDraftSelection(
    const Domain::TtsSynthesisOptions& Options,
    Parser::SegmentationLevel Level)
{
    DraftSelection.SynthesisOptions = Options;
    DraftSelection.SegmentationLevel = Level;
}

void ReadingSelectionCoordinator::UpdateImmediatePlaybackRate(double PlaybackRate)
{
    DraftSelection.SynthesisOptions.PlaybackRate = PlaybackRate;
    AppliedSelection.SynthesisOptions.PlaybackRate = PlaybackRate;
}

void ReadingSelectionCoordinator::AcceptDraftSelection(
    const Domain::TtsSynthesisOptions& Options,
    Parser::SegmentationLevel Level)
{
    UpdateDraftSelection(Options, Level);
    AppliedSelection = DraftSelection;
    bInitialized = true;
}

std::optional<ReadingSelectionApplyResult> ReadingSelectionCoordinator::ApplyDraftSelection(
    bool bPersonaEnabled,
    bool bTranslationEnabled,
    bool bTranslationPreprocessRequired)
{
    if (!bHasPendingSelection())
    {
        return std::nullopt;
    }

    ReadingSelectionApplyResult Result;
    Result.Selection = DraftSelection;
    Result.Restart = BuildPendingRestartDecision(
        bPersonaEnabled,
        bTranslationEnabled,
        bTranslationPreprocessRequired);
    AppliedSelection = DraftSelection;
    return Result;
}

bool ReadingSelectionCoordinator::bIsInitialized() const
{
    return bInitialized;
}

bool ReadingSelectionCoordinator::bHasPendingSelection() const
{
    if (!bInitialized)
    {
        return false;
    }

    return bHasSelectionChange(DraftSelection, AppliedSelection, Domain::ReadingSelectionChange::Character)
        || bHasSelectionChange(DraftSelection, AppliedSelection, Domain::ReadingSelectionChange::Language)
        || bHasSelectionChange(DraftSelection, AppliedSelection, Domain::ReadingSelectionChange::Tone)
        || bHasSelectionChange(DraftSelection, AppliedSelection, Domain::ReadingSelectionChange::SynthesisConfig)
        || bHasSelectionChange(DraftSelection, AppliedSelection, Domain::ReadingSelectionChange::SplitMode);
}

const ReadingSelectionState& ReadingSelectionCoordinator::GetDraftSelection() const
{
    return DraftSelection;
}

const ReadingSelectionState& ReadingSelectionCoordinator::GetAppliedSelection() const
{
    return AppliedSelection;
}

Domain::ReadingRestartDecision ReadingSelectionCoordinator::BuildPendingRestartDecision(
    bool bPersonaEnabled,
    bool bTranslationEnabled,
    bool bTranslationPreprocessRequired) const
{
    Domain::ReadingRestartDecision MergedDecision;
    bool                           bHasDecision = false;

    const Domain::ReadingSelectionChange Changes[] =
    {
        Domain::ReadingSelectionChange::Character,
        Domain::ReadingSelectionChange::Language,
        Domain::ReadingSelectionChange::Tone,
        Domain::ReadingSelectionChange::SynthesisConfig,
        Domain::ReadingSelectionChange::SplitMode
    };

    for (const Domain::ReadingSelectionChange Change : Changes)
    {
        if (!bHasSelectionChange(DraftSelection, AppliedSelection, Change))
        {
            continue;
        }

        const Domain::ReadingRestartDecision Decision = ReadingRestartPlanner::Plan(
            Change,
            bPersonaEnabled,
            bTranslationEnabled,
            bTranslationPreprocessRequired);
        if (!bHasDecision || GetRestartLevelPriority(Decision.Level) > GetRestartLevelPriority(MergedDecision.Level))
        {
            MergedDecision.Level = Decision.Level;
        }
        if (Decision.Position == Domain::ReadingRestartPosition::FromBeginning)
        {
            MergedDecision.Position = Domain::ReadingRestartPosition::FromBeginning;
        }

        bHasDecision = true;
    }

    return MergedDecision;
}
}
