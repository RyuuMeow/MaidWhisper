#include "services/status/app_status_center.h"

#include "core/config/build_config.h"

#include <QDateTime>
#include <QMetaType>

#include <algorithm>
#include <cstddef>

namespace MaidWhisper::Services
{
namespace
{
constexpr std::size_t MaxStoredLogEventCount = 1000;

bool bIsSameSnapshot(const Domain::AppStatusSnapshot& Left, const Domain::AppStatusSnapshot& Right)
{
    return Left.Level == Right.Level
        && Left.Scope == Right.Scope
        && Left.Action == Right.Action
        && Left.Message == Right.Message
        && Left.SourceStatusId == Right.SourceStatusId
        && Left.bHasActiveStatus == Right.bHasActiveStatus;
}

bool bIsActivePrimaryFlowStatus(const Domain::AppStatusItem& Item)
{
    return Item.bPrimary && Item.Level != Domain::AppStatusLevel::Ready;
}

int GetActionPriority(Domain::AppStatusAction Action)
{
    return Action == Domain::AppStatusAction::None ? 0 : 150;
}
}

AppStatusCenter::AppStatusCenter(QObject* Parent)
    : QObject(Parent)
{
    qRegisterMetaType<Domain::AppLogEvent>("MaidWhisper::Domain::AppLogEvent");
    qRegisterMetaType<Domain::AppStatusAction>("MaidWhisper::Domain::AppStatusAction");
    qRegisterMetaType<Domain::AppStatusSnapshot>("MaidWhisper::Domain::AppStatusSnapshot");
    CurrentSnapshot = BuildSnapshot();
}

void AppStatusCenter::UpsertStatus(const Domain::AppStatusItem& Item)
{
    Domain::AppStatusItem NextItem = Item;
    const QDateTime       Now      = QDateTime::currentDateTimeUtc();

    auto ExistingItem = std::find_if(
        StatusItems.begin(),
        StatusItems.end(),
        [&NextItem](const Domain::AppStatusItem& StoredItem)
    {
        return StoredItem.StatusId == NextItem.StatusId;
    });

    if (ExistingItem != StatusItems.end())
    {
        if (!NextItem.CreatedAt.isValid())
        {
            NextItem.CreatedAt = ExistingItem->CreatedAt;
        }

        NextItem.UpdatedAt = Now;
        *ExistingItem = NextItem;
    }
    else
    {
        if (!NextItem.CreatedAt.isValid())
        {
            NextItem.CreatedAt = Now;
        }

        NextItem.UpdatedAt = Now;
        StatusItems.push_back(NextItem);
    }

    AppendLog(NextItem.Scope, NextItem.Level, NextItem.Message);
    EmitSnapshotIfChanged();
}

void AppStatusCenter::ClearStatus(const QString& StatusId)
{
    const auto NewEnd = std::remove_if(
        StatusItems.begin(),
        StatusItems.end(),
        [&StatusId](const Domain::AppStatusItem& Item)
    {
        return Item.StatusId == StatusId;
    });

    if (NewEnd == StatusItems.end())
    {
        return;
    }

    StatusItems.erase(NewEnd, StatusItems.end());
    EmitSnapshotIfChanged();
}

Domain::AppStatusSnapshot AppStatusCenter::GetCurrentSnapshot() const
{
    return CurrentSnapshot;
}

void AppStatusCenter::AppendLog(Domain::AppStatusScope Scope, Domain::AppStatusLevel Level, const QString& Message, const QString& ContextId)
{
    Domain::AppLogEvent Event;
    Event.Scope     = Scope;
    Event.Level     = Level;
    Event.Message   = Message;
    Event.ContextId = ContextId;
    Event.CreatedAt = QDateTime::currentDateTimeUtc();

    LogEvents.push_back(Event);
    if (LogEvents.size() > MaxStoredLogEventCount)
    {
        LogEvents.erase(LogEvents.begin(), LogEvents.begin() + static_cast<std::ptrdiff_t>(LogEvents.size() - MaxStoredLogEventCount));
    }

    emit LogEventAdded(Event);
}

void AppStatusCenter::AppendDebugLog(Domain::AppStatusLevel Level, const QString& Message, const QString& ContextId)
{
    if constexpr (BuildConfig::IS_SHIPPING)
    {
        Q_UNUSED(Level);
        Q_UNUSED(Message);
        Q_UNUSED(ContextId);
        return;
    }

    AppendLog(Domain::AppStatusScope::Debug, Level, Message, ContextId);
}

std::vector<Domain::AppLogEvent> AppStatusCenter::GetLogEvents() const
{
    return LogEvents;
}

int AppStatusCenter::GetLevelPriority(Domain::AppStatusLevel Level)
{
    switch (Level)
    {
    case Domain::AppStatusLevel::Error:
        return 400;
    case Domain::AppStatusLevel::Loading:
        return 300;
    case Domain::AppStatusLevel::Warning:
        return 200;
    case Domain::AppStatusLevel::Ready:
        return 100;
    }

    return 0;
}

int AppStatusCenter::GetScopePriority(Domain::AppStatusScope Scope)
{
    switch (Scope)
    {
    case Domain::AppStatusScope::Reading:
    case Domain::AppStatusScope::Tts:
    case Domain::AppStatusScope::Playback:
        return 70;
    case Domain::AppStatusScope::Backend:
        return 60;
    case Domain::AppStatusScope::Capture:
        return 50;
    case Domain::AppStatusScope::ModelLibrary:
        return 40;
    case Domain::AppStatusScope::Settings:
        return 30;
    case Domain::AppStatusScope::System:
        return 20;
    case Domain::AppStatusScope::Debug:
        return 10;
    }

    return 0;
}

Domain::AppStatusSnapshot AppStatusCenter::BuildSnapshot() const
{
    const QDateTime Now = QDateTime::currentDateTimeUtc();

    const Domain::AppStatusItem* LatestPrimaryFlowItem = nullptr;
    for (const Domain::AppStatusItem& Item : StatusItems)
    {
        if (Item.ExpiresAt.isValid() && Item.ExpiresAt < Now)
        {
            continue;
        }

        if (!bIsActivePrimaryFlowStatus(Item))
        {
            continue;
        }

        if (LatestPrimaryFlowItem == nullptr
            || GetLevelPriority(Item.Level) + GetActionPriority(Item.Action)
                > GetLevelPriority(LatestPrimaryFlowItem->Level) + GetActionPriority(LatestPrimaryFlowItem->Action)
            || (GetLevelPriority(Item.Level) + GetActionPriority(Item.Action)
                    == GetLevelPriority(LatestPrimaryFlowItem->Level) + GetActionPriority(LatestPrimaryFlowItem->Action)
                && Item.UpdatedAt > LatestPrimaryFlowItem->UpdatedAt))
        {
            LatestPrimaryFlowItem = &Item;
        }
    }

    if (LatestPrimaryFlowItem != nullptr)
    {
        Domain::AppStatusSnapshot Snapshot;
        Snapshot.Level            = LatestPrimaryFlowItem->Level;
        Snapshot.Scope            = LatestPrimaryFlowItem->Scope;
        Snapshot.Action           = LatestPrimaryFlowItem->Action;
        Snapshot.Message          = LatestPrimaryFlowItem->Message;
        Snapshot.SourceStatusId   = LatestPrimaryFlowItem->StatusId;
        Snapshot.bHasActiveStatus = true;
        return Snapshot;
    }

    const Domain::AppStatusItem* BestItem  = nullptr;
    int                          BestScore = -1;
    for (const Domain::AppStatusItem& Item : StatusItems)
    {
        if (Item.ExpiresAt.isValid() && Item.ExpiresAt < Now)
        {
            continue;
        }

        int Score = GetLevelPriority(Item.Level) + GetScopePriority(Item.Scope);
        if (Item.bPrimary)
        {
            Score += 50;
        }
        Score += GetActionPriority(Item.Action);

        if (BestItem == nullptr || Score > BestScore || (Score == BestScore && Item.UpdatedAt > BestItem->UpdatedAt))
        {
            BestItem  = &Item;
            BestScore = Score;
        }
    }

    if (BestItem == nullptr)
    {
        Domain::AppStatusSnapshot Snapshot;
        Snapshot.Level            = Domain::AppStatusLevel::Ready;
        Snapshot.Scope            = Domain::AppStatusScope::System;
        Snapshot.Message          = QStringLiteral("Ready");
        Snapshot.SourceStatusId   = QStringLiteral("system.ready");
        Snapshot.bHasActiveStatus = false;
        return Snapshot;
    }

    Domain::AppStatusSnapshot Snapshot;
    Snapshot.Level            = BestItem->Level;
    Snapshot.Scope            = BestItem->Scope;
    Snapshot.Action           = BestItem->Action;
    Snapshot.Message          = BestItem->Message;
    Snapshot.SourceStatusId   = BestItem->StatusId;
    Snapshot.bHasActiveStatus = true;
    return Snapshot;
}

void AppStatusCenter::EmitSnapshotIfChanged()
{
    const Domain::AppStatusSnapshot NextSnapshot = BuildSnapshot();
    if (bIsSameSnapshot(CurrentSnapshot, NextSnapshot))
    {
        return;
    }

    CurrentSnapshot = NextSnapshot;
    emit StatusSnapshotChanged(CurrentSnapshot);
}
}
