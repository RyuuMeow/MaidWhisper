#include "services/tts/mock_tts_client.h"

#include "services/tts/tts_http_contract.h"

#include <QDebug>
#include <QTimer>

namespace MaidWhisper::Services
{
MockTtsClient::MockTtsClient(QObject* Parent)
    : TtsClientInterface(Parent)
{
}

void MockTtsClient::RequestSegment(const Domain::TtsSegmentRequest& Request)
{
    const Domain::ReadingSegment Segment = Request.Segment;
    PendingRequestIds.insert(Request.RequestId);
    emit DebugTrace(
        QStringLiteral("Mock TTS request queued: segment=%1 index=%2 delay=%3 ms")
            .arg(Segment.SegmentId)
            .arg(Segment.Index)
            .arg(BuildDelayMs(Segment)),
        Request.RequestId);

    qDebug().noquote() << "Mock TTS request JSON:" << QString::fromUtf8(TtsHttpContract::BuildSegmentRequestJson(Request));

    emit SegmentSynthesisStarted(Segment.SessionId, Segment.SegmentId);

    QTimer::singleShot(BuildDelayMs(Segment), this, [this, Request]()
    {
        if (!PendingRequestIds.remove(Request.RequestId))
        {
            emit DebugTrace(
                QStringLiteral("Mock TTS request ignored after cancellation: segment=%1").arg(Request.Segment.SegmentId),
                Request.RequestId);
            return;
        }

        const Domain::ReadingSegment Segment = Request.Segment;

        Domain::SegmentAudio Audio;
        Audio.SessionId          = Segment.SessionId;
        Audio.SegmentId          = Segment.SegmentId;
        Audio.SynthesisIdentity  = Request.SynthesisIdentity;
        Audio.QueueToken         = Request.QueueToken;
        Audio.AudioPath          = QStringLiteral("mock-cache/%1.wav").arg(Segment.SegmentId);
        Audio.DurationMs         = 1200 + (Segment.Index * 250);

        emit DebugTrace(
            QStringLiteral("Mock TTS request completed: segment=%1 duration=%2 ms")
                .arg(Segment.SegmentId)
                .arg(Audio.DurationMs),
            Request.RequestId);
        emit SegmentSynthesized(Audio);
    });
}

void MockTtsClient::CancelSegment(const QString& SessionId, const QString& SegmentId)
{
    emit DebugTrace(
        QStringLiteral("Mock TTS cancel segment: session=%1 segment=%2").arg(SessionId, SegmentId),
        QStringLiteral("%1:%2").arg(SessionId, SegmentId));
    PendingRequestIds.remove(QStringLiteral("%1:%2").arg(SessionId, SegmentId));
}

void MockTtsClient::CancelSession(const QString& SessionId)
{
    const QString RequestPrefix = SessionId + QStringLiteral(":");
    for (auto It = PendingRequestIds.begin(); It != PendingRequestIds.end();)
    {
        if (It->startsWith(RequestPrefix))
        {
            emit DebugTrace(
                QStringLiteral("Mock TTS cancel session request: %1").arg(*It),
                *It);
            It = PendingRequestIds.erase(It);
            continue;
        }

        ++It;
    }
}

void MockTtsClient::CancelQueueToken(
    const QString& SessionId,
    const QString& QueueToken,
    const QString& BackendApiUrl)
{
    Q_UNUSED(BackendApiUrl);

    emit DebugTrace(
        QStringLiteral("Mock TTS cancel queue token: session=%1 token=%2").arg(SessionId, QueueToken),
        SessionId);
}

void MockTtsClient::CancelAll()
{
    emit DebugTrace(
        QStringLiteral("Mock TTS cancel all: pending=%1").arg(PendingRequestIds.size()),
        QString());
    PendingRequestIds.clear();
}

int MockTtsClient::BuildDelayMs(const Domain::ReadingSegment& Segment)
{
    return 120 + (Segment.Index * 80);
}
}
