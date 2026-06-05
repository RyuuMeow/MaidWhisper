#include "services/backend/backend_model_validator.h"

#include "services/tts/tts_http_contract.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScopeGuard>
#include <QTimer>

namespace MaidWhisper::Services
{
namespace
{
constexpr char ModelValidationEndpointPath[] = "/v1/models/validate";
constexpr int  ModelValidationTimeoutMs    = 5000;
}

BackendModelValidator::BackendModelValidator(QObject* Parent)
    : QObject(Parent)
{
}

int BackendModelValidator::Validate(const Domain::TtsSynthesisOptions& Options)
{
    const int RequestId = ++NextRequestId;
    const QString NormalizedBackendApiUrl = NormalizeBackendApiUrl(Options.BackendApiUrl);
    const QUrl Endpoint = BuildModelValidationEndpoint(NormalizedBackendApiUrl);
    const QString RequestContextId = QStringLiteral("model-validate-%1").arg(RequestId);

    QNetworkRequest Request(Endpoint);
    Request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));

    Domain::TtsSynthesisOptions RuntimeOptions = Options;
    RuntimeOptions.BackendApiUrl = NormalizedBackendApiUrl;
    const QByteArray Payload = TtsHttpContract::BuildModelValidationRequestJson(RuntimeOptions, RequestContextId);

    QNetworkReply* Reply = NetworkManager.post(Request, Payload);
    QTimer::singleShot(ModelValidationTimeoutMs, Reply, [Reply]()
    {
        if (Reply->isRunning())
        {
            Reply->abort();
        }
    });

    connect(Reply, &QNetworkReply::finished, this, [this, Reply, NormalizedBackendApiUrl, RequestId]()
    {
        HandleValidationReply(Reply, NormalizedBackendApiUrl, RequestId);
    });

    return RequestId;
}

QString BackendModelValidator::NormalizeBackendApiUrl(const QString& BackendApiUrl)
{
    QString NormalizedBackendApiUrl = BackendApiUrl.trimmed();
    if (NormalizedBackendApiUrl.endsWith(QLatin1Char('/')))
    {
        NormalizedBackendApiUrl.chop(1);
    }

    return NormalizedBackendApiUrl;
}

QUrl BackendModelValidator::BuildModelValidationEndpoint(const QString& BackendApiUrl)
{
    return QUrl(NormalizeBackendApiUrl(BackendApiUrl) + QString::fromLatin1(ModelValidationEndpointPath));
}

QString BackendModelValidator::BuildResponseMessage(const QByteArray& ResponseBody, const QString& FallbackMessage)
{
    const QJsonDocument Document = QJsonDocument::fromJson(ResponseBody);
    if (Document.isObject())
    {
        const QString Message = Document.object().value(QStringLiteral("message")).toString().trimmed();
        if (!Message.isEmpty())
        {
            return Message;
        }
    }

    return FallbackMessage;
}

void BackendModelValidator::HandleValidationReply(QNetworkReply* Reply, const QString& BackendApiUrl, int RequestId)
{
    const auto DeleteReply = qScopeGuard([Reply]()
    {
        Reply->deleteLater();
    });

    const QByteArray ResponseBody = Reply->readAll();
    const int HttpStatusCode = Reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (Reply->error() != QNetworkReply::NoError)
    {
        const QString Message = BuildResponseMessage(ResponseBody, Reply->errorString());
        emit ModelValidationCompleted(RequestId, false, BackendApiUrl, HttpStatusCode, Message);
        return;
    }

    if (HttpStatusCode < 200 || HttpStatusCode >= 300)
    {
        const QString Message = BuildResponseMessage(
            ResponseBody,
            QStringLiteral("HTTP status %1").arg(HttpStatusCode));
        emit ModelValidationCompleted(RequestId, false, BackendApiUrl, HttpStatusCode, Message);
        return;
    }

    const QString Message = BuildResponseMessage(ResponseBody, QStringLiteral("Model assets are valid."));
    emit ModelValidationCompleted(RequestId, true, BackendApiUrl, HttpStatusCode, Message);
}
}
