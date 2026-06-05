#include "parser/text/text_segmenter.h"

#include <algorithm>

namespace MaidWhisper::Parser
{
namespace
{
constexpr qsizetype MaxProtectedBracketSpanLength = 160;
}

std::vector<QString> TextSegmenter::Split(const QString& Text, SegmentationLevel Level)
{
    std::vector<QString> Segments;
    QString              CurrentSegment;
    std::vector<QChar>   BracketStack;
    qsizetype            ProtectedBracketStartIndex = -1;

    for (qsizetype Index = 0; Index < Text.size(); ++Index)
    {
        const QChar Character = Text.at(Index);
        bool        bClosedBracketAfterSentenceEnd = false;

        if (bIsOpeningBracket(Character))
        {
            if (BracketStack.empty())
            {
                ProtectedBracketStartIndex = Index;
            }

            BracketStack.push_back(Character);
        }
        else if (bIsClosingBracket(Character))
        {
            const bool bWasInsideBracket = !BracketStack.empty();
            TextSegmenter::bCloseBracketStack(BracketStack, Character);
            if (BracketStack.empty())
            {
                ProtectedBracketStartIndex = -1;
                const QChar PreviousCharacter = Index > 0 ? Text.at(Index - 1) : QChar();
                bClosedBracketAfterSentenceEnd =
                    bWasInsideBracket && (bIsStrongPause(PreviousCharacter) || PreviousCharacter == QChar(u'…'));
            }
        }

        const bool bIsInsideProtectedBracket =
            !BracketStack.empty() && ProtectedBracketStartIndex >= 0 &&
            Index - ProtectedBracketStartIndex <= MaxProtectedBracketSpanLength;

        CurrentSegment.append(Character);

        if (bIsInsideProtectedBracket || (!bClosedBracketAfterSentenceEnd && !bShouldSplitAt(Text, Index, Level)))
        {
            continue;
        }

        while (Index + 1 < Text.size() && bIsSentenceSuffix(Text.at(Index + 1)))
        {
            ++Index;
            const QChar SuffixCharacter = Text.at(Index);

            if (bIsOpeningBracket(SuffixCharacter))
            {
                BracketStack.push_back(SuffixCharacter);
            }
            else if (bIsClosingBracket(SuffixCharacter))
            {
                TextSegmenter::bCloseBracketStack(BracketStack, SuffixCharacter);
            }

            CurrentSegment.append(SuffixCharacter);
        }

        const QString TrimmedSegment = CurrentSegment.trimmed();
        if (!TrimmedSegment.isEmpty())
        {
            Segments.push_back(TrimmedSegment);
        }

        CurrentSegment.clear();
        if (!BracketStack.empty())
        {
            BracketStack.clear();
            ProtectedBracketStartIndex = -1;
        }
    }

    const QString TrimmedSegment = CurrentSegment.trimmed();
    if (!TrimmedSegment.isEmpty())
    {
        Segments.push_back(TrimmedSegment);
    }

    return NormalizeSegments(Segments);
}

std::vector<QString> TextSegmenter::SplitByStrongPause(const QString& Text)
{
    return Split(Text, SegmentationLevel::StrongPause);
}

bool TextSegmenter::bShouldSplitAt(const QString& Text, qsizetype Index, SegmentationLevel Level)
{
    const QChar Character = Text.at(Index);

    if (bIsLineBreak(Character))
    {
        return true;
    }

    if (bIsStrongPause(Character))
    {
        return true;
    }

    if (Level == SegmentationLevel::StrongPause)
    {
        return false;
    }

    if (bIsMixedCommaBoundary(Text, Index))
    {
        return true;
    }

    if (Level == SegmentationLevel::MixedPause)
    {
        return false;
    }

    return bIsFinePause(Character);
}

bool TextSegmenter::bIsStrongPause(const QChar Character)
{
    return Character == QChar(u'。')
        || Character == QChar(u'！')
        || Character == QChar(u'？')
        || Character == QChar(u'；')
        || Character == QChar(u'.')
        || Character == QChar(u'!')
        || Character == QChar(u'?')
        || Character == QChar(u';');
}

bool TextSegmenter::bIsMixedCommaBoundary(const QString& Text, qsizetype Index)
{
    if (Text.at(Index) != QChar(u','))
    {
        return false;
    }

    qsizetype NextIndex = Index + 1;
    if (NextIndex >= Text.size() || !Text.at(NextIndex).isSpace())
    {
        return false;
    }

    while (NextIndex < Text.size() && Text.at(NextIndex).isSpace() && !bIsLineBreak(Text.at(NextIndex)))
    {
        ++NextIndex;
    }

    if (NextIndex >= Text.size())
    {
        return false;
    }

    const QChar NextCharacter = Text.at(NextIndex);
    return NextCharacter >= QChar(u'A') && NextCharacter <= QChar(u'Z');
}

bool TextSegmenter::bIsFinePause(const QChar Character)
{
    return Character == QChar(u'，')
        || Character == QChar(u',')
        || Character == QChar(u'、')
        || Character == QChar(u'：')
        || Character == QChar(u':');
}

bool TextSegmenter::bIsLineBreak(const QChar Character)
{
    return Character == QChar(u'\n') || Character == QChar(u'\r');
}

bool TextSegmenter::bIsRightQuote(const QChar Character)
{
    return Character == QChar(u'」')
        || Character == QChar(u'』')
        || Character == QChar(u'"');
}

bool TextSegmenter::bIsOpeningBracket(const QChar Character)
{
    return Character == QChar(u'(')
        || Character == QChar(u'（')
        || Character == QChar(u'[')
        || Character == QChar(u'［')
        || Character == QChar(u'{')
        || Character == QChar(u'｛')
        || Character == QChar(u'【')
        || Character == QChar(u'〔')
        || Character == QChar(u'《')
        || Character == QChar(u'〈');
}

bool TextSegmenter::bIsClosingBracket(const QChar Character)
{
    return Character == QChar(u')')
        || Character == QChar(u'）')
        || Character == QChar(u']')
        || Character == QChar(u'］')
        || Character == QChar(u'}')
        || Character == QChar(u'｝')
        || Character == QChar(u'】')
        || Character == QChar(u'〕')
        || Character == QChar(u'》')
        || Character == QChar(u'〉');
}

bool TextSegmenter::bIsMatchingBracketPair(const QChar OpeningBracket, const QChar ClosingBracket)
{
    return (OpeningBracket == QChar(u'(') && ClosingBracket == QChar(u')'))
        || (OpeningBracket == QChar(u'（') && ClosingBracket == QChar(u'）'))
        || (OpeningBracket == QChar(u'[') && ClosingBracket == QChar(u']'))
        || (OpeningBracket == QChar(u'［') && ClosingBracket == QChar(u'］'))
        || (OpeningBracket == QChar(u'{') && ClosingBracket == QChar(u'}'))
        || (OpeningBracket == QChar(u'｛') && ClosingBracket == QChar(u'｝'))
        || (OpeningBracket == QChar(u'【') && ClosingBracket == QChar(u'】'))
        || (OpeningBracket == QChar(u'〔') && ClosingBracket == QChar(u'〕'))
        || (OpeningBracket == QChar(u'《') && ClosingBracket == QChar(u'》'))
        || (OpeningBracket == QChar(u'〈') && ClosingBracket == QChar(u'〉'));
}

bool TextSegmenter::bCloseBracketStack(std::vector<QChar>& BracketStack, const QChar ClosingBracket)
{
    if (BracketStack.empty())
    {
        return false;
    }

    if (bIsMatchingBracketPair(BracketStack.back(), ClosingBracket))
    {
        BracketStack.pop_back();
        return true;
    }

    const auto MatchingOpening = std::find_if(
        BracketStack.rbegin(),
        BracketStack.rend(),
        [ClosingBracket](const QChar OpeningBracket)
        {
            return bIsMatchingBracketPair(OpeningBracket, ClosingBracket);
        });

    if (MatchingOpening == BracketStack.rend())
    {
        return false;
    }

    BracketStack.erase(MatchingOpening.base() - 1, BracketStack.end());
    return true;
}

bool TextSegmenter::bIsSentenceSuffix(const QChar Character)
{
    return bIsStrongPause(Character)
        || Character == QChar(u'…')
        || Character == QChar(u'—')
        || bIsRightQuote(Character)
        || bIsClosingBracket(Character);
}

bool TextSegmenter::bIsSymbolOnlySegment(const QString& Segment)
{
    bool bHasVisibleSymbol = false;

    for (const QChar Character : Segment)
    {
        if (Character.isSpace())
        {
            continue;
        }

        if (Character.isLetterOrNumber())
        {
            return false;
        }

        bHasVisibleSymbol = true;
    }

    return bHasVisibleSymbol;
}

bool TextSegmenter::bIsDecorativeSeparatorSegment(const QString& Segment)
{
    const QString TrimmedSegment = Segment.trimmed();
    if (TrimmedSegment.size() < 3)
    {
        return false;
    }

    for (const QChar Character : TrimmedSegment)
    {
        const bool bIsSeparatorCharacter =
            Character == QChar(u'-')
            || Character == QChar(u'=')
            || Character == QChar(u'_')
            || Character == QChar(u'*')
            || Character == QChar(u'~')
            || Character == QChar(u'─')
            || Character == QChar(u'━');
        if (!bIsSeparatorCharacter)
        {
            return false;
        }
    }

    return true;
}

std::vector<QString> TextSegmenter::NormalizeSegments(const std::vector<QString>& Segments)
{
    std::vector<QString> NormalizedSegments;
    QString              PendingSymbolPrefix;

    for (const QString& Segment : Segments)
    {
        const QString TrimmedSegment = Segment.trimmed();
        if (TrimmedSegment.isEmpty() || bIsDecorativeSeparatorSegment(TrimmedSegment))
        {
            continue;
        }

        if (bIsSymbolOnlySegment(TrimmedSegment))
        {
            if (!NormalizedSegments.empty())
            {
                NormalizedSegments.back().append(TrimmedSegment);
            }
            else
            {
                PendingSymbolPrefix.append(TrimmedSegment);
            }

            continue;
        }

        if (!PendingSymbolPrefix.isEmpty())
        {
            NormalizedSegments.push_back(PendingSymbolPrefix + TrimmedSegment);
            PendingSymbolPrefix.clear();
            continue;
        }

        NormalizedSegments.push_back(TrimmedSegment);
    }

    if (!PendingSymbolPrefix.isEmpty() && !NormalizedSegments.empty())
    {
        NormalizedSegments.back().append(PendingSymbolPrefix);
    }

    return NormalizedSegments;
}
}
