#include "services/backend/backend_server_process_manager.h"

#include "core/config/build_config.h"
#include "core/config/runtime_paths.h"

#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QUrl>
#include <QStringList>

namespace MaidWhisper::Services
{
namespace
{
constexpr int  DefaultBackendPort     = 8000;
constexpr int  StopTimeoutMs          = 1500;

bool bIsHttpBackendMode(const Domain::SettingsData& Settings)
{
    return Settings.General.TtsBackendMode.trimmed().toLower() == QStringLiteral("http");
}

QString StripAnsiSequences(QString Text)
{
    static const QRegularExpression AnsiPattern(QStringLiteral("\\x1B\\[[0-?]*[ -/]*[@-~]"));
    Text.remove(AnsiPattern);
    return Text;
}

QString SanitizeProcessOutputForLog(const QByteArray& RawOutput)
{
    QString Text = StripAnsiSequences(QString::fromUtf8(RawOutput));
    Text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return Text.trimmed();
}

QStringList ExtractUsefulProcessOutputLines(const QString& Text)
{
    QStringList Result;
    const QStringList Lines = Text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& Line : Lines)
    {
        const QString TrimmedLine = Line.trimmed();
        if (TrimmedLine.isEmpty())
        {
            continue;
        }

        const bool bUsefulLine =
            TrimmedLine.contains(QStringLiteral("[debug]")) ||
            TrimmedLine.contains(QStringLiteral("[tts-server]")) ||
            TrimmedLine.contains(QStringLiteral("Traceback")) ||
            TrimmedLine.contains(QStringLiteral("ERROR"), Qt::CaseInsensitive) ||
            TrimmedLine.contains(QStringLiteral("Exception"), Qt::CaseInsensitive) ||
            TrimmedLine.contains(QStringLiteral("listening on")) ||
            TrimmedLine.contains(QStringLiteral("Engine mode:")) ||
            TrimmedLine.contains(QStringLiteral("Endpoints:"));
        if (bUsefulLine)
        {
            Result.push_back(TrimmedLine);
        }
    }

    return Result;
}
}

BackendServerProcessManager::BackendServerProcessManager(QObject* Parent)
    : QObject(Parent)
{
    ConnectProcessSignals();
}

BackendServerProcessManager::~BackendServerProcessManager()
{
    Stop();
}

void BackendServerProcessManager::ApplySettings(const Domain::SettingsData& Settings)
{
    const LaunchConfig Config = BuildLaunchConfig(Settings);
    if (!Config.bEnabled)
    {
        Stop();
        CurrentConfig = Config;
        return;
    }

    if (Process.state() != QProcess::NotRunning && CurrentConfig.Signature == Config.Signature)
    {
        return;
    }

    Stop();

    if (Config.ServerScriptPath.isEmpty())
    {
        emit ServerFailed(Config.BackendApiUrl, QStringLiteral("Cannot auto-start backend server: server/run_server.py was not found."));
        CurrentConfig = Config;
        return;
    }

    if (Config.BridgeScriptPath.isEmpty())
    {
        emit ServerFailed(Config.BackendApiUrl, QStringLiteral("Cannot auto-start backend server: GPT-SoVITS bridge script was not found."));
        CurrentConfig = Config;
        return;
    }

    CurrentConfig = Config;

    QProcessEnvironment Environment = QProcessEnvironment::systemEnvironment();
    Environment.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
    Environment.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
    Process.setProcessEnvironment(Environment);
    Process.setWorkingDirectory(Config.ServerWorkingDirectory);
    Process.setProgram(Config.PythonExecutable);
    Process.setArguments(Config.Arguments);
    Process.setProcessChannelMode(QProcess::MergedChannels);

    emit ServerStarting(Config.BackendApiUrl, BuildCommandLine(Config.PythonExecutable, Config.Arguments));
    Process.start();
}

void BackendServerProcessManager::Stop()
{
    if (Process.state() == QProcess::NotRunning)
    {
        return;
    }

    Process.terminate();
    if (!Process.waitForFinished(StopTimeoutMs))
    {
        Process.kill();
        Process.waitForFinished(StopTimeoutMs);
    }
}

bool BackendServerProcessManager::bIsRunning() const
{
    return Process.state() != QProcess::NotRunning;
}

void BackendServerProcessManager::ConnectProcessSignals()
{
    connect(&Process, &QProcess::started, this, [this]()
    {
        emit ServerStarted(CurrentConfig.BackendApiUrl, Process.processId());
    });

    connect(&Process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError Error)
    {
        Q_UNUSED(Error);
        emit ServerFailed(CurrentConfig.BackendApiUrl, Process.errorString());
    });

    connect(&Process, &QProcess::readyReadStandardOutput, this, [this]()
    {
        const QByteArray RawOutput = Process.readAllStandardOutput();
        if constexpr (BuildConfig::IS_SHIPPING)
        {
            Q_UNUSED(RawOutput);
            return;
        }

        const QString Text = SanitizeProcessOutputForLog(RawOutput);
        if (!Text.isEmpty())
        {
            const QStringList Lines = ExtractUsefulProcessOutputLines(Text);
            for (const QString& Line : Lines)
            {
                emit ServerOutput(CurrentConfig.BackendApiUrl, Line);
            }
        }
    });

    connect(
        &Process,
        QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this,
        [this](int ExitCode, QProcess::ExitStatus ExitStatus)
    {
        emit ServerStopped(CurrentConfig.BackendApiUrl, ExitCode, ExitStatus);
    });
}

BackendServerProcessManager::LaunchConfig BackendServerProcessManager::BuildLaunchConfig(const Domain::SettingsData& Settings) const
{
    LaunchConfig Config;
    Config.bEnabled      = Settings.General.bAutoStartBackendServer && bIsHttpBackendMode(Settings);
    Config.BackendApiUrl = NormalizeBackendApiUrl(Settings.General.BackendApiUrl);
    Config.GptSovitsApiUrl = Settings.General.GptSovitsApiUrl.trimmed();

    const QUrl BackendUrl(Config.BackendApiUrl);
    Config.Host = BackendUrl.host().isEmpty() ? QStringLiteral("127.0.0.1") : BackendUrl.host();
    Config.Port = BackendUrl.port(DefaultBackendPort);

    Config.PythonExecutable = Core::RuntimePaths::ResolvePythonExecutable();
    Config.ServerScriptPath = Core::RuntimePaths::ResolveServerScriptPath();
    Config.BridgeScriptPath = Core::RuntimePaths::ResolveBridgeScriptPath(Config.ServerScriptPath);
    Config.GeneratedAudioCachePath = Core::RuntimePaths::BuildGeneratedAudioCachePath();

    const QFileInfo ServerScriptInfo(Config.ServerScriptPath);
    Config.ServerWorkingDirectory = ServerScriptInfo.absolutePath();

    Config.Arguments = {
        Config.ServerScriptPath,
        QStringLiteral("--host"),
        Config.Host,
        QStringLiteral("--port"),
        QString::number(Config.Port),
        QStringLiteral("--cache-dir"),
        Config.GeneratedAudioCachePath,
        QStringLiteral("--engine"),
        QStringLiteral("gpt-sovits"),
        QStringLiteral("--gpt-sovits-script"),
        Config.BridgeScriptPath,
        QStringLiteral("--gpt-sovits-python"),
        Config.PythonExecutable,
        QStringLiteral("--gpt-sovits-url"),
        Config.GptSovitsApiUrl
    };

    Config.Signature = QStringLiteral("%1|%2|%3|%4|%5|%6|%7")
        .arg(
            Config.BackendApiUrl,
            Config.PythonExecutable,
            Config.ServerScriptPath,
            Config.BridgeScriptPath,
            Config.GptSovitsApiUrl,
            Config.ServerWorkingDirectory,
            Config.GeneratedAudioCachePath);

    return Config;
}

QString BackendServerProcessManager::NormalizeBackendApiUrl(const QString& BackendApiUrl)
{
    QString NormalizedUrl = BackendApiUrl.trimmed();
    if (NormalizedUrl.endsWith(QLatin1Char('/')))
    {
        NormalizedUrl.chop(1);
    }

    return NormalizedUrl;
}

QString BackendServerProcessManager::BuildCommandLine(const QString& Program, const QStringList& Arguments)
{
    QStringList Parts;
    Parts.reserve(Arguments.size() + 1);
    Parts.append(QDir::toNativeSeparators(Program));
    for (const QString& Argument : Arguments)
    {
        const QString NativeArgument = QDir::toNativeSeparators(Argument);
        Parts.append(NativeArgument.contains(QLatin1Char(' '))
            ? QStringLiteral("\"%1\"").arg(NativeArgument)
            : NativeArgument);
    }

    return Parts.join(QLatin1Char(' '));
}
}
