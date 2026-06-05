#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QMap>
#include <QString>
#include <QStringList>

#include <vector>

class QNetworkReply;
class QNetworkRequest;
class QUrl;

namespace MaidWhisper::Services
{
struct LlmProviderRequestHeaders
{
    QString                ApiKeyHeaderName;
    QString                ApiKeyHeaderValuePrefix;
    QMap<QString, QString> StaticHeaders;
    bool                   bApiKeyRequired = false;
};

struct LlmProviderPreset
{
    QString                   Id;
    QString                   Label;
    QString                   EndpointUrl;
    QString                   ModelsEndpointPath;
    QString                   DefaultModel;
    QStringList               Models;
    LlmProviderRequestHeaders RequestHeaders;
    QJsonObject               ChatCompletionsBodyPatch;
    int                       MinimumTextPreprocessTimeoutMs = 0;
};

struct LlmProviderModelDiscoveryResult
{
    int         RequestId = 0;
    QString     ProviderId;
    QString     EndpointUrl;
    QStringList Models;
    QString     Message;
    int         HttpStatusCode = 0;
    bool        bSucceeded     = false;
    bool        bCancelled     = false;
    bool        bTimedOut      = false;
};

class LlmProviderRepository final : public QObject
{
    Q_OBJECT

public:
    explicit LlmProviderRepository(QObject* Parent = nullptr);
    ~LlmProviderRepository() override;

    static std::vector<LlmProviderPreset> LoadProviderPresets(
        const QString& ProvidersResourcePath = QString());
    static LlmProviderPreset ResolveProviderPreset(const QString& ProviderId);
    static LlmProviderRequestHeaders ResolveRequestHeaders(const QString& ProviderId);
    static QString ValidateApiKey(
        const LlmProviderRequestHeaders& RequestHeaders,
        const QString& ApiKey);
    static void ApplyRequestHeaders(
        QNetworkRequest& Request,
        const LlmProviderRequestHeaders& RequestHeaders,
        const QString& ApiKey);
    int DiscoverModels(
        const QString& ProviderId,
        const QString& EndpointUrl,
        const QString& ModelsEndpointPath,
        const QString& ApiKey,
        int TimeoutMs = 5000);
    void CancelAllDiscoveries();

signals:
    void ModelDiscoveryCompleted(const MaidWhisper::Services::LlmProviderModelDiscoveryResult& Result);

private:
    struct PendingReply
    {
        int     RequestId = 0;
        QString ProviderId;
        QString EndpointUrl;
        bool    bCancelled = false;
        bool    bTimedOut  = false;
    };

    static QString NormalizeEndpointUrl(const QString& EndpointUrl);
    static QUrl BuildModelsEndpoint(const QString& EndpointUrl, const QString& ModelsEndpointPath);
    static QStringList ParseModelIds(const QByteArray& ResponseBody);
    static QString BuildResponseMessage(const QByteArray& ResponseBody, const QString& FallbackMessage);
    void CompleteWithoutRequest(const LlmProviderModelDiscoveryResult& Result);
    void HandleReply(QNetworkReply* Reply);

    QNetworkAccessManager              NetworkManager;
    QHash<QNetworkReply*, PendingReply> PendingReplies;
    int                                NextRequestId = 0;
};
}
