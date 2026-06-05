#pragma once

#include <QDateTime>
#include <QMetaType>
#include <QString>

namespace MaidWhisper::Domain
{
enum class AppStatusLevel
{
    Ready,
    Warning,
    Error,
    Loading
};

enum class AppStatusScope
{
    Reading,
    Backend,
    Tts,
    Playback,
    Capture,
    ModelLibrary,
    Settings,
    System,
    Debug
};

enum class AppStatusAction
{
    None,
    ContinueReading,
    RetryCurrentSegment,
    RetryBackend,
    ApplyPendingSelection
};

struct AppStatusItem
{
    QString        StatusId;
    AppStatusScope Scope       = AppStatusScope::System;
    AppStatusLevel Level       = AppStatusLevel::Ready;
    AppStatusAction Action     = AppStatusAction::None;
    QString        Message;
    bool           bPersistent = false;
    bool           bPrimary    = false;
    QDateTime      CreatedAt;
    QDateTime      UpdatedAt;
    QDateTime      ExpiresAt;
};

struct AppLogEvent
{
    AppStatusScope Scope;
    AppStatusLevel Level = AppStatusLevel::Ready;
    QString        Message;
    QString        ContextId;
    QDateTime      CreatedAt;
};

struct AppStatusSnapshot
{
    AppStatusLevel Level = AppStatusLevel::Ready;
    AppStatusScope Scope = AppStatusScope::System;
    AppStatusAction Action = AppStatusAction::None;
    QString        Message;
    QString        SourceStatusId;
    bool           bHasActiveStatus = false;
};
}

Q_DECLARE_METATYPE(MaidWhisper::Domain::AppStatusLevel)
Q_DECLARE_METATYPE(MaidWhisper::Domain::AppStatusScope)
Q_DECLARE_METATYPE(MaidWhisper::Domain::AppStatusAction)
Q_DECLARE_METATYPE(MaidWhisper::Domain::AppStatusItem)
Q_DECLARE_METATYPE(MaidWhisper::Domain::AppLogEvent)
Q_DECLARE_METATYPE(MaidWhisper::Domain::AppStatusSnapshot)
