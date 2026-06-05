#pragma once

namespace MaidWhisper::Domain
{
enum class ReadingSelectionChange
{
    Character,
    Language,
    Tone,
    SynthesisConfig,
    SplitMode
};

enum class ReadingRestartLevel
{
    Ai,
    Segment,
    Synthesis
};

enum class ReadingRestartPosition
{
    FromBeginning,
    PreserveCurrentSegment
};

struct ReadingRestartDecision
{
    ReadingRestartLevel    Level    = ReadingRestartLevel::Synthesis;
    ReadingRestartPosition Position = ReadingRestartPosition::PreserveCurrentSegment;
};
}
