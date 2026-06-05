#include "services/tts/http_tts_client.h"

#include "services/tts/tts_http_contract.h"

#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScopeGuard>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QList>

namespace MaidWhisper::Services
{
namespace
{
constexpr char SegmentEndpointPath[]  = "/v1/tts/segments";
constexpr char CancelEndpointPath[]   = "/v1/tts/cancel";
constexpr int  SegmentTransferTimeoutMs = 240000;

QString BuildResponsePreview(const QByteArray& ResponseBody)
{
    constexpr qsizetype MaxPreviewLength = 240;

    QString Preview = QString::fromUtf8(ResponseBody.left(MaxPreviewLength)).simplified();
    if (ResponseBody.size() > MaxPreviewLength)
    {
        Preview += QStringLiteral("...");
    }

    return Preview;
}
}

HttpTtsClient::HttpTtsClient(QObject* Parent)
    : TtsClientInterface(Parent)
{
}

HttpTtsClient::~HttpTtsClient()
{
    CancelAll();
}

void HttpTtsClient::RequestSegment(const Domain::TtsSegmentRequest& Request)
{
    emit SegmentSynthesisStarted(Request.Segment.SessionId, Request.Segment.SegmentId);

    const QUrl Endpoint = BuildSegmentEndpoint(Request);
    QNetworkRequest NetworkRequest(Endpoint);
    NetworkRequest.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    NetworkRequest.setTransferTimeout(SegmentTransferTimeoutMs);

    const QByteArray Payload = TtsHttpContract::BuildSegmentRequestJson(Request);
    QNetworkReply* Reply     = NetworkManager.post(NetworkRequest, Payload);
    PendingReplies.insert(Reply, PendingTtsReply
    {
        Request.Segment.SessionId,
        Request.Segment.SegmentId,
        Request.RequestId,
        Endpoint,
        QDateTime::currentMSecsSinceEpoch()
    });
    emit DebugTrace(
        QStringLiteral("HTTP TTS request posted: segment=%1 index=%2 payload=%3 bytes pending=%4 url=%5")
            .arg(Request.Segment.SegmentId)
            .arg(Request.Segment.Index)
            .arg(Payload.size())
            .arg(PendingReplies.size())
            .arg(Endpoint.toString()),
        Request.RequestId);

    connect(Reply, &QNetworkReply::finished, this, [this, Reply, Request]()
    {
        HandleSegmentReply(Reply, Request);
    });
}

void HttpTtsClient::CancelSegment(const QString& SessionId, const QString& SegmentId)
{
    QVector<QNetworkReply*> RepliesToAbort;
    for (auto It = PendingReplies.cbegin(); It != PendingReplies.cend(); ++It)
    {
        if (It.value().SessionId == SessionId && It.value().SegmentId == SegmentId)
        {
            RepliesToAbort.push_back(It.key());
        }
    }

    for (QNetworkReply* Reply : RepliesToAbort)
    {
        const PendingTtsReply PendingReply = PendingReplies.value(Reply);
        emit DebugTrace(
            QStringLiteral("HTTP TTS request abort requested: segment=%1 pending=%2")
                .arg(PendingReply.SegmentId)
                .arg(PendingReplies.size()),
            PendingReply.RequestId);
        AbortReply(Reply);
    }
}

void HttpTtsClient::CancelSession(const QString& SessionId)
{
    QVector<QNetworkReply*> RepliesToAbort;
    for (auto It = PendingReplies.cbegin(); It != PendingReplies.cend(); ++It)
    {
        if (It.value().SessionId == SessionId)
        {
            RepliesToAbort.push_back(It.key());
        }
    }

    for (QNetworkReply* Reply : RepliesToAbort)
    {
        const PendingTtsReply PendingReply = PendingReplies.value(Reply);
        emit DebugTrace(
            QStringLiteral("HTTP TTS session abort requested: segment=%1 pending=%2")
                .arg(PendingReply.SegmentId)
                .arg(PendingReplies.size()),
            PendingReply.RequestId);
        AbortReply(Reply);
    }
}

void HttpTtsClient::CancelQueueToken(
    const QString& SessionId,
    const QString& QueueToken,
    const QString& BackendApiUrl)
{
    PostQueueTokenCancel(SessionId, QueueToken, BackendApiUrl);
}

void HttpTtsClient::CancelAll()
{
    const QList<QNetworkReply*> RepliesToAbort = PendingReplies.keys();
    for (QNetworkReply* Reply : RepliesToAbort)
    {
        const PendingTtsReply PendingReply = PendingReplies.value(Reply);
        emit DebugTrace(
            QStringLiteral("HTTP TTS abort-all requested: segment=%1 pending=%2")
                .arg(PendingReply.SegmentId)
                .arg(PendingReplies.size()),
            PendingReply.RequestId);
        AbortReply(Reply);
    }
}

QUrl HttpTtsClient::BuildSegmentEndpoint(const Domain::TtsSegmentRequest& Request) const
{
    QString BackendApiUrl = Request.Options.BackendApiUrl.trimmed();
    if (BackendApiUrl.endsWith(QLatin1Char('/')))
    {
        BackendApiUrl.chop(1);
    }

    return QUrl(BackendApiUrl + QString::fromLatin1(SegmentEndpointPath));
}

QUrl HttpTtsClient::BuildCancelEndpoint(const QString& BackendApiUrl) const
{
    QString NormalizedBackendApiUrl = BackendApiUrl.trimmed();
    if (NormalizedBackendApiUrl.endsWith(QLatin1Char('/')))
    {
        NormalizedBackendApiUrl.chop(1);
    }

    return QUrl(NormalizedBackendApiUrl + QString::fromLatin1(CancelEndpointPath));
}

void HttpTtsClient::PostQueueTokenCancel(
    const QString& SessionId,
    const QString& QueueToken,
    const QString& BackendApiUrl)
{
    if (SessionId.trimmed().isEmpty() || QueueToken.trimmed().isEmpty())
    {
        return;
    }

    const QUrl Endpoint = BuildCancelEndpoint(BackendApiUrl);
    QNetworkRequest NetworkRequest(Endpoint);
    NetworkRequest.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));

    QJsonObject Root;
    Root.insert(QStringLiteral("sessionId"), SessionId);
    Root.insert(QStringLiteral("queueToken"), QueueToken);

    QNetworkReply* Reply = NetworkManager.post(NetworkRequest, QJsonDocument(Root).toJson(QJsonDocument::Compact));
    emit DebugTrace(
        QStringLiteral("HTTP TTS queue-token cancel posted: session=%1 token=%2 url=%3")
            .arg(SessionId)
            .arg(QueueToken)
            .arg(Endpoint.toString()),
        SessionId);

    connect(Reply, &QNetworkReply::finished, this, [this, Reply, SessionId, QueueToken]()
    {
        const auto DeleteReply = qScopeGuard([Reply]()
        {
            Reply->deleteLater();
        });

        const int HttpStatusCode = Reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (Reply->error() != QNetworkReply::NoError)
        {
            emit DebugTrace(
                QStringLiteral("HTTP TTS queue-token cancel failed: session=%1 token=%2 status=%3 error=%4")
                    .arg(SessionId)
                    .arg(QueueToken)
                    .arg(HttpStatusCode)
                    .arg(Reply->errorString()),
                SessionId);
            return;
        }

        emit DebugTrace(
            QStringLiteral("HTTP TTS queue-token cancel completed: session=%1 token=%2 status=%3")
                .arg(SessionId)
                .arg(QueueToken)
                .arg(HttpStatusCode),
            SessionId);
    });
}

void HttpTtsClient::HandleSegmentReply(QNetworkReply* Reply, const Domain::TtsSegmentRequest& Request)
{
    const auto DeleteReply = qScopeGuard([Reply]()
    {
        Reply->deleteLater();
    });

    if (!PendingReplies.contains(Reply))
    {
        return;
    }

    const PendingTtsReply PendingReply = PendingReplies.value(Reply);
    PendingReplies.remove(Reply);

    const QByteArray ResponseBody = Reply->readAll();
    const int HttpStatusCode = Reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const qint64 ElapsedMs = PendingReply.StartedAtMs > 0
        ? QDateTime::currentMSecsSinceEpoch() - PendingReply.StartedAtMs
        : -1;
    if (Reply->error() != QNetworkReply::NoError)
    {
        const QString ResponsePreview = BuildResponsePreview(ResponseBody);
        const QString ErrorMessage = ResponsePreview.isEmpty()
            ? Reply->errorString()
            : QStringLiteral("%1. Response: %2").arg(Reply->errorString(), ResponsePreview);

        emit DebugTrace(
            QStringLiteral("HTTP TTS request failed: segment=%1 status=%2 error=%3 elapsed=%4 ms body=%5 bytes")
                .arg(Request.Segment.SegmentId)
                .arg(HttpStatusCode)
                .arg(Reply->errorString())
                .arg(ElapsedMs)
                .arg(ResponseBody.size()),
            Request.RequestId);
        emit SegmentSynthesisFailed(
            Request.Segment.SessionId,
            Request.Segment.SegmentId,
            QStringLiteral("HTTP TTS request failed (%1): %2").arg(HttpStatusCode).arg(ErrorMessage));
        return;
    }

    if (HttpStatusCode < 200 || HttpStatusCode >= 300)
    {
        const QString ResponsePreview = BuildResponsePreview(ResponseBody);
        emit DebugTrace(
            QStringLiteral("HTTP TTS request returned non-2xx: segment=%1 status=%2 elapsed=%3 ms body=%4 bytes")
                .arg(Request.Segment.SegmentId)
                .arg(HttpStatusCode)
                .arg(ElapsedMs)
                .arg(ResponseBody.size()),
            Request.RequestId);
        emit SegmentSynthesisFailed(
            Request.Segment.SessionId,
            Request.Segment.SegmentId,
            QStringLiteral("HTTP TTS request returned status %1: %2").arg(HttpStatusCode).arg(ResponsePreview));
        return;
    }

    Domain::SegmentAudio Audio;
    QString              ErrorMessage;
    if (!TtsHttpContract::bTryParseSegmentAudio(ResponseBody, &Audio, &ErrorMessage))
    {
        const QString ResponsePreview = BuildResponsePreview(ResponseBody);
        const QString FullErrorMessage = ResponsePreview.isEmpty()
            ? ErrorMessage
            : QStringLiteral("%1 Response: %2").arg(ErrorMessage, ResponsePreview);
        emit DebugTrace(
            QStringLiteral("HTTP TTS response parse failed: segment=%1 status=%2 elapsed=%3 ms body=%4 bytes")
                .arg(Request.Segment.SegmentId)
                .arg(HttpStatusCode)
                .arg(ElapsedMs)
                .arg(ResponseBody.size()),
            Request.RequestId);
        emit SegmentSynthesisFailed(Request.Segment.SessionId, Request.Segment.SegmentId, FullErrorMessage);
        return;
    }

    if (Audio.SessionId != Request.Segment.SessionId || Audio.SegmentId != Request.Segment.SegmentId)
    {
        emit DebugTrace(
            QStringLiteral("HTTP TTS response id mismatch: expected=%1/%2 got=%3/%4 elapsed=%5 ms")
                .arg(Request.Segment.SessionId, Request.Segment.SegmentId, Audio.SessionId, Audio.SegmentId)
                .arg(ElapsedMs),
            Request.RequestId);
        emit SegmentSynthesisFailed(
            Request.Segment.SessionId,
            Request.Segment.SegmentId,
            QStringLiteral("HTTP TTS response id mismatch: expected %1/%2, got %3/%4.")
                .arg(Request.Segment.SessionId, Request.Segment.SegmentId, Audio.SessionId, Audio.SegmentId));
        return;
    }

    Audio.SynthesisIdentity = Request.SynthesisIdentity;
    Audio.QueueToken        = Request.QueueToken;

    emit DebugTrace(
        QStringLiteral("HTTP TTS request completed: segment=%1 status=%2 elapsed=%3 ms audio=%4 duration=%5 ms pending=%6")
            .arg(Audio.SegmentId)
            .arg(HttpStatusCode)
            .arg(ElapsedMs)
            .arg(Audio.AudioPath)
            .arg(Audio.DurationMs)
            .arg(PendingReplies.size()),
        Request.RequestId);
    emit SegmentSynthesized(Audio);
}

void HttpTtsClient::AbortReply(QNetworkReply* Reply)
{
    if (Reply == nullptr || !PendingReplies.contains(Reply))
    {
        return;
    }

    const PendingTtsReply PendingReply = PendingReplies.value(Reply);
    PendingReplies.remove(Reply);
    emit DebugTrace(
        QStringLiteral("HTTP TTS reply aborted: segment=%1 pending=%2")
            .arg(PendingReply.SegmentId)
            .arg(PendingReplies.size()),
        PendingReply.RequestId);
    Reply->abort();
}
}
