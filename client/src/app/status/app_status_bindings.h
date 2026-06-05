#pragma once

#include "domain/status/app_status.h"

#include <functional>
#include <optional>

class QObject;

namespace MaidWhisper::Services
{
class AppStatusCenter;
class BackendHealthChecker;
class BackendServerProcessManager;
class GptSovitsProcessManager;
}

namespace MaidWhisper::App
{
class ReadingSessionController;

Domain::AppStatusItem BuildAppStatusItem(
    const QString&                         StatusId,
    Domain::AppStatusScope                 Scope,
    Domain::AppStatusLevel                 Level,
    const QString&                         Message,
    bool                                   bPrimary,
    bool                                   bPersistent,
    std::optional<Domain::AppStatusAction> Action = std::nullopt);

void ConnectBackendHealthStatusBindings(
    Services::BackendHealthChecker& HealthChecker,
    Services::AppStatusCenter&      StatusCenter);

void ConnectBackendServerProcessStatusBindings(
    Services::BackendServerProcessManager& ServerProcessManager,
    Services::BackendHealthChecker&        HealthChecker,
    Services::AppStatusCenter&             StatusCenter,
    const std::function<void(int)>&        HandleHealthRequestStarted);

void ConnectGptSovitsProcessStatusBindings(
    Services::GptSovitsProcessManager& GptSovitsManager,
    Services::AppStatusCenter&         StatusCenter);

void ConnectReadingControllerDebugBindings(ReadingSessionController& Controller);

void ConnectReadingControllerStatusBindings(
    ReadingSessionController&      Controller,
    Services::AppStatusCenter&     StatusCenter);

void ConnectStatusPresentationBindings(
    Services::AppStatusCenter&                           StatusCenter,
    QObject&                                             SnapshotContext,
    const std::function<void(const Domain::AppStatusSnapshot&)>& PresentSnapshot,
    QObject&                                             LogContext,
    const std::function<void(const Domain::AppLogEvent&)>&       AppendLogEvent);
}
