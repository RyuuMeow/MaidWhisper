#include "services/backend/backend_health_checker.h"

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
constexpr char HealthEndpointPath[]   = "/health";
constexpr int  HealthTimeoutMs        = 12000;
}

BackendHealthChecker::BackendHealthChecker(QObject* Parent)
    : QObject(Parent)
{
}

int BackendHealthChecker::Check(const QString& BackendApiUrl)
{
    emit BackendHealthStatusChanged(Domain::BackendAvailability::Checking);

    const int RequestId = ++NextRequestId;
    const QString NormalizedBackendApiUrl = NormalizeBackendApiUrl(BackendApiUrl);
    const QUrl HealthEndpoint             = BuildHealthEndpoint(NormalizedBackendApiUrl);
    QNetworkRequest Request(HealthEndpoint);
    Request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));

    QNetworkReply* Reply = NetworkManager.get(Request);
    QTimer::singleShot(HealthTimeoutMs, Reply, [Reply]()
    {
        if (Reply->isRunning())
        {
            Reply->abort();
        }
    });

    connect(Reply, &QNetworkReply::finished, this, [this, Reply, NormalizedBackendApiUrl, RequestId]()
    {
        HandleHealthReply(Reply, NormalizedBackendApiUrl, RequestId);
    });

    return RequestId;
}

QString BackendHealthChecker::NormalizeBackendApiUrl(const QString& BackendApiUrl)
{
    QString NormalizedBackendApiUrl = BackendApiUrl.trimmed();
    if (NormalizedBackendApiUrl.endsWith(QLatin1Char('/')))
    {
        NormalizedBackendApiUrl.chop(1);
    }

    return NormalizedBackendApiUrl;
}

QUrl BackendHealthChecker::BuildHealthEndpoint(const QString& BackendApiUrl)
{
    return QUrl(NormalizeBackendApiUrl(BackendApiUrl) + QString::fromLatin1(HealthEndpointPath));
}

void BackendHealthChecker::HandleHealthReply(QNetworkReply* Reply, const QString& BackendApiUrl, int RequestId)
{
    const auto DeleteReply = qScopeGuard([Reply]()
    {
        Reply->deleteLater();
    });

    Domain::BackendHealthResult Result;
    Result.BackendApiUrl   = BackendApiUrl;
    Result.HttpStatusCode  = Reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    Result.RequestId       = RequestId;
    Result.Status          = Domain::BackendAvailability::Unavailable;

    const QByteArray ResponseBody = Reply->readAll();
    const QJsonDocument Document  = QJsonDocument::fromJson(ResponseBody);
    if (Document.isObject())
    {
        const QJsonObject Object = Document.object();
        Result.Message = Object.value(QStringLiteral("message")).toString();

        if (Result.Message.isEmpty())
        {
            Result.Message = Object.value(QStringLiteral("status")).toString(QStringLiteral("ok"));
        }
    }

    if (Reply->error() != QNetworkReply::NoError)
    {
        if (Result.Message.isEmpty())
        {
            Result.Message = Reply->errorString();
        }

        emit BackendHealthStatusChanged(Result.Status);
        emit BackendHealthChecked(Result);
        return;
    }

    if (Result.HttpStatusCode < 200 || Result.HttpStatusCode >= 300)
    {
        if (Result.Message.isEmpty())
        {
            Result.Message = QStringLiteral("HTTP status %1").arg(Result.HttpStatusCode);
        }

        emit BackendHealthStatusChanged(Result.Status);
        emit BackendHealthChecked(Result);
        return;
    }

    if (Result.Message.isEmpty())
    {
        Result.Message = QStringLiteral("ok");
    }

    Result.Status = Domain::BackendAvailability::Available;
    emit BackendHealthStatusChanged(Result.Status);
    emit BackendHealthChecked(Result);
}
}
