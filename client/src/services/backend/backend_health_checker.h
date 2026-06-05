#pragma once

#include "domain/backend/backend_status.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkReply;

namespace MaidWhisper::Services
{
class BackendHealthChecker final : public QObject
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit BackendHealthChecker(QObject* Parent = nullptr);

    // === Requests ===
    int Check(const QString& BackendApiUrl);

signals:
    void BackendHealthStatusChanged(MaidWhisper::Domain::BackendAvailability Status);
    void BackendHealthChecked(const MaidWhisper::Domain::BackendHealthResult& Result);

private:
    // === Network ===
    static QString NormalizeBackendApiUrl(const QString& BackendApiUrl);
    static QUrl BuildHealthEndpoint(const QString& BackendApiUrl);
    void HandleHealthReply(QNetworkReply* Reply, const QString& BackendApiUrl, int RequestId);

    // === State ===
    QNetworkAccessManager NetworkManager;
    int                   NextRequestId = 0;
};
}
