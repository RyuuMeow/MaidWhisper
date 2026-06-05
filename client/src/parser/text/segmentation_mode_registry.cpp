#include "parser/text/segmentation_mode_registry.h"

#include <QCoreApplication>

namespace MaidWhisper::Parser
{
const std::vector<SegmentationMode>& SegmentationModeRegistry::GetAvailableModes()
{
    static const std::vector<SegmentationMode> Modes =
    {
        {
            QStringLiteral("strong_pause"),
            QCoreApplication::translate("SegmentationModeRegistry", "Strong pauses"),
            QCoreApplication::translate("SegmentationModeRegistry", "Split only at sentence endings, strong pauses, and line breaks. Best for preserving long-sentence emotion."),
            SegmentationLevel::StrongPause
        },
        {
            QStringLiteral("mixed_pause"),
            QCoreApplication::translate("SegmentationModeRegistry", "Mixed pauses"),
            QCoreApplication::translate("SegmentationModeRegistry", "Default mode. Preserves short Chinese phrases and splits clear English clauses."),
            SegmentationLevel::MixedPause
        },
        {
            QStringLiteral("fine_pause"),
            QCoreApplication::translate("SegmentationModeRegistry", "Fine pauses"),
            QCoreApplication::translate("SegmentationModeRegistry", "Also splits at short pauses such as commas and colons. Best for finer synchronization."),
            SegmentationLevel::FinePause
        }
    };

    return Modes;
}

std::optional<SegmentationMode> SegmentationModeRegistry::FindById(const QString& ModeId)
{
    const QString NormalizedModeId = ModeId.trimmed();
    for (const SegmentationMode& Mode : GetAvailableModes())
    {
        if (Mode.Id == NormalizedModeId)
        {
            return Mode;
        }
    }

    return std::nullopt;
}

SegmentationMode SegmentationModeRegistry::GetDefaultMode()
{
    const std::vector<SegmentationMode>& Modes = GetAvailableModes();
    for (const SegmentationMode& Mode : Modes)
    {
        if (Mode.Level == SegmentationLevel::MixedPause)
        {
            return Mode;
        }
    }

    return Modes.front();
}
}
