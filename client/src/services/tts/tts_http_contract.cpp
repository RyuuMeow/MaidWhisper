#include "services/tts/tts_http_contract.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

namespace MaidWhisper::Services
{
namespace
{
QString ReadString(const QJsonObject& Object, const QString& Key)
{
    return Object.value(Key).toString();
}

qint64 ReadInt64(const QJsonObject& Object, const QString& Key)
{
    const double Number = Object.value(Key).toDouble(0.0);
    return static_cast<qint64>(Number);
}

QString BuildFailureMessage(const QJsonObject& Object)
{
    const QString Message = ReadString(Object, QStringLiteral("message")).trimmed();
    return Message.isEmpty() ? QStringLiteral("TTS response reported failure.") : Message;
}
}

QJsonObject TtsHttpContract::BuildSegmentRequestObject(const Domain::TtsSegmentRequest& Request)
{
    QJsonObject Root;
    Root.insert(QStringLiteral("contractVersion"), 1);
    Root.insert(QStringLiteral("requestId"), Request.RequestId);
    Root.insert(QStringLiteral("sessionId"), Request.Segment.SessionId);
    Root.insert(QStringLiteral("segmentId"), Request.Segment.SegmentId);
    Root.insert(QStringLiteral("queueToken"), Request.QueueToken);
    Root.insert(QStringLiteral("segment"), BuildSegmentObject(Request.Segment));
    Root.insert(QStringLiteral("synthesis"), BuildSynthesisOptionsObject(Request.Options));
    return Root;
}

QByteArray TtsHttpContract::BuildSegmentRequestJson(const Domain::TtsSegmentRequest& Request, bool bIndented)
{
    const QJsonDocument Document(BuildSegmentRequestObject(Request));
    return Document.toJson(bIndented ? QJsonDocument::Indented : QJsonDocument::Compact);
}

QJsonObject TtsHttpContract::BuildModelValidationRequestObject(
    const Domain::TtsSynthesisOptions& Options,
    const QString& RequestId)
{
    QJsonObject Root;
    Root.insert(QStringLiteral("contractVersion"), 1);
    Root.insert(QStringLiteral("requestId"), RequestId);
    Root.insert(QStringLiteral("synthesis"), BuildSynthesisOptionsObject(Options));
    return Root;
}

QByteArray TtsHttpContract::BuildModelValidationRequestJson(
    const Domain::TtsSynthesisOptions& Options,
    const QString& RequestId,
    bool bIndented)
{
    const QJsonDocument Document(BuildModelValidationRequestObject(Options, RequestId));
    return Document.toJson(bIndented ? QJsonDocument::Indented : QJsonDocument::Compact);
}

bool TtsHttpContract::bTryParseSegmentAudio(const QByteArray& JsonBytes, Domain::SegmentAudio* OutAudio, QString* OutErrorMessage)
{
    if (OutAudio == nullptr)
    {
        if (OutErrorMessage != nullptr)
        {
            *OutErrorMessage = QStringLiteral("Output audio pointer is null.");
        }
        return false;
    }

    QJsonParseError ParseError;
    const QJsonDocument Document = QJsonDocument::fromJson(JsonBytes, &ParseError);
    if (ParseError.error != QJsonParseError::NoError || !Document.isObject())
    {
        if (OutErrorMessage != nullptr)
        {
            *OutErrorMessage = QStringLiteral("Invalid TTS response JSON: %1").arg(ParseError.errorString());
        }
        return false;
    }

    const QJsonObject Root = Document.object();
    const bool bSucceeded = Root.value(QStringLiteral("success")).toBool(true);
    if (!bSucceeded)
    {
        if (OutErrorMessage != nullptr)
        {
            *OutErrorMessage = BuildFailureMessage(Root);
        }
        return false;
    }

    Domain::SegmentAudio Audio;
    Audio.SessionId  = ReadString(Root, QStringLiteral("sessionId"));
    Audio.SegmentId  = ReadString(Root, QStringLiteral("segmentId"));
    Audio.AudioPath  = ReadString(Root, QStringLiteral("audioPath"));
    Audio.DurationMs = ReadInt64(Root, QStringLiteral("durationMs"));

    if (Audio.SessionId.isEmpty() || Audio.SegmentId.isEmpty())
    {
        if (OutErrorMessage != nullptr)
        {
            *OutErrorMessage = QStringLiteral("TTS response is missing sessionId or segmentId.");
        }
        return false;
    }

    if (Audio.AudioPath.trimmed().isEmpty())
    {
        if (OutErrorMessage != nullptr)
        {
            *OutErrorMessage = QStringLiteral("TTS response is missing audioPath.");
        }
        return false;
    }

    *OutAudio = Audio;
    return true;
}

QJsonObject TtsHttpContract::BuildSegmentObject(const Domain::ReadingSegment& Segment)
{
    QJsonObject Object;
    Object.insert(QStringLiteral("sessionId"), Segment.SessionId);
    Object.insert(QStringLiteral("segmentId"), Segment.SegmentId);
    Object.insert(QStringLiteral("index"), Segment.Index);
    Object.insert(QStringLiteral("text"), Segment.Text);
    return Object;
}

QJsonObject TtsHttpContract::BuildSynthesisOptionsObject(const Domain::TtsSynthesisOptions& Options)
{
    QJsonObject Object;
    Object.insert(QStringLiteral("backendApiUrl"), Options.BackendApiUrl);
    Object.insert(QStringLiteral("characterId"), Options.CharacterId);
    Object.insert(QStringLiteral("characterDisplayName"), Options.CharacterDisplayName);
    Object.insert(QStringLiteral("languageCode"), Options.LanguageCode);
    Object.insert(QStringLiteral("toneId"), Options.ToneId);
    Object.insert(QStringLiteral("toneDisplayName"), Options.ToneDisplayName);
    Object.insert(QStringLiteral("pthModelPath"), Options.PthModelPath);
    Object.insert(QStringLiteral("ckptModelPath"), Options.CkptModelPath);
    Object.insert(QStringLiteral("referenceAudioPath"), Options.ReferenceAudioPath);
    Object.insert(QStringLiteral("referenceText"), Options.ReferenceText);
    Object.insert(QStringLiteral("splitMode"), Options.SplitMode);
    Object.insert(QStringLiteral("synthesisRate"), Options.SynthesisRate);
    Object.insert(QStringLiteral("temperature"), Options.Temperature);
    return Object;
}
}
