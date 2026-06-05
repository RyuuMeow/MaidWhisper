#include "core/config/runtime_paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QStringList>
#include <QtGlobal>

namespace MaidWhisper::Core
{
namespace
{
constexpr char DataDirectoryEnvironmentVariable[]   = "MAIDWHISPER_DATA_DIR";
constexpr char ModelsDirectoryEnvironmentVariable[] = "MAIDWHISPER_MODELS_DIR";
constexpr char ServerDirectoryEnvironmentVariable[] = "MAIDWHISPER_SERVER_DIR";
constexpr char PythonEnvironmentVariable[]          = "MAIDWHISPER_PYTHON";

QString ReadPathEnvironmentVariable(const char* VariableName)
{
    const QString Value = qEnvironmentVariable(VariableName).trimmed();
    return Value.isEmpty() ? QString() : QDir::cleanPath(Value);
}

QString FindFirstExistingFile(const QStringList& CandidatePaths)
{
    for (const QString& CandidatePath : CandidatePaths)
    {
        if (CandidatePath.trimmed().isEmpty())
        {
            continue;
        }

        const QFileInfo CandidateInfo(CandidatePath);
        if (CandidateInfo.exists() && CandidateInfo.isFile())
        {
            return CandidateInfo.absoluteFilePath();
        }
    }

    return QString();
}
}

QString RuntimePaths::BuildUserDataRootPath()
{
    const QString OverridePath = ReadPathEnvironmentVariable(DataDirectoryEnvironmentVariable);
    if (!OverridePath.isEmpty())
    {
        return OverridePath;
    }

    QString DataPath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (DataPath.isEmpty())
    {
        DataPath = QDir::homePath() + QStringLiteral("/.maidwhisper");
    }

    return QDir::cleanPath(DataPath);
}

QString RuntimePaths::BuildModelsRootPath()
{
    const QString OverridePath = ReadPathEnvironmentVariable(ModelsDirectoryEnvironmentVariable);
    return OverridePath.isEmpty()
        ? QDir(BuildUserDataRootPath()).filePath(QStringLiteral("models"))
        : OverridePath;
}

QString RuntimePaths::BuildGeneratedAudioCachePath()
{
    return QDir(BuildUserDataRootPath()).filePath(QStringLiteral("cache/audio"));
}

QString RuntimePaths::BuildGptSovitsProvisionFilePath()
{
    return QDir(BuildUserDataRootPath()).filePath(QStringLiteral("provisioning/gpt-sovits.json"));
}

QString RuntimePaths::ResolveServerScriptPath()
{
    const QString ServerDirectoryOverride = ReadPathEnvironmentVariable(ServerDirectoryEnvironmentVariable);
    const QString ApplicationDirectory = QCoreApplication::applicationDirPath();
    QStringList PackagedCandidates;
    if (!ServerDirectoryOverride.isEmpty())
    {
        PackagedCandidates.append(QDir(ServerDirectoryOverride).filePath(QStringLiteral("run_server.py")));
    }
    PackagedCandidates.append(
    {
        QDir(ApplicationDirectory).filePath(QStringLiteral("runtime/server/run_server.py")),
        QDir(ApplicationDirectory).filePath(QStringLiteral("server/run_server.py"))
    });

    const QString PackagedScriptPath = FindFirstExistingFile(PackagedCandidates);
    if (!PackagedScriptPath.isEmpty())
    {
        return PackagedScriptPath;
    }

    const QString RelativeScriptPath = QStringLiteral("server/run_server.py");
    const QString FromApplicationDirectory = FindFileUpwards(ApplicationDirectory, RelativeScriptPath);
    if (!FromApplicationDirectory.isEmpty())
    {
        return FromApplicationDirectory;
    }

    return FindFileUpwards(QDir::currentPath(), RelativeScriptPath);
}

QString RuntimePaths::ResolveBridgeScriptPath(const QString& ServerScriptPath)
{
    const QFileInfo ServerScriptInfo(ServerScriptPath);
    if (!ServerScriptInfo.exists())
    {
        return QString();
    }

    const QString BridgeScriptPath = QDir(ServerScriptInfo.absolutePath()).filePath(
        QStringLiteral("src/bridges/gpt_sovits_bridge.py"));
    const QFileInfo BridgeScriptInfo(BridgeScriptPath);
    return BridgeScriptInfo.exists() && BridgeScriptInfo.isFile()
        ? BridgeScriptInfo.absoluteFilePath()
        : QString();
}

QString RuntimePaths::ResolvePythonExecutable()
{
    const QString PythonOverride = ReadPathEnvironmentVariable(PythonEnvironmentVariable);
    if (!PythonOverride.isEmpty())
    {
        return PythonOverride;
    }

    const QString ApplicationDirectory = QCoreApplication::applicationDirPath();
    const QString PackagedPython = FindFirstExistingFile(
    {
        QDir(ApplicationDirectory).filePath(QStringLiteral("runtime/python/python.exe")),
        QDir(ApplicationDirectory).filePath(QStringLiteral("python/python.exe"))
    });

    return PackagedPython.isEmpty() ? QStringLiteral("python") : PackagedPython;
}

QString RuntimePaths::FindFileUpwards(const QString& StartPath, const QString& RelativeFilePath)
{
    QDir Directory(StartPath);
    for (int Depth = 0; Depth < 8; ++Depth)
    {
        const QString CandidatePath = Directory.filePath(RelativeFilePath);
        const QFileInfo CandidateInfo(CandidatePath);
        if (CandidateInfo.exists() && CandidateInfo.isFile())
        {
            return CandidateInfo.absoluteFilePath();
        }

        if (!Directory.cdUp())
        {
            break;
        }
    }

    return QString();
}
}
