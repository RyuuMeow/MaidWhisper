#include "services/system/github_release_update_checker.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QStringList>
#include <QTimer>
#include <QVector>

#include <algorithm>

namespace MaidWhisper::Services
{
namespace
{
constexpr char DefaultReleaseChannelResourcePath[] = ":/update/release_channel.json";
constexpr char DefaultLatestReleaseApiUrl[] = "https://api.github.com/repos/RyuuMeow/MaidWhisper/releases/latest";
constexpr char DefaultReleasesPageUrl[]      = "https://github.com/RyuuMeow/MaidWhisper/releases";
constexpr int  UpdateCheckTimeoutMs          = 8000;

struct ParsedSemanticVersion
{
    QVector<int> NumericParts;
    QStringList  PrereleaseParts;
    bool         bValid = false;
};

ParsedSemanticVersion ParseSemanticVersion(const QString& Version)
{
    static const QRegularExpression SemanticVersionExpression(
        QStringLiteral(R"(^[vV]?([0-9]+(?:\.[0-9]+)*)(?:-([0-9A-Za-z.-]+))?(?:\+[0-9A-Za-z.-]+)?$)"));

    ParsedSemanticVersion Result;
    const QRegularExpressionMatch Match = SemanticVersionExpression.match(Version.trimmed());
    if (!Match.hasMatch())
    {
        return Result;
    }

    const QStringList NumericParts = Match.captured(1).split(QLatin1Char('.'));
    for (const QString& Part : NumericParts)
    {
        bool bConverted = false;
        const int Value = Part.toInt(&bConverted);
        if (!bConverted)
        {
            return {};
        }
        Result.NumericParts.push_back(Value);
    }

    if (!Match.captured(2).isEmpty())
    {
        Result.PrereleaseParts = Match.captured(2).split(QLatin1Char('.'));
    }

    Result.bValid = true;
    return Result;
}

int ComparePrereleaseParts(const QStringList& LeftParts, const QStringList& RightParts)
{
    if (LeftParts.isEmpty() || RightParts.isEmpty())
    {
        if (LeftParts.isEmpty() == RightParts.isEmpty())
        {
            return 0;
        }
        return LeftParts.isEmpty() ? 1 : -1;
    }

    const int CommonPartCount = std::min(LeftParts.size(), RightParts.size());
    for (int Index = 0; Index < CommonPartCount; ++Index)
    {
        const QString& LeftPart  = LeftParts[Index];
        const QString& RightPart = RightParts[Index];
        bool bLeftIsNumber       = false;
        bool bRightIsNumber      = false;
        const int LeftNumber     = LeftPart.toInt(&bLeftIsNumber);
        const int RightNumber    = RightPart.toInt(&bRightIsNumber);

        if (bLeftIsNumber && bRightIsNumber && LeftNumber != RightNumber)
        {
            return LeftNumber < RightNumber ? -1 : 1;
        }

        if (bLeftIsNumber != bRightIsNumber)
        {
            return bLeftIsNumber ? -1 : 1;
        }

        const int TextComparison = QString::compare(LeftPart, RightPart, Qt::CaseSensitive);
        if (TextComparison != 0)
        {
            return TextComparison < 0 ? -1 : 1;
        }
    }

    if (LeftParts.size() == RightParts.size())
    {
        return 0;
    }
    return LeftParts.size() < RightParts.size() ? -1 : 1;
}
}

GitHubReleaseUpdateChecker::GitHubReleaseUpdateChecker(QObject* Parent)
    : QObject(Parent)
{
}

GitHubReleaseUpdateChecker::~GitHubReleaseUpdateChecker()
{
    const QList<QNetworkReply*> Replies = PendingReplies.keys();
    for (QNetworkReply* Reply : Replies)
    {
        disconnect(Reply, nullptr, this, nullptr);
        Reply->abort();
        Reply->deleteLater();
    }
    PendingReplies.clear();
}

int GitHubReleaseUpdateChecker::CheckLatestRelease(const QString& CurrentVersion)
{
    const int RequestId = ++NextRequestId;
    const ReleaseChannelConfig Config = LoadReleaseChannelConfig();
    if (!Config.LatestReleaseApiUrl.isValid()
        || Config.LatestReleaseApiUrl.scheme() != QStringLiteral("https")
        || Config.LatestReleaseApiUrl.host().isEmpty())
    {
        GitHubReleaseUpdateResult Result;
        Result.RequestId      = RequestId;
        Result.CurrentVersion = NormalizeVersion(CurrentVersion);
        Result.Message        = QStringLiteral("Release channel configuration is invalid.");
        CompleteWithoutRequest(Result);
        return RequestId;
    }

    bool bCurrentVersionValid = false;
    CompareSemanticVersions(CurrentVersion, CurrentVersion, &bCurrentVersionValid);
    if (!bCurrentVersionValid)
    {
        GitHubReleaseUpdateResult Result;
        Result.RequestId      = RequestId;
        Result.CurrentVersion = NormalizeVersion(CurrentVersion);
        Result.Message        = QStringLiteral("Current application version is invalid.");
        CompleteWithoutRequest(Result);
        return RequestId;
    }

    QNetworkRequest Request(Config.LatestReleaseApiUrl);
    Request.setRawHeader("Accept", "application/vnd.github+json");
    Request.setRawHeader("User-Agent", "MaidWhisper");
    Request.setRawHeader("X-GitHub-Api-Version", "2022-11-28");

    QNetworkReply* Reply = NetworkManager.get(Request);
    PendingReply Pending;
    Pending.RequestId       = RequestId;
    Pending.CurrentVersion  = NormalizeVersion(CurrentVersion);
    Pending.ReleasesPageUrl = Config.ReleasesPageUrl;
    PendingReplies.insert(Reply, Pending);

    QTimer::singleShot(UpdateCheckTimeoutMs, this, [this, Reply]()
    {
        if (!PendingReplies.contains(Reply) || !Reply->isRunning())
        {
            return;
        }

        PendingReplies[Reply].bTimedOut = true;
        Reply->abort();
    });

    connect(Reply, &QNetworkReply::finished, this, [this, Reply]()
    {
        HandleReply(Reply);
    });

    return RequestId;
}

int GitHubReleaseUpdateChecker::CompareSemanticVersions(
    const QString& LeftVersion,
    const QString& RightVersion,
    bool* bValid)
{
    const ParsedSemanticVersion Left  = ParseSemanticVersion(LeftVersion);
    const ParsedSemanticVersion Right = ParseSemanticVersion(RightVersion);
    const bool bBothValid             = Left.bValid && Right.bValid;
    if (bValid != nullptr)
    {
        *bValid = bBothValid;
    }
    if (!bBothValid)
    {
        return 0;
    }

    const int NumericPartCount = std::max(Left.NumericParts.size(), Right.NumericParts.size());
    for (int Index = 0; Index < NumericPartCount; ++Index)
    {
        const int LeftPart  = Index < Left.NumericParts.size() ? Left.NumericParts[Index] : 0;
        const int RightPart = Index < Right.NumericParts.size() ? Right.NumericParts[Index] : 0;
        if (LeftPart != RightPart)
        {
            return LeftPart < RightPart ? -1 : 1;
        }
    }

    return ComparePrereleaseParts(Left.PrereleaseParts, Right.PrereleaseParts);
}

GitHubReleaseUpdateChecker::ReleaseChannelConfig GitHubReleaseUpdateChecker::LoadReleaseChannelConfig()
{
    ReleaseChannelConfig Config;
    Config.LatestReleaseApiUrl = QUrl(QString::fromLatin1(DefaultLatestReleaseApiUrl));
    Config.ReleasesPageUrl      = QUrl(QString::fromLatin1(DefaultReleasesPageUrl));

    QFile File(QString::fromLatin1(DefaultReleaseChannelResourcePath));
    if (!File.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return Config;
    }

    const QJsonDocument Document = QJsonDocument::fromJson(File.readAll());
    if (!Document.isObject())
    {
        return Config;
    }

    const QJsonObject Object = Document.object();
    const QUrl LatestReleaseApiUrl(Object.value(QStringLiteral("latestReleaseApiUrl")).toString());
    const QUrl ReleasesPageUrl(Object.value(QStringLiteral("releasesPageUrl")).toString());
    if (LatestReleaseApiUrl.isValid() && !LatestReleaseApiUrl.isEmpty())
    {
        Config.LatestReleaseApiUrl = LatestReleaseApiUrl;
    }
    if (ReleasesPageUrl.isValid() && !ReleasesPageUrl.isEmpty())
    {
        Config.ReleasesPageUrl = ReleasesPageUrl;
    }
    return Config;
}

QString GitHubReleaseUpdateChecker::NormalizeVersion(const QString& Version)
{
    QString Result = Version.trimmed();
    if (Result.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
    {
        Result.remove(0, 1);
    }
    return Result;
}

void GitHubReleaseUpdateChecker::CompleteWithoutRequest(const GitHubReleaseUpdateResult& Result)
{
    QTimer::singleShot(0, this, [this, Result]()
    {
        emit UpdateCheckCompleted(Result);
    });
}

void GitHubReleaseUpdateChecker::HandleReply(QNetworkReply* Reply)
{
    const auto DeleteReply = qScopeGuard([Reply]()
    {
        Reply->deleteLater();
    });

    if (!PendingReplies.contains(Reply))
    {
        return;
    }

    const PendingReply Pending = PendingReplies.take(Reply);
    GitHubReleaseUpdateResult Result;
    Result.RequestId       = Pending.RequestId;
    Result.CurrentVersion  = Pending.CurrentVersion;
    Result.ReleasePageUrl  = Pending.ReleasesPageUrl.toString();
    Result.HttpStatusCode  = Reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    Result.bTimedOut       = Pending.bTimedOut;

    const QByteArray ResponseBody = Reply->readAll();
    if (Pending.bTimedOut)
    {
        Result.Message = QStringLiteral("GitHub Release request timed out.");
        emit UpdateCheckCompleted(Result);
        return;
    }

    if (Reply->error() != QNetworkReply::NoError)
    {
        Result.Message = Reply->errorString();
        emit UpdateCheckCompleted(Result);
        return;
    }

    if (Result.HttpStatusCode < 200 || Result.HttpStatusCode >= 300)
    {
        Result.Message = QStringLiteral("GitHub Release request returned HTTP status %1.").arg(Result.HttpStatusCode);
        emit UpdateCheckCompleted(Result);
        return;
    }

    const QJsonDocument Document = QJsonDocument::fromJson(ResponseBody);
    if (!Document.isObject())
    {
        Result.Message = QStringLiteral("GitHub Release response is invalid.");
        emit UpdateCheckCompleted(Result);
        return;
    }

    const QJsonObject Object = Document.object();
    Result.LatestVersion = NormalizeVersion(Object.value(QStringLiteral("tag_name")).toString());
    const QUrl ReleasePageUrl(Object.value(QStringLiteral("html_url")).toString());
    if (ReleasePageUrl.isValid() && !ReleasePageUrl.isEmpty())
    {
        Result.ReleasePageUrl = ReleasePageUrl.toString();
    }

    bool bVersionsValid = false;
    const int VersionComparison = CompareSemanticVersions(
        Result.CurrentVersion,
        Result.LatestVersion,
        &bVersionsValid);
    if (!bVersionsValid)
    {
        Result.Message = QStringLiteral("GitHub Release tag is not a supported semantic version.");
        emit UpdateCheckCompleted(Result);
        return;
    }

    Result.Status = VersionComparison < 0
        ? GitHubReleaseUpdateStatus::UpdateAvailable
        : GitHubReleaseUpdateStatus::UpToDate;
    emit UpdateCheckCompleted(Result);
}
}
