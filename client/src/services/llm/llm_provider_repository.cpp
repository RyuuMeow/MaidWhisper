#include "services/llm/llm_provider_repository.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScopeGuard>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <cstddef>

namespace MaidWhisper::Services
{
namespace
{
constexpr char DefaultProvidersResourcePath[] = ":/llm/providers.json";
constexpr char DefaultModelsEndpointPath[]    = "/models";
constexpr int  DefaultTimeoutMs               = 5000;
constexpr int  MinimumTimeoutMs               = 1000;
constexpr int  MaximumTimeoutMs               = 120000;

QString ReadString(const QJsonObject& Object, const QString& Key)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isString() ? Value.toString() : QString();
}

bool ReadBool(const QJsonObject& Object, const QString& Key, bool bFallback)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isBool() ? Value.toBool() : bFallback;
}

int ReadInt(const QJsonObject& Object, const QString& Key, int Fallback)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isDouble() ? Value.toInt() : Fallback;
}

QStringList ReadStringList(const QJsonObject& Object, const QString& Key)
{
    QStringList Values;
    const QJsonArray Array = Object.value(Key).toArray();
    for (const QJsonValue& Value : Array)
    {
        if (Value.isString() && !Value.toString().trimmed().isEmpty())
        {
            Values.push_back(Value.toString().trimmed());
        }
    }

    Values.removeDuplicates();
    return Values;
}

LlmProviderRequestHeaders BuildBearerRequestHeaders(bool bApiKeyRequired)
{
    LlmProviderRequestHeaders RequestHeaders;
    RequestHeaders.ApiKeyHeaderName        = QStringLiteral("Authorization");
    RequestHeaders.ApiKeyHeaderValuePrefix = QStringLiteral("Bearer ");
    RequestHeaders.bApiKeyRequired         = bApiKeyRequired;
    return RequestHeaders;
}

LlmProviderRequestHeaders ReadRequestHeaders(const QJsonObject& Object)
{
    const QJsonObject AuthObject = Object.value(QStringLiteral("auth")).toObject();
    LlmProviderRequestHeaders RequestHeaders;
    RequestHeaders.ApiKeyHeaderName        = ReadString(AuthObject, QStringLiteral("header")).trimmed();
    RequestHeaders.ApiKeyHeaderValuePrefix = ReadString(AuthObject, QStringLiteral("prefix"));
    RequestHeaders.bApiKeyRequired         = ReadBool(AuthObject, QStringLiteral("required"), false);

    const QJsonObject HeadersObject = Object.value(QStringLiteral("headers")).toObject();
    for (const QString& HeaderName : HeadersObject.keys())
    {
        const QString HeaderValue = ReadString(HeadersObject, HeaderName);
        if (!HeaderName.trimmed().isEmpty() && !HeaderValue.isEmpty())
        {
            RequestHeaders.StaticHeaders.insert(HeaderName.trimmed(), HeaderValue);
        }
    }

    return RequestHeaders;
}

std::vector<LlmProviderPreset> BuildFallbackPresets()
{
    return {
        {
            QStringLiteral("openai-compatible"),
            QStringLiteral("OpenAI-compatible"),
            QString(),
            QString::fromLatin1(DefaultModelsEndpointPath),
            QString(),
            {},
            BuildBearerRequestHeaders(false),
            {},
            0
        },
        {
            QStringLiteral("lm-studio"),
            QStringLiteral("LM Studio"),
            QStringLiteral("http://127.0.0.1:1234/v1"),
            QString::fromLatin1(DefaultModelsEndpointPath),
            QStringLiteral("local-model"),
            { QStringLiteral("local-model") },
            BuildBearerRequestHeaders(false),
            {},
            0
        },
        {
            QStringLiteral("openai"),
            QStringLiteral("OpenAI"),
            QStringLiteral("https://api.openai.com/v1"),
            QString::fromLatin1(DefaultModelsEndpointPath),
            QStringLiteral("gpt-4.1-mini"),
            { QStringLiteral("gpt-4.1-mini") },
            BuildBearerRequestHeaders(true),
            {},
            30000
        }
    };
}
}

LlmProviderRepository::LlmProviderRepository(QObject* Parent)
    : QObject(Parent)
{
}

LlmProviderRepository::~LlmProviderRepository()
{
    CancelAllDiscoveries();
}

std::vector<LlmProviderPreset> LlmProviderRepository::LoadProviderPresets(const QString& ProvidersResourcePath)
{
    std::vector<LlmProviderPreset> Presets;
    QFile File(ProvidersResourcePath.isEmpty()
        ? QString::fromLatin1(DefaultProvidersResourcePath)
        : ProvidersResourcePath);
    if (!File.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return BuildFallbackPresets();
    }

    const QJsonDocument Document = QJsonDocument::fromJson(File.readAll());
    if (!Document.isObject())
    {
        return BuildFallbackPresets();
    }

    const QJsonArray Providers = Document.object().value(QStringLiteral("providers")).toArray();
    Presets.reserve(static_cast<std::size_t>(Providers.size()));
    for (const QJsonValue& ProviderValue : Providers)
    {
        if (!ProviderValue.isObject())
        {
            continue;
        }

        const QJsonObject Object = ProviderValue.toObject();
        LlmProviderPreset Preset;
        Preset.Id                 = ReadString(Object, QStringLiteral("id")).trimmed();
        Preset.Label              = ReadString(Object, QStringLiteral("label")).trimmed();
        Preset.EndpointUrl        = ReadString(Object, QStringLiteral("endpointUrl")).trimmed();
        Preset.ModelsEndpointPath = ReadString(Object, QStringLiteral("modelsEndpointPath")).trimmed();
        Preset.DefaultModel       = ReadString(Object, QStringLiteral("defaultModel")).trimmed();
        Preset.Models             = ReadStringList(Object, QStringLiteral("models"));
        Preset.RequestHeaders     = ReadRequestHeaders(Object);
        Preset.ChatCompletionsBodyPatch = Object.value(QStringLiteral("chatCompletionsBodyPatch")).toObject();
        Preset.MinimumTextPreprocessTimeoutMs = ReadInt(
            Object,
            QStringLiteral("minimumTextPreprocessTimeoutMs"),
            0);
        if (Preset.ModelsEndpointPath.isEmpty())
        {
            Preset.ModelsEndpointPath = QString::fromLatin1(DefaultModelsEndpointPath);
        }
        if (Preset.Label.isEmpty())
        {
            Preset.Label = Preset.Id;
        }
        if (!Preset.Id.isEmpty())
        {
            Presets.push_back(Preset);
        }
    }

    return Presets.empty() ? BuildFallbackPresets() : Presets;
}

LlmProviderPreset LlmProviderRepository::ResolveProviderPreset(const QString& ProviderId)
{
    const std::vector<LlmProviderPreset> Presets = LoadProviderPresets();
    for (const LlmProviderPreset& Preset : Presets)
    {
        if (Preset.Id == ProviderId)
        {
            return Preset;
        }
    }

    LlmProviderPreset Preset;
    Preset.Id             = ProviderId;
    Preset.RequestHeaders = BuildBearerRequestHeaders(false);
    return Preset;
}

LlmProviderRequestHeaders LlmProviderRepository::ResolveRequestHeaders(const QString& ProviderId)
{
    return ResolveProviderPreset(ProviderId).RequestHeaders;
}

QString LlmProviderRepository::ValidateApiKey(
    const LlmProviderRequestHeaders& RequestHeaders,
    const QString& ApiKey)
{
    if (RequestHeaders.bApiKeyRequired && ApiKey.trimmed().isEmpty())
    {
        return QStringLiteral("API key is required for this provider.");
    }

    return QString();
}

void LlmProviderRepository::ApplyRequestHeaders(
    QNetworkRequest& Request,
    const LlmProviderRequestHeaders& RequestHeaders,
    const QString& ApiKey)
{
    for (auto HeaderIt = RequestHeaders.StaticHeaders.constBegin();
         HeaderIt != RequestHeaders.StaticHeaders.constEnd();
         ++HeaderIt)
    {
        Request.setRawHeader(HeaderIt.key().toUtf8(), HeaderIt.value().toUtf8());
    }

    const QString NormalizedApiKey = ApiKey.trimmed();
    if (!RequestHeaders.ApiKeyHeaderName.isEmpty() && !NormalizedApiKey.isEmpty())
    {
        Request.setRawHeader(
            RequestHeaders.ApiKeyHeaderName.toUtf8(),
            (RequestHeaders.ApiKeyHeaderValuePrefix + NormalizedApiKey).toUtf8());
    }
}

int LlmProviderRepository::DiscoverModels(
    const QString& ProviderId,
    const QString& EndpointUrl,
    const QString& ModelsEndpointPath,
    const QString& ApiKey,
    int TimeoutMs)
{
    const int RequestId = ++NextRequestId;
    const QUrl Endpoint = BuildModelsEndpoint(EndpointUrl, ModelsEndpointPath);
    if (!Endpoint.isValid()
        || (Endpoint.scheme() != QStringLiteral("http") && Endpoint.scheme() != QStringLiteral("https"))
        || Endpoint.host().isEmpty())
    {
        LlmProviderModelDiscoveryResult Result;
        Result.RequestId   = RequestId;
        Result.ProviderId  = ProviderId;
        Result.EndpointUrl = EndpointUrl;
        Result.Message     = QStringLiteral("LLM endpoint URL is missing or invalid.");
        CompleteWithoutRequest(Result);
        return RequestId;
    }

    const LlmProviderRequestHeaders RequestHeaders = ResolveRequestHeaders(ProviderId);
    const QString ApiKeyError = ValidateApiKey(RequestHeaders, ApiKey);
    if (!ApiKeyError.isEmpty())
    {
        LlmProviderModelDiscoveryResult Result;
        Result.RequestId   = RequestId;
        Result.ProviderId  = ProviderId;
        Result.EndpointUrl = EndpointUrl;
        Result.Message     = ApiKeyError;
        CompleteWithoutRequest(Result);
        return RequestId;
    }

    QNetworkRequest Request(Endpoint);
    Request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    ApplyRequestHeaders(Request, RequestHeaders, ApiKey);

    QNetworkReply* Reply = NetworkManager.get(Request);
    PendingReplies.insert(Reply, PendingReply {
        RequestId,
        ProviderId,
        NormalizeEndpointUrl(EndpointUrl)
    });

    const int EffectiveTimeoutMs = std::clamp(
        TimeoutMs > 0 ? TimeoutMs : DefaultTimeoutMs,
        MinimumTimeoutMs,
        MaximumTimeoutMs);
    QTimer::singleShot(EffectiveTimeoutMs, Reply, [this, Reply]()
    {
        auto It = PendingReplies.find(Reply);
        if (It == PendingReplies.end() || !Reply->isRunning())
        {
            return;
        }

        It->bTimedOut = true;
        Reply->abort();
    });

    connect(Reply, &QNetworkReply::finished, this, [this, Reply]()
    {
        HandleReply(Reply);
    });

    return RequestId;
}

void LlmProviderRepository::CancelAllDiscoveries()
{
    const QList<QNetworkReply*> RepliesToAbort = PendingReplies.keys();
    for (QNetworkReply* Reply : RepliesToAbort)
    {
        auto It = PendingReplies.find(Reply);
        if (It != PendingReplies.end())
        {
            It->bCancelled = true;
        }
    }

    for (QNetworkReply* Reply : RepliesToAbort)
    {
        if (Reply->isRunning())
        {
            Reply->abort();
        }
    }
}

QString LlmProviderRepository::NormalizeEndpointUrl(const QString& EndpointUrl)
{
    QString NormalizedEndpointUrl = EndpointUrl.trimmed();
    while (NormalizedEndpointUrl.endsWith(QLatin1Char('/')))
    {
        NormalizedEndpointUrl.chop(1);
    }

    return NormalizedEndpointUrl;
}

QUrl LlmProviderRepository::BuildModelsEndpoint(const QString& EndpointUrl, const QString& ModelsEndpointPath)
{
    const QString NormalizedEndpointUrl = NormalizeEndpointUrl(EndpointUrl);
    QString NormalizedModelsEndpointPath = ModelsEndpointPath.trimmed();
    if (NormalizedModelsEndpointPath.isEmpty())
    {
        NormalizedModelsEndpointPath = QString::fromLatin1(DefaultModelsEndpointPath);
    }

    const QUrl AbsoluteModelsEndpoint(NormalizedModelsEndpointPath);
    if (AbsoluteModelsEndpoint.isValid() && !AbsoluteModelsEndpoint.scheme().isEmpty())
    {
        return AbsoluteModelsEndpoint;
    }

    if (!NormalizedModelsEndpointPath.startsWith(QLatin1Char('/')))
    {
        NormalizedModelsEndpointPath.prepend(QLatin1Char('/'));
    }
    if (NormalizedEndpointUrl.endsWith(NormalizedModelsEndpointPath))
    {
        return QUrl(NormalizedEndpointUrl);
    }

    return QUrl(NormalizedEndpointUrl + NormalizedModelsEndpointPath);
}

QStringList LlmProviderRepository::ParseModelIds(const QByteArray& ResponseBody)
{
    QStringList Models;
    const QJsonDocument Document = QJsonDocument::fromJson(ResponseBody);
    if (!Document.isObject())
    {
        return Models;
    }

    const QJsonObject Root = Document.object();
    QJsonArray ModelArray = Root.value(QStringLiteral("data")).toArray();
    if (ModelArray.isEmpty())
    {
        ModelArray = Root.value(QStringLiteral("models")).toArray();
    }

    for (const QJsonValue& ModelValue : ModelArray)
    {
        QString ModelId;
        if (ModelValue.isString())
        {
            ModelId = ModelValue.toString().trimmed();
        }
        else if (ModelValue.isObject())
        {
            ModelId = ModelValue.toObject().value(QStringLiteral("id")).toString().trimmed();
        }

        if (!ModelId.isEmpty())
        {
            Models.push_back(ModelId);
        }
    }

    Models.removeDuplicates();
    Models.sort(Qt::CaseInsensitive);
    return Models;
}

QString LlmProviderRepository::BuildResponseMessage(const QByteArray& ResponseBody, const QString& FallbackMessage)
{
    const QJsonDocument Document = QJsonDocument::fromJson(ResponseBody);
    if (!Document.isObject())
    {
        return FallbackMessage;
    }

    const QJsonObject Root = Document.object();
    const QJsonValue ErrorValue = Root.value(QStringLiteral("error"));
    if (ErrorValue.isObject())
    {
        const QString Message = ErrorValue.toObject().value(QStringLiteral("message")).toString().trimmed();
        if (!Message.isEmpty())
        {
            return Message;
        }
    }

    const QString Message = Root.value(QStringLiteral("message")).toString().trimmed();
    return Message.isEmpty() ? FallbackMessage : Message;
}

void LlmProviderRepository::CompleteWithoutRequest(const LlmProviderModelDiscoveryResult& Result)
{
    QTimer::singleShot(0, this, [this, Result]()
    {
        emit ModelDiscoveryCompleted(Result);
    });
}

void LlmProviderRepository::HandleReply(QNetworkReply* Reply)
{
    const auto DeleteReply = qScopeGuard([Reply]()
    {
        Reply->deleteLater();
    });

    auto PendingIt = PendingReplies.find(Reply);
    if (PendingIt == PendingReplies.end())
    {
        return;
    }

    const PendingReply Pending = PendingIt.value();
    PendingReplies.erase(PendingIt);

    LlmProviderModelDiscoveryResult Result;
    Result.RequestId      = Pending.RequestId;
    Result.ProviderId     = Pending.ProviderId;
    Result.EndpointUrl    = Pending.EndpointUrl;
    Result.HttpStatusCode = Reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    Result.bCancelled     = Pending.bCancelled;
    Result.bTimedOut      = Pending.bTimedOut;

    const QByteArray ResponseBody = Reply->readAll();
    if (Pending.bCancelled)
    {
        Result.Message = QStringLiteral("LLM model discovery was cancelled.");
        emit ModelDiscoveryCompleted(Result);
        return;
    }
    if (Pending.bTimedOut)
    {
        Result.Message = QStringLiteral("LLM model discovery timed out.");
        emit ModelDiscoveryCompleted(Result);
        return;
    }
    if (Reply->error() != QNetworkReply::NoError)
    {
        Result.Message = BuildResponseMessage(ResponseBody, Reply->errorString());
        emit ModelDiscoveryCompleted(Result);
        return;
    }
    if (Result.HttpStatusCode < 200 || Result.HttpStatusCode >= 300)
    {
        Result.Message = BuildResponseMessage(
            ResponseBody,
            QStringLiteral("LLM model discovery returned HTTP status %1.").arg(Result.HttpStatusCode));
        emit ModelDiscoveryCompleted(Result);
        return;
    }

    Result.Models = ParseModelIds(ResponseBody);
    if (Result.Models.isEmpty())
    {
        Result.Message = QStringLiteral("LLM model discovery response did not contain any models.");
        emit ModelDiscoveryCompleted(Result);
        return;
    }

    Result.bSucceeded = true;
    Result.Message = QStringLiteral("LLM model discovery completed.");
    emit ModelDiscoveryCompleted(Result);
}
}
