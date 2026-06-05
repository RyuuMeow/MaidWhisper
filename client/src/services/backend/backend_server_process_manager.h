#pragma once

#include "domain/settings/settings_data.h"

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

namespace MaidWhisper::Services
{
class BackendServerProcessManager final : public QObject
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit BackendServerProcessManager(QObject* Parent = nullptr);
    ~BackendServerProcessManager() override;

    // === Process Control ===
    void ApplySettings(const Domain::SettingsData& Settings);
    void Stop();
    bool bIsRunning() const;

signals:
    void ServerStarting(const QString& BackendApiUrl, const QString& CommandLine);
    void ServerStarted(const QString& BackendApiUrl, qint64 ProcessId);
    void ServerStopped(const QString& BackendApiUrl, int ExitCode, QProcess::ExitStatus ExitStatus);
    void ServerFailed(const QString& BackendApiUrl, const QString& Message);
    void ServerOutput(const QString& BackendApiUrl, const QString& Text);

private:
    struct LaunchConfig
    {
        bool        bEnabled = false;
        QString     BackendApiUrl;
        QString     Host = QStringLiteral("127.0.0.1");
        int         Port = 8000;
        QString     PythonExecutable = QStringLiteral("python");
        QString     ServerScriptPath;
        QString     ServerWorkingDirectory;
        QString     BridgeScriptPath;
        QString     GeneratedAudioCachePath;
        QString     GptSovitsApiUrl;
        QStringList Arguments;
        QString     Signature;
    };

    // === Setup ===
    void ConnectProcessSignals();

    // === Launch Config ===
    LaunchConfig BuildLaunchConfig(const Domain::SettingsData& Settings) const;
    static QString NormalizeBackendApiUrl(const QString& BackendApiUrl);
    static QString BuildCommandLine(const QString& Program, const QStringList& Arguments);

    // === State ===
    QProcess     Process;
    LaunchConfig CurrentConfig;
};
}
