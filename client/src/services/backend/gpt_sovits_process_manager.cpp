#include "services/backend/gpt_sovits_process_manager.h"

#include "services/backend/gpt_sovits_lifecycle_policy.h"

#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QProcessEnvironment>
#include <QScopeGuard>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

namespace MaidWhisper::Services
{
namespace
{
constexpr char OpenApiEndpointPath[]     = "/openapi.json";
constexpr char ControlEndpointPath[]     = "/control";
constexpr int  ReadinessPollIntervalMs  = 1500;
constexpr int  ReadinessRequestTimeoutMs = 8000;
constexpr int  ReadinessTimeoutMs       = 180000;
constexpr int  MaxProcessOutputTailLines = 8;
constexpr int  MaxProcessOutputLineLength = 500;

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
            TrimmedLine.contains(QStringLiteral("Traceback")) ||
            TrimmedLine.contains(QStringLiteral("ERROR"), Qt::CaseInsensitive) ||
            TrimmedLine.contains(QStringLiteral("Error"), Qt::CaseInsensitive) ||
            TrimmedLine.contains(QStringLiteral("Exception"), Qt::CaseInsensitive) ||
            TrimmedLine.contains(QStringLiteral("failed"), Qt::CaseInsensitive) ||
            TrimmedLine.contains(QStringLiteral("not found"), Qt::CaseInsensitive) ||
            TrimmedLine.contains(QStringLiteral("No module named"), Qt::CaseInsensitive) ||
            TrimmedLine.contains(QStringLiteral("out of memory"), Qt::CaseInsensitive) ||
            TrimmedLine.contains(QStringLiteral("UnicodeEncodeError"), Qt::CaseInsensitive) ||
            TrimmedLine.contains(QStringLiteral("Uvicorn running")) ||
            TrimmedLine.contains(QStringLiteral("Application startup complete")) ||
            TrimmedLine.contains(QStringLiteral("Started server process"));
        if (bUsefulLine)
        {
            Result.push_back(TrimmedLine);
        }
    }

    return Result;
}

QString TruncateOutputLine(const QString& Line)
{
    return Line.size() <= MaxProcessOutputLineLength
        ? Line
        : QStringLiteral("%1...").arg(Line.left(MaxProcessOutputLineLength));
}

QString ToDisplayArgument(const QString& Argument)
{
    return Argument.startsWith(QLatin1Char('/'))
        ? Argument
        : QDir::toNativeSeparators(Argument);
}
}

GptSovitsProcessManager::GptSovitsProcessManager(QObject* Parent)
    : QObject(Parent)
{
    IdleReleaseTimer.setSingleShot(true);
    connect(&IdleReleaseTimer, &QTimer::timeout, this, [this]()
    {
        if (!CurrentConfig.bReleaseWhenIdle || bReadingActive || Process.state() == QProcess::NotRunning)
        {
            return;
        }

        StopManagedProcess(StopReason::IdleRelease);
    });
    ConnectProcessSignals();
}

GptSovitsProcessManager::~GptSovitsProcessManager()
{
    Stop();
}

void GptSovitsProcessManager::ApplySettings(const Domain::SettingsData& Settings)
{
    const LaunchConfig Config = BuildLaunchConfig(Settings);
    if (!Config.bEnabled)
    {
        Stop();
        bApiReady = false;
        CurrentConfig = Config;
        SetRuntimeState(RuntimeState::Disabled);
        return;
    }

    if (Process.state() != QProcess::NotRunning && CurrentConfig.Signature == Config.Signature)
    {
        CurrentConfig = Config;
        if (bApiReady)
        {
            SetRuntimeState(RuntimeState::Ready);
            emit ServerReady(Config.ApiUrl);
            RestartIdleReleaseTimer();
        }
        else
        {
            StartReadinessPolling();
        }

        return;
    }

    Stop();
    bApiReady = false;

    CurrentConfig = Config;
    if (!bIsSupportedLaunchScript(Config.LaunchScriptPath))
    {
        SetRuntimeState(RuntimeState::NotConfigured);
        emit ServerFailed(Config.ApiUrl, QStringLiteral("Cannot auto-start GPT-SoVITS: launch script must be a .bat or .cmd file."));
        return;
    }

    StartProcess();
}

void GptSovitsProcessManager::StartProcess()
{
    PendingStopReason = StopReason::Normal;
    LastProcessOutputLines.clear();
    SetRuntimeState(RuntimeState::Starting);
    QProcessEnvironment Environment = QProcessEnvironment::systemEnvironment();
    Environment.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
    Environment.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
    Process.setProcessEnvironment(Environment);
    Process.setWorkingDirectory(CurrentConfig.WorkingDirectory);
    Process.setProgram(CurrentConfig.Program);
    Process.setArguments(CurrentConfig.Arguments);
    Process.setProcessChannelMode(QProcess::MergedChannels);

    emit ServerStarting(
        CurrentConfig.ApiUrl,
        BuildCommandLine(CurrentConfig.Program, CurrentConfig.Arguments));
    Process.start();
}

void GptSovitsProcessManager::Stop()
{
    StopManagedProcess(StopReason::Normal);
}

bool GptSovitsProcessManager::EnsureReadyForReading()
{
    if (!CurrentConfig.bEnabled)
    {
        SetRuntimeState(RuntimeState::Disabled);
        return true;
    }

    RestartIdleReleaseTimer();
    if (Process.state() != QProcess::NotRunning)
    {
        if (!bApiReady)
        {
            StartReadinessPolling();
        }

        return bApiReady;
    }

    if (!bIsSupportedLaunchScript(CurrentConfig.LaunchScriptPath))
    {
        SetRuntimeState(RuntimeState::NotConfigured);
        emit ServerFailed(CurrentConfig.ApiUrl, QStringLiteral("Cannot wake GPT-SoVITS: launch script must be a .bat or .cmd file."));
        return false;
    }

    StartProcess();
    return false;
}

void GptSovitsProcessManager::SetReadingActive(bool bIsActive)
{
    bReadingActive = bIsActive;
    if (bReadingActive)
    {
        IdleReleaseTimer.stop();
        return;
    }

    RestartIdleReleaseTimer();
}

void GptSovitsProcessManager::StopManagedProcess(StopReason Reason)
{
    IdleReleaseTimer.stop();
    ++ReadinessToken;
    bApiReady = false;

    if (Process.state() == QProcess::NotRunning)
    {
        if (!CurrentConfig.bEnabled)
        {
            SetRuntimeState(RuntimeState::Disabled);
        }
        else if (!bIsSupportedLaunchScript(CurrentConfig.LaunchScriptPath))
        {
            SetRuntimeState(RuntimeState::NotConfigured);
        }
        else
        {
            SetRuntimeState(RuntimeState::Stopped);
        }
        return;
    }

    PendingStopReason = Reason;
    SetRuntimeState(RuntimeState::Stopping);
    const qint64 ProcessId = Process.processId();
    RequestGracefulShutdown();
    if (Process.state() == QProcess::NotRunning)
    {
        return;
    }

    ForceTerminateProcessTree(ProcessId);
    if (Process.state() != QProcess::NotRunning)
    {
        Process.terminate();
        Process.waitForFinished(GptSovitsLifecyclePolicy::StopTimeoutMs);
        if (Process.state() != QProcess::NotRunning)
        {
            Process.kill();
            Process.waitForFinished(GptSovitsLifecyclePolicy::StopTimeoutMs);
        }
    }
}

bool GptSovitsProcessManager::bIsRunning() const
{
    return Process.state() != QProcess::NotRunning;
}

bool GptSovitsProcessManager::bIsReady() const
{
    return bApiReady;
}

bool GptSovitsProcessManager::bCanStart() const
{
    return CurrentConfig.bEnabled
        && bIsSupportedLaunchScript(CurrentConfig.LaunchScriptPath)
        && Process.state() == QProcess::NotRunning;
}

bool GptSovitsProcessManager::bCanStop() const
{
    return Process.state() != QProcess::NotRunning;
}

QString GptSovitsProcessManager::GetRuntimeStatusLabel() const
{
    switch (CurrentRuntimeState)
    {
    case RuntimeState::Disabled:
        return QStringLiteral("GPT-SoVITS: Disabled");
    case RuntimeState::NotConfigured:
        return QStringLiteral("GPT-SoVITS: Not configured");
    case RuntimeState::Stopped:
        return QStringLiteral("GPT-SoVITS: Stopped");
    case RuntimeState::Starting:
        return QStringLiteral("GPT-SoVITS: Starting");
    case RuntimeState::Checking:
        return QStringLiteral("GPT-SoVITS: Loading");
    case RuntimeState::Ready:
        return QStringLiteral("GPT-SoVITS: Ready");
    case RuntimeState::Stopping:
        return QStringLiteral("GPT-SoVITS: Releasing");
    case RuntimeState::Failed:
        return QStringLiteral("GPT-SoVITS: Error");
    }

    return QStringLiteral("GPT-SoVITS: Unknown");
}

void GptSovitsProcessManager::ConnectProcessSignals()
{
    connect(&Process, &QProcess::started, this, [this]()
    {
        emit ServerStarted(CurrentConfig.ApiUrl, Process.processId());
        StartReadinessPolling();
    });

    connect(&Process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError Error)
    {
        Q_UNUSED(Error);
        ++ReadinessToken;
        bApiReady = false;
        SetRuntimeState(RuntimeState::Failed, Process.errorString());
        emit ServerFailed(CurrentConfig.ApiUrl, Process.errorString());
    });

    connect(&Process, &QProcess::readyReadStandardOutput, this, [this]()
    {
        const QByteArray RawOutput = Process.readAllStandardOutput();
        const QString Text = SanitizeProcessOutputForLog(RawOutput);
        if (!Text.isEmpty())
        {
            const QStringList Lines = ExtractUsefulProcessOutputLines(Text);
            for (const QString& Line : Lines)
            {
                const QString TruncatedLine = TruncateOutputLine(Line);
                LastProcessOutputLines.push_back(TruncatedLine);
                while (LastProcessOutputLines.size() > MaxProcessOutputTailLines)
                {
                    LastProcessOutputLines.removeFirst();
                }

                emit ServerOutput(CurrentConfig.ApiUrl, TruncatedLine);
            }
        }
    });

    connect(
        &Process,
        QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this,
        [this](int ExitCode, QProcess::ExitStatus ExitStatus)
    {
        ++ReadinessToken;
        bApiReady = false;
        const bool bStoppedByRequest = CurrentRuntimeState == RuntimeState::Stopping;
        if (PendingStopReason == StopReason::IdleRelease)
        {
            SetRuntimeState(RuntimeState::Stopped);
            emit ServerIdleReleased(CurrentConfig.ApiUrl);
        }
        else if (bStoppedByRequest)
        {
            SetRuntimeState(RuntimeState::Stopped);
            emit ServerStopped(CurrentConfig.ApiUrl, ExitCode, ExitStatus, BuildLastProcessOutputSummary());
        }
        else if (ExitStatus == QProcess::CrashExit || ExitCode != 0)
        {
            SetRuntimeState(RuntimeState::Failed, BuildLastProcessOutputSummary());
            emit ServerStopped(CurrentConfig.ApiUrl, ExitCode, ExitStatus, BuildLastProcessOutputSummary());
        }
        else
        {
            SetRuntimeState(RuntimeState::Stopped);
            emit ServerStopped(CurrentConfig.ApiUrl, ExitCode, ExitStatus, BuildLastProcessOutputSummary());
        }
        PendingStopReason = StopReason::Normal;
    });
}

GptSovitsProcessManager::LaunchConfig GptSovitsProcessManager::BuildLaunchConfig(const Domain::SettingsData& Settings) const
{
    LaunchConfig Config;
    Config.bEnabled = Settings.General.bAutoStartGptSovits && bIsHttpBackendMode(Settings);
    Config.ApiUrl   = NormalizeGptSovitsApiUrl(Settings.General.GptSovitsApiUrl);
    Config.LaunchScriptPath = Settings.General.GptSovitsLaunchScriptPath.trimmed();
    Config.bReleaseWhenIdle = Settings.GptSovitsLifecycle.bReleaseWhenIdle;
    Config.IdleTimeoutMinutes = GptSovitsLifecyclePolicy::ClampIdleTimeoutMinutes(
        Settings.GptSovitsLifecycle.IdleTimeoutMinutes);

    const QFileInfo ScriptInfo(Config.LaunchScriptPath);
    Config.WorkingDirectory = ScriptInfo.absolutePath();
    Config.Program          = QStringLiteral("cmd.exe");
    Config.Arguments        = {
        QStringLiteral("/c"),
        QDir::toNativeSeparators(Config.LaunchScriptPath)
    };
    Config.Signature = QStringLiteral("%1|%2|%3")
        .arg(Config.ApiUrl, Config.LaunchScriptPath, Config.WorkingDirectory);

    return Config;
}

QString GptSovitsProcessManager::NormalizeGptSovitsApiUrl(const QString& ApiUrl)
{
    QString NormalizedUrl = ApiUrl.trimmed();
    if (NormalizedUrl.endsWith(QLatin1Char('/')))
    {
        NormalizedUrl.chop(1);
    }

    return NormalizedUrl;
}

bool GptSovitsProcessManager::bIsSupportedLaunchScript(const QString& FilePath)
{
    const QFileInfo ScriptInfo(FilePath);
    if (!ScriptInfo.exists() || !ScriptInfo.isFile())
    {
        return false;
    }

    const QString Suffix = ScriptInfo.suffix().toLower();
    return Suffix == QStringLiteral("bat") || Suffix == QStringLiteral("cmd");
}

QUrl GptSovitsProcessManager::BuildOpenApiEndpoint(const QString& ApiUrl)
{
    return QUrl(NormalizeGptSovitsApiUrl(ApiUrl) + QString::fromLatin1(OpenApiEndpointPath));
}

QUrl GptSovitsProcessManager::BuildExitControlEndpoint(const QString& ApiUrl)
{
    QUrl Endpoint(NormalizeGptSovitsApiUrl(ApiUrl) + QString::fromLatin1(ControlEndpointPath));
    QUrlQuery Query;
    Query.addQueryItem(QStringLiteral("command"), QStringLiteral("exit"));
    Endpoint.setQuery(Query);
    return Endpoint;
}

QString GptSovitsProcessManager::BuildCommandLine(const QString& Program, const QStringList& Arguments)
{
    QStringList Parts;
    Parts.reserve(Arguments.size() + 1);
    Parts.append(QDir::toNativeSeparators(Program));
    for (const QString& Argument : Arguments)
    {
        const QString NativeArgument = ToDisplayArgument(Argument);
        Parts.append(NativeArgument.contains(QLatin1Char(' '))
            ? QStringLiteral("\"%1\"").arg(NativeArgument)
            : NativeArgument);
    }

    return Parts.join(QLatin1Char(' '));
}

QString GptSovitsProcessManager::BuildLastProcessOutputSummary() const
{
    return LastProcessOutputLines.join(QStringLiteral(" | ")).trimmed();
}

void GptSovitsProcessManager::SetRuntimeState(RuntimeState State, const QString& Message)
{
    const QString TrimmedMessage = Message.trimmed();
    if (CurrentRuntimeState == State && RuntimeStateMessage == TrimmedMessage)
    {
        return;
    }

    CurrentRuntimeState = State;
    RuntimeStateMessage = TrimmedMessage;
    emit RuntimeStateChanged();
}

void GptSovitsProcessManager::StartReadinessPolling()
{
    ++ReadinessToken;
    ReadinessElapsedMs = 0;
    SetRuntimeState(RuntimeState::Checking);
    PollReadiness(ReadinessToken);
}

void GptSovitsProcessManager::PollReadiness(int Token)
{
    if (Token != ReadinessToken || Process.state() == QProcess::NotRunning || CurrentConfig.ApiUrl.isEmpty())
    {
        return;
    }

    emit ServerReadinessChecking(CurrentConfig.ApiUrl, ReadinessElapsedMs);

    QNetworkRequest Request(BuildOpenApiEndpoint(CurrentConfig.ApiUrl));
    Request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply* Reply = NetworkManager.get(Request);
    QTimer::singleShot(ReadinessRequestTimeoutMs, Reply, [Reply]()
    {
        if (Reply->isRunning())
        {
            Reply->abort();
        }
    });

    connect(Reply, &QNetworkReply::finished, this, [this, Reply, Token]()
    {
        HandleReadinessReply(Reply, Token);
    });
}

void GptSovitsProcessManager::HandleReadinessReply(QNetworkReply* Reply, int Token)
{
    const auto DeleteReply = qScopeGuard([Reply]()
    {
        Reply->deleteLater();
    });

    if (Token != ReadinessToken)
    {
        return;
    }

    const int HttpStatusCode = Reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (Reply->error() == QNetworkReply::NoError && HttpStatusCode >= 200 && HttpStatusCode < 300)
    {
        bApiReady = true;
        SetRuntimeState(RuntimeState::Ready);
        emit ServerReady(CurrentConfig.ApiUrl);
        RestartIdleReleaseTimer();
        return;
    }

    const QString Message = Reply->error() == QNetworkReply::NoError
        ? QStringLiteral("HTTP status %1").arg(HttpStatusCode)
        : Reply->errorString();
    ReadinessElapsedMs += ReadinessPollIntervalMs;
    if (ReadinessElapsedMs >= ReadinessTimeoutMs)
    {
        SetRuntimeState(RuntimeState::Failed, Message);
        emit ServerReadinessFailed(
            CurrentConfig.ApiUrl,
            QStringLiteral("GPT-SoVITS API did not become ready within %1 seconds. Last error: %2")
                .arg(ReadinessTimeoutMs / 1000)
                .arg(Message));
        return;
    }

    QTimer::singleShot(ReadinessPollIntervalMs, this, [this, Token]()
    {
        PollReadiness(Token);
    });
}

void GptSovitsProcessManager::RestartIdleReleaseTimer()
{
    IdleReleaseTimer.stop();
    const GptSovitsIdleReleaseSchedule Schedule = GptSovitsLifecyclePolicy::BuildIdleReleaseSchedule(
        CurrentConfig.bEnabled,
        CurrentConfig.bReleaseWhenIdle,
        bReadingActive,
        Process.state() != QProcess::NotRunning,
        CurrentConfig.IdleTimeoutMinutes);
    if (!Schedule.bShouldSchedule)
    {
        return;
    }

    IdleReleaseTimer.start(Schedule.DelayMs);
    emit ServerIdleReleaseScheduled(CurrentConfig.ApiUrl, Schedule.TimeoutMinutes);
}

void GptSovitsProcessManager::RequestGracefulShutdown()
{
    if (CurrentConfig.ApiUrl.isEmpty())
    {
        return;
    }

    QNetworkRequest Request(BuildExitControlEndpoint(CurrentConfig.ApiUrl));
    QNetworkReply* Reply = NetworkManager.get(Request);
    QEventLoop Loop;
    QTimer TimeoutTimer;
    TimeoutTimer.setSingleShot(true);
    connect(Reply, &QNetworkReply::finished, &Loop, &QEventLoop::quit);
    connect(&TimeoutTimer, &QTimer::timeout, &Loop, &QEventLoop::quit);
    TimeoutTimer.start(GptSovitsLifecyclePolicy::GracefulShutdownTimeoutMs);
    Loop.exec();
    if (Reply->isRunning())
    {
        Reply->abort();
    }
    delete Reply;

    if (Process.state() != QProcess::NotRunning)
    {
        Process.waitForFinished(GptSovitsLifecyclePolicy::GracefulShutdownTimeoutMs);
    }
}

void GptSovitsProcessManager::ForceTerminateProcessTree(qint64 ProcessId)
{
    if (ProcessId <= 0)
    {
        return;
    }

    QProcess TaskKill;
    TaskKill.start(
        QStringLiteral("taskkill.exe"),
        {
            QStringLiteral("/PID"),
            QString::number(ProcessId),
            QStringLiteral("/T"),
            QStringLiteral("/F")
        });
    TaskKill.waitForFinished(GptSovitsLifecyclePolicy::ProcessTreeKillTimeoutMs);
}
}
