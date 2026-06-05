#pragma once

#include <QByteArray>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkReply;
class QJsonObject;

namespace MaidWhisper::Services
{
struct LlmTextPreprocessRequest
{
    QString ProviderId;
    QString EndpointUrl;
    QString ModelName;
    QString ApiKey;
    QString SystemPromptId;
    QString OriginalText;
    QString Personality;
    QString TargetLanguageCode;
    QString ChinesePreference;
    bool    bPersonaEnabled     = false;
    int     PersonaCreativityLevel = 1;
    bool    bTranslationEnabled = false;
    int     TimeoutMs           = 8000;
};

struct LlmTextPreprocessResult
{
    int     RequestId = 0;
    QString OriginalText;
    QString ProcessedText;
    QString Message;
    int     HttpStatusCode = 0;
    bool    bSucceeded     = false;
    bool    bCancelled     = false;
    bool    bTimedOut      = false;
};

class LlmTextPreprocessor final : public QObject
{
    Q_OBJECT

public:
    explicit LlmTextPreprocessor(QObject* Parent = nullptr);
    ~LlmTextPreprocessor() override;

    int Preprocess(const LlmTextPreprocessRequest& Request);
    void CancelAll();

signals:
    void TextPreprocessCompleted(const MaidWhisper::Services::LlmTextPreprocessResult& Result);

private:
    struct PendingReply
    {
        int                      RequestId = 0;
        LlmTextPreprocessRequest Request;
        bool                     bCancelled = false;
        bool                     bTimedOut  = false;
    };

    static QString NormalizeEndpointUrl(const QString& EndpointUrl);
    static QUrl BuildChatCompletionsEndpoint(const QString& EndpointUrl);
    static QString BuildSystemPrompt(const LlmTextPreprocessRequest& Request);
    static QByteArray BuildRequestJson(
        const LlmTextPreprocessRequest& Request,
        const QJsonObject& BodyPatch);
    static QString ParseProcessedText(const QByteArray& ResponseBody);
    static QString BuildResponseMessage(const QByteArray& ResponseBody, const QString& FallbackMessage);
    void CompleteWithoutRequest(
        int RequestId,
        const LlmTextPreprocessRequest& Request,
        const QString& Message);
    void HandleReply(QNetworkReply* Reply);

    QNetworkAccessManager              NetworkManager;
    QHash<QNetworkReply*, PendingReply> PendingReplies;
    int                                NextRequestId = 0;
};
}
