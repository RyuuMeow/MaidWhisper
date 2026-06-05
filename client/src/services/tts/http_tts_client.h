#pragma once

#include "domain/tts/tts_request.h"
#include "services/tts/tts_client_interface.h"

#include <QHash>
#include <QNetworkAccessManager>
#include <QUrl>
#include <QString>

class QNetworkReply;

namespace MaidWhisper::Services
{
class HttpTtsClient final : public TtsClientInterface
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit HttpTtsClient(QObject* Parent = nullptr);
    ~HttpTtsClient() override;

    // === Requests ===
    void RequestSegment(const Domain::TtsSegmentRequest& Request) override;
    void CancelSegment(const QString& SessionId, const QString& SegmentId) override;
    void CancelSession(const QString& SessionId) override;
    void CancelQueueToken(
        const QString& SessionId,
        const QString& QueueToken,
        const QString& BackendApiUrl) override;
    void CancelAll() override;

private:
    struct PendingTtsReply
    {
        QString SessionId;
        QString SegmentId;
        QString RequestId;
        QUrl    Url;
        qint64  StartedAtMs = 0;
    };

    // === Network ===
    QUrl BuildSegmentEndpoint(const Domain::TtsSegmentRequest& Request) const;
    QUrl BuildCancelEndpoint(const QString& BackendApiUrl) const;
    void HandleSegmentReply(QNetworkReply* Reply, const Domain::TtsSegmentRequest& Request);
    void PostQueueTokenCancel(
        const QString& SessionId,
        const QString& QueueToken,
        const QString& BackendApiUrl);
    void AbortReply(QNetworkReply* Reply);

    // === State ===
    QNetworkAccessManager NetworkManager;
    QHash<QNetworkReply*, PendingTtsReply> PendingReplies;
};
}
