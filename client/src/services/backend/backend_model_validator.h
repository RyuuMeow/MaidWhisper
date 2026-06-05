#pragma once

#include "domain/tts/tts_request.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkReply;

namespace MaidWhisper::Services
{
class BackendModelValidator final : public QObject
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit BackendModelValidator(QObject* Parent = nullptr);

    // === Requests ===
    int Validate(const Domain::TtsSynthesisOptions& Options);

signals:
    void ModelValidationCompleted(
        int RequestId,
        bool bSucceeded,
        const QString& BackendApiUrl,
        int HttpStatusCode,
        const QString& Message);

private:
    // === Network ===
    static QString NormalizeBackendApiUrl(const QString& BackendApiUrl);
    static QUrl BuildModelValidationEndpoint(const QString& BackendApiUrl);
    static QString BuildResponseMessage(const QByteArray& ResponseBody, const QString& FallbackMessage);
    void HandleValidationReply(QNetworkReply* Reply, const QString& BackendApiUrl, int RequestId);

    // === State ===
    QNetworkAccessManager NetworkManager;
    int                   NextRequestId = 0;
};
}
