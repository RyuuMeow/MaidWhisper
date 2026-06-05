#pragma once

/**
 * @file text_segmenter.h
 * @brief 文本切片器 (Text Segmenter)
 *
 * 本工具提供三種不同精細度的文字切片演算法，可用於處理中英文混合文本的斷句。
 *
 * 三種切片模式說明與範例：
 *
 * 1. StrongPause (強停頓切片)
 *    - 說明：只在句子結構完整結束的標點符號處切斷（如 。 ！ ？ ； . ! ? ;）。
 *    - 中文範例："歡迎光臨！今天的主題演講即將開始。請各位來賓就座。"
 *      -> ["歡迎光臨！", "今天的主題演講即將開始。", "請各位來賓就座。"]
 *    - 英文範例："Hello world! The presentation is about to start. Please take a seat."
 *      -> ["Hello world!", "The presentation is about to start.", "Please take a seat."]
 *
 * 2. MixedPause (混合停頓切片 - 預設)
 *    - 說明：除了強停頓符號外，另外支援「英文半形逗號（後面接大寫字母）」的邊界切斷，適合保留中文短句，同時切分英文獨立子句。
 *    - 中文範例："今天的天氣很好，但是下午可能會下雨。"
 *      -> ["今天的天氣很好，但是下午可能會下雨。"] (中文逗號不切斷)
 *    - 英文範例："The project is completed, But some bugs remain. Also, We need to test it."
 *      -> ["The project is completed,", "But some bugs remain.", "Also,", "We need to test it."]
 *
 * 3. FinePause (精細停頓切片)
 *    - 說明：最細緻的切分模式。包含以上所有符號，且連同中英文的短停頓（， 、 ： , :) 都會全面切斷。
 *    - 中文範例："清單包含：蘋果、香蕉，以及橘子。"
 *      -> ["清單包含：", "蘋果、", "香蕉，", "以及橘子。"]
 *    - 英文範例："Requirements: Apple, banana, and orange."
 *      -> ["Requirements:", "Apple,", "banana,", "and orange."]
 */

#include <QString>
#include <vector>

namespace MaidWhisper::Parser
{
enum class SegmentationLevel
{
    StrongPause,
    MixedPause,
    FinePause,
};

class TextSegmenter final
{
public:
    // === Segmentation ===
    static std::vector<QString> Split(const QString& Text, SegmentationLevel Level = SegmentationLevel::MixedPause);
    static std::vector<QString> SplitByStrongPause(const QString& Text);

private:
    // === Character Classification ===
    static bool bShouldSplitAt(const QString& Text, qsizetype Index, SegmentationLevel Level);
    static bool bIsStrongPause(const QChar Character);
    static bool bIsMixedCommaBoundary(const QString& Text, qsizetype Index);
    static bool bIsFinePause(const QChar Character);
    static bool bIsLineBreak(const QChar Character);
    static bool bIsRightQuote(const QChar Character);
    static bool bIsOpeningBracket(const QChar Character);
    static bool bIsClosingBracket(const QChar Character);
    static bool bIsMatchingBracketPair(const QChar OpeningBracket, const QChar ClosingBracket);
    static bool bCloseBracketStack(std::vector<QChar>& BracketStack, const QChar ClosingBracket);
    static bool bIsSentenceSuffix(const QChar Character);
    static bool bIsSymbolOnlySegment(const QString& Segment);
    static bool bIsDecorativeSeparatorSegment(const QString& Segment);
    static std::vector<QString> NormalizeSegments(const std::vector<QString>& Segments);
};
}
