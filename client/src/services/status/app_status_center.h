#pragma once

#include "domain/status/app_status.h"

#include <QObject>
#include <QString>

#include <vector>

namespace MaidWhisper::Services
{
class AppStatusCenter final : public QObject
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit AppStatusCenter(QObject* Parent = nullptr);

    // === Status ===
    void UpsertStatus(const Domain::AppStatusItem& Item);
    void ClearStatus(const QString& StatusId);
    Domain::AppStatusSnapshot GetCurrentSnapshot() const;

    // === Log ===
    void AppendLog(Domain::AppStatusScope Scope, Domain::AppStatusLevel Level, const QString& Message, const QString& ContextId = QString());
    void AppendDebugLog(Domain::AppStatusLevel Level, const QString& Message, const QString& ContextId = QString());
    std::vector<Domain::AppLogEvent> GetLogEvents() const;

signals:
    void StatusSnapshotChanged(const MaidWhisper::Domain::AppStatusSnapshot& Snapshot);
    void LogEventAdded(const MaidWhisper::Domain::AppLogEvent& Event);

private:
    // === Selection ===
    static int GetLevelPriority(Domain::AppStatusLevel Level);
    static int GetScopePriority(Domain::AppStatusScope Scope);
    Domain::AppStatusSnapshot BuildSnapshot() const;
    void EmitSnapshotIfChanged();

    // === State ===
    std::vector<Domain::AppStatusItem> StatusItems;
    std::vector<Domain::AppLogEvent>   LogEvents;
    Domain::AppStatusSnapshot          CurrentSnapshot;
};
}
