#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkReply;

namespace MaidWhisper::Services
{
enum class GitHubReleaseUpdateStatus
{
    Failed,
    UpToDate,
    UpdateAvailable
};

struct GitHubReleaseUpdateResult
{
    int                       RequestId = 0;
    GitHubReleaseUpdateStatus Status    = GitHubReleaseUpdateStatus::Failed;
    QString                   CurrentVersion;
    QString                   LatestVersion;
    QString                   ReleasePageUrl;
    QString                   Message;
    int                       HttpStatusCode = 0;
    bool                      bTimedOut      = false;
};

class GitHubReleaseUpdateChecker final : public QObject
{
    Q_OBJECT

public:
    explicit GitHubReleaseUpdateChecker(QObject* Parent = nullptr);
    ~GitHubReleaseUpdateChecker() override;

    int CheckLatestRelease(const QString& CurrentVersion);
    static int CompareSemanticVersions(const QString& LeftVersion, const QString& RightVersion, bool* bValid = nullptr);

signals:
    void UpdateCheckCompleted(const MaidWhisper::Services::GitHubReleaseUpdateResult& Result);

private:
    struct ReleaseChannelConfig
    {
        QUrl LatestReleaseApiUrl;
        QUrl ReleasesPageUrl;
    };

    struct PendingReply
    {
        int     RequestId = 0;
        QString CurrentVersion;
        QUrl    ReleasesPageUrl;
        bool    bTimedOut = false;
    };

    static ReleaseChannelConfig LoadReleaseChannelConfig();
    static QString NormalizeVersion(const QString& Version);
    void CompleteWithoutRequest(const GitHubReleaseUpdateResult& Result);
    void HandleReply(QNetworkReply* Reply);

    QNetworkAccessManager              NetworkManager;
    QHash<QNetworkReply*, PendingReply> PendingReplies;
    int                                NextRequestId = 0;
};
}
