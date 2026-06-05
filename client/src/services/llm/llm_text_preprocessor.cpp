#include "services/llm/llm_text_preprocessor.h"

#include "services/llm/llm_provider_repository.h"
#include "services/llm/persona_creativity_repository.h"
#include "services/llm/prompt_repository.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScopeGuard>
#include <QTimer>

#include <algorithm>

namespace MaidWhisper::Services
{
namespace
{
constexpr char DefaultSystemPromptId[] = "reading_text_optimize";
constexpr char PersonaPromptId[]       = "reading_text_persona";
constexpr char TranslationPromptId[]   = "reading_text_translate";
constexpr char OutputContractPromptId[] = "reading_text_output_contract";
constexpr int  DefaultTimeoutMs        = 8000;
constexpr int  MinimumTimeoutMs        = 1000;
constexpr int  MaximumTimeoutMs        = 120000;

QString BuildTargetLanguageName(const QString& LanguageCode, const QString& ChinesePreference)
{
    if (LanguageCode == QStringLiteral("zh"))
    {
        return ChinesePreference == QStringLiteral("simplified")
            ? QStringLiteral("Simplified Chinese")
            : QStringLiteral("Traditional Chinese");
    }

    if (LanguageCode == QStringLiteral("en"))
    {
        return QStringLiteral("English");
    }

    if (LanguageCode == QStringLiteral("ja"))
    {
        return QStringLiteral("Japanese");
    }

    return LanguageCode.trimmed();
}

QString FillPromptPlaceholder(QString Prompt, const QString& Placeholder, const QString& Value)
{
    return Prompt.replace(QStringLiteral("{{%1}}").arg(Placeholder), Value);
}
}

LlmTextPreprocessor::LlmTextPreprocessor(QObject* Parent)
    : QObject(Parent)
{
}

LlmTextPreprocessor::~LlmTextPreprocessor()
{
    CancelAll();
}

int LlmTextPreprocessor::Preprocess(const LlmTextPreprocessRequest& Request)
{
    const int RequestId = ++NextRequestId;
    const QUrl Endpoint = BuildChatCompletionsEndpoint(Request.EndpointUrl);
    if (!Endpoint.isValid()
        || (Endpoint.scheme() != QStringLiteral("http") && Endpoint.scheme() != QStringLiteral("https"))
        || Endpoint.host().isEmpty())
    {
        CompleteWithoutRequest(RequestId, Request, QStringLiteral("LLM endpoint URL is missing or invalid."));
        return RequestId;
    }

    if (Request.ModelName.trimmed().isEmpty())
    {
        CompleteWithoutRequest(RequestId, Request, QStringLiteral("LLM model name is missing."));
        return RequestId;
    }

    if (Request.bTranslationEnabled && Request.TargetLanguageCode.trimmed().isEmpty())
    {
        CompleteWithoutRequest(RequestId, Request, QStringLiteral("AI translation target language is missing."));
        return RequestId;
    }

    if (BuildSystemPrompt(Request).trimmed().isEmpty())
    {
        CompleteWithoutRequest(RequestId, Request, QStringLiteral("LLM system prompt could not be loaded."));
        return RequestId;
    }

    const LlmProviderPreset ProviderPreset = LlmProviderRepository::ResolveProviderPreset(Request.ProviderId);
    const QString ApiKeyError = LlmProviderRepository::ValidateApiKey(ProviderPreset.RequestHeaders, Request.ApiKey);
    if (!ApiKeyError.isEmpty())
    {
        CompleteWithoutRequest(RequestId, Request, ApiKeyError);
        return RequestId;
    }

    QNetworkRequest NetworkRequest(Endpoint);
    NetworkRequest.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    LlmProviderRepository::ApplyRequestHeaders(NetworkRequest, ProviderPreset.RequestHeaders, Request.ApiKey);

    QNetworkReply* Reply = NetworkManager.post(
        NetworkRequest,
        BuildRequestJson(Request, ProviderPreset.ChatCompletionsBodyPatch));
    PendingReplies.insert(Reply, PendingReply { RequestId, Request });

    const int TimeoutMs = std::clamp(
        std::max(
            Request.TimeoutMs > 0 ? Request.TimeoutMs : DefaultTimeoutMs,
            ProviderPreset.MinimumTextPreprocessTimeoutMs),
        MinimumTimeoutMs,
        MaximumTimeoutMs);
    QTimer::singleShot(TimeoutMs, Reply, [this, Reply]()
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

void LlmTextPreprocessor::CancelAll()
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

QString LlmTextPreprocessor::NormalizeEndpointUrl(const QString& EndpointUrl)
{
    QString NormalizedEndpointUrl = EndpointUrl.trimmed();
    while (NormalizedEndpointUrl.endsWith(QLatin1Char('/')))
    {
        NormalizedEndpointUrl.chop(1);
    }

    return NormalizedEndpointUrl;
}

QUrl LlmTextPreprocessor::BuildChatCompletionsEndpoint(const QString& EndpointUrl)
{
    const QString NormalizedEndpointUrl = NormalizeEndpointUrl(EndpointUrl);
    if (NormalizedEndpointUrl.endsWith(QStringLiteral("/chat/completions")))
    {
        return QUrl(NormalizedEndpointUrl);
    }

    return QUrl(NormalizedEndpointUrl + QStringLiteral("/chat/completions"));
}

QString LlmTextPreprocessor::BuildSystemPrompt(const LlmTextPreprocessRequest& Request)
{
    const QString SystemPromptId = Request.SystemPromptId.trimmed().isEmpty()
        ? QString::fromLatin1(DefaultSystemPromptId)
        : Request.SystemPromptId.trimmed();
    QString Prompt = PromptRepository::LoadSystemPromptById(SystemPromptId).trimmed();

    if (Request.bTranslationEnabled)
    {
        QString TranslationPrompt = PromptRepository::LoadSystemPromptById(QString::fromLatin1(TranslationPromptId)).trimmed();
        if (TranslationPrompt.isEmpty())
        {
            return QString();
        }

        TranslationPrompt = FillPromptPlaceholder(
            TranslationPrompt,
            QStringLiteral("targetLanguage"),
            BuildTargetLanguageName(Request.TargetLanguageCode, Request.ChinesePreference));
        Prompt += QStringLiteral("\n\n") + TranslationPrompt;
    }

    if (Request.bPersonaEnabled)
    {
        QString PersonaPrompt = PromptRepository::LoadSystemPromptById(QString::fromLatin1(PersonaPromptId)).trimmed();
        if (PersonaPrompt.isEmpty())
        {
            return QString();
        }

        PersonaPrompt = FillPromptPlaceholder(PersonaPrompt, QStringLiteral("characterPersonality"), Request.Personality.trimmed());
        Prompt += QStringLiteral("\n\n") + PersonaPrompt;

        const PersonaCreativityLevel CreativityLevel =
            PersonaCreativityRepository::ResolveLevel(Request.PersonaCreativityLevel);
        const QString CreativityPrompt =
            PromptRepository::LoadSystemPromptById(CreativityLevel.SystemPromptId).trimmed();
        if (CreativityPrompt.isEmpty())
        {
            return QString();
        }

        Prompt += QStringLiteral("\n\n") + CreativityPrompt;
    }

    const QString OutputContractPrompt =
        PromptRepository::LoadSystemPromptById(QString::fromLatin1(OutputContractPromptId)).trimmed();
    if (OutputContractPrompt.isEmpty())
    {
        return QString();
    }

    Prompt += QStringLiteral("\n\n") + OutputContractPrompt;
    return Prompt;
}

QByteArray LlmTextPreprocessor::BuildRequestJson(
    const LlmTextPreprocessRequest& Request,
    const QJsonObject& BodyPatch)
{
    QJsonArray Messages;
    Messages.append(QJsonObject {
        { QStringLiteral("role"), QStringLiteral("system") },
        { QStringLiteral("content"), BuildSystemPrompt(Request) }
    });
    Messages.append(QJsonObject {
        { QStringLiteral("role"), QStringLiteral("user") },
        { QStringLiteral("content"), Request.OriginalText }
    });

    QJsonObject Root;
    Root.insert(QStringLiteral("model"), Request.ModelName.trimmed());
    Root.insert(QStringLiteral("messages"), Messages);
    Root.insert(QStringLiteral("stream"), false);
    const double Temperature = Request.bPersonaEnabled
        ? PersonaCreativityRepository::ResolveLevel(Request.PersonaCreativityLevel).Temperature
        : 0.2;
    Root.insert(QStringLiteral("temperature"), Temperature);
    for (auto PatchIt = BodyPatch.constBegin(); PatchIt != BodyPatch.constEnd(); ++PatchIt)
    {
        Root.insert(PatchIt.key(), PatchIt.value());
    }
    return QJsonDocument(Root).toJson(QJsonDocument::Compact);
}

QString LlmTextPreprocessor::ParseProcessedText(const QByteArray& ResponseBody)
{
    const QJsonDocument Document = QJsonDocument::fromJson(ResponseBody);
    if (!Document.isObject())
    {
        return QString();
    }

    const QJsonArray Choices = Document.object().value(QStringLiteral("choices")).toArray();
    if (Choices.isEmpty() || !Choices.first().isObject())
    {
        return QString();
    }

    return Choices.first().toObject()
        .value(QStringLiteral("message")).toObject()
        .value(QStringLiteral("content")).toString()
        .trimmed();
}

QString LlmTextPreprocessor::BuildResponseMessage(const QByteArray& ResponseBody, const QString& FallbackMessage)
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

void LlmTextPreprocessor::CompleteWithoutRequest(
    int RequestId,
    const LlmTextPreprocessRequest& Request,
    const QString& Message)
{
    QTimer::singleShot(0, this, [this, RequestId, Request, Message]()
    {
        LlmTextPreprocessResult Result;
        Result.RequestId    = RequestId;
        Result.OriginalText = Request.OriginalText;
        Result.Message      = Message;
        emit TextPreprocessCompleted(Result);
    });
}

void LlmTextPreprocessor::HandleReply(QNetworkReply* Reply)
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
    LlmTextPreprocessResult Result;
    Result.RequestId      = Pending.RequestId;
    Result.OriginalText   = Pending.Request.OriginalText;
    Result.HttpStatusCode = Reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    Result.bCancelled     = Pending.bCancelled;
    Result.bTimedOut      = Pending.bTimedOut;

    const QByteArray ResponseBody = Reply->readAll();
    if (Pending.bCancelled)
    {
        Result.Message = QStringLiteral("AI preprocessing was cancelled.");
        emit TextPreprocessCompleted(Result);
        return;
    }

    if (Pending.bTimedOut)
    {
        Result.Message = QStringLiteral("AI preprocessing timed out.");
        emit TextPreprocessCompleted(Result);
        return;
    }

    if (Reply->error() != QNetworkReply::NoError)
    {
        Result.Message = BuildResponseMessage(ResponseBody, Reply->errorString());
        emit TextPreprocessCompleted(Result);
        return;
    }

    if (Result.HttpStatusCode < 200 || Result.HttpStatusCode >= 300)
    {
        Result.Message = BuildResponseMessage(
            ResponseBody,
            QStringLiteral("LLM request returned HTTP status %1.").arg(Result.HttpStatusCode));
        emit TextPreprocessCompleted(Result);
        return;
    }

    Result.ProcessedText = ParseProcessedText(ResponseBody);
    if (Result.ProcessedText.isEmpty())
    {
        Result.Message = QStringLiteral("LLM response did not contain usable text.");
        emit TextPreprocessCompleted(Result);
        return;
    }

    Result.bSucceeded = true;
    Result.Message    = QStringLiteral("AI preprocessing completed.");
    emit TextPreprocessCompleted(Result);
}
}
