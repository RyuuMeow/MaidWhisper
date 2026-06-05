#pragma once

#include "domain/reading/reading_session.h"
#include "parser/text/text_segmenter.h"

#include <QString>

#include <vector>

namespace MaidWhisper::App
{
struct ReadingPipelineContext
{
    QString                   RequestId;
    QString                   SourceText;
    QString                   NormalizedText;
    std::vector<QString>      SegmentTexts;
    Parser::SegmentationLevel Level      = Parser::SegmentationLevel::MixedPause;
    Domain::ReadingSession    Session;
    QString                   ErrorStage;
    QString                   ErrorMessage;
    bool                      bSucceeded = true;
};
}
