#pragma once

#include "parser/text/text_segmenter.h"

#include <QString>

#include <optional>
#include <vector>

namespace MaidWhisper::Parser
{
struct SegmentationMode
{
    QString           Id;
    QString           DisplayName;
    QString           Description;
    SegmentationLevel Level = SegmentationLevel::MixedPause;
};

class SegmentationModeRegistry final
{
public:
    static const std::vector<SegmentationMode>& GetAvailableModes();
    static std::optional<SegmentationMode> FindById(const QString& ModeId);
    static SegmentationMode GetDefaultMode();
};
}
