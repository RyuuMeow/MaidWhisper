#pragma once

#include "domain/settings/settings_data.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>

class QNetworkReply;

namespace MaidWhisper::Services
{
class GptSovitsProcessManager final : public QObject
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit GptSovitsProcessManager(QObject* Parent = nullptr);
    ~GptSovitsProcessManager() override;

    // === Process Control ===
    void ApplySettings(const Domain::SettingsData& Settings);
    void Stop();
    bool EnsureReadyForReading();
    void SetReadingActive(bool bIsActive);
    bool bIsRunning() const;
    bool bIsReady() const;
    bool bCanStart() const;
    bool bCanStop() const;
    QString GetRuntimeStatusLabel() const;

signals:
    void RuntimeStateChanged();
    void ServerStarting(const QString& ApiUrl, const QString& CommandLine);
    void ServerStarted(const QString& ApiUrl, qint64 ProcessId);
    void ServerReadinessChecking(const QString& ApiUrl, int ElapsedMs);
    void ServerReady(const QString& ApiUrl);
    void ServerReadinessFailed(const QString& ApiUrl, const QString& Message);
    void ServerIdleReleaseScheduled(const QString& ApiUrl, int TimeoutMinutes);
    void ServerIdleReleased(const QString& ApiUrl);
    void ServerStopped(const QString& ApiUrl, int ExitCode, QProcess::ExitStatus ExitStatus, const QString& LastOutput);
    void ServerFailed(const QString& ApiUrl, const QString& Message);
    void ServerOutput(const QString& ApiUrl, const QString& Text);

private:
    struct LaunchConfig
    {
        bool        bEnabled = false;
        QString     ApiUrl;
        QString     LaunchScriptPath;
        QString     WorkingDirectory;
        QString     Program;
        QStringList Arguments;
        QString     Signature;
        bool        bReleaseWhenIdle = false;
        int         IdleTimeoutMinutes = 10;
    };

    enum class StopReason
    {
        Normal,
        IdleRelease
    };

    enum class RuntimeState
    {
        Disabled,
        NotConfigured,
        Stopped,
        Starting,
        Checking,
        Ready,
        Stopping,
        Failed
    };

    // === Setup ===
    void ConnectProcessSignals();
    void StartProcess();

    // === Launch Config ===
    LaunchConfig BuildLaunchConfig(const Domain::SettingsData& Settings) const;
    static QString NormalizeGptSovitsApiUrl(const QString& ApiUrl);
    static bool bIsSupportedLaunchScript(const QString& FilePath);
    static QUrl BuildOpenApiEndpoint(const QString& ApiUrl);
    static QUrl BuildExitControlEndpoint(const QString& ApiUrl);
    static QString BuildCommandLine(const QString& Program, const QStringList& Arguments);
    QString BuildLastProcessOutputSummary() const;
    void SetRuntimeState(RuntimeState State, const QString& Message = QString());

    // === Readiness ===
    void StartReadinessPolling();
    void PollReadiness(int Token);
    void HandleReadinessReply(QNetworkReply* Reply, int Token);

    // === Managed Shutdown ===
    void RestartIdleReleaseTimer();
    void StopManagedProcess(StopReason Reason);
    void RequestGracefulShutdown();
    static void ForceTerminateProcessTree(qint64 ProcessId);

    // === State ===
    QProcess              Process;
    QNetworkAccessManager NetworkManager;
    QTimer                IdleReleaseTimer;
    LaunchConfig          CurrentConfig;
    bool                  bApiReady = false;
    bool                  bReadingActive = false;
    StopReason            PendingStopReason = StopReason::Normal;
    int                   ReadinessToken = 0;
    int                   ReadinessElapsedMs = 0;
    QStringList           LastProcessOutputLines;
    RuntimeState          CurrentRuntimeState = RuntimeState::Disabled;
    QString               RuntimeStateMessage;
};
}
