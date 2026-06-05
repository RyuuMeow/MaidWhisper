#pragma once

#include "domain/reading/reading_session.h"
#include "parser/text/text_segmenter.h"

#include <QString>

#include <vector>

namespace MaidWhisper::App
{
class ReadingSessionFactory final
{
public:
    // === Creation ===
    static Domain::ReadingSession CreateFromText(const QString& Text, Parser::SegmentationLevel Level = Parser::SegmentationLevel::MixedPause);
    static Domain::ReadingSession CreateFromSegments(const QString& Text, const std::vector<QString>& SegmentTexts);

private:
    // === Segment Identity ===
    static QString BuildSegmentId(int SegmentIndex);
};
}
