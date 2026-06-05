#include "services/system/application_restart_service.h"

#include <QApplication>
#include <QCoreApplication>
#include <QProcess>

#include <Windows.h>

#include <algorithm>

namespace MaidWhisper::Services
{
namespace
{
constexpr char RestartAfterPidPrefix[] = "--restart-after-pid=";

QStringList BuildRestartArguments()
{
    QStringList Arguments = QCoreApplication::arguments();
    if (!Arguments.isEmpty())
    {
        Arguments.removeFirst();
    }

    Arguments.erase(
        std::remove_if(
            Arguments.begin(),
            Arguments.end(),
            [](const QString& Argument)
            {
                return Argument.startsWith(QString::fromLatin1(RestartAfterPidPrefix));
            }),
        Arguments.end());
    Arguments.push_back(QStringLiteral("%1%2")
        .arg(QString::fromLatin1(RestartAfterPidPrefix))
        .arg(QCoreApplication::applicationPid()));
    return Arguments;
}
}

QString ApplicationRestartService::LastError;

void ApplicationRestartService::WaitForPreviousInstanceExit(const QStringList& Arguments)
{
    for (const QString& Argument : Arguments)
    {
        if (!Argument.startsWith(QString::fromLatin1(RestartAfterPidPrefix)))
        {
            continue;
        }

        bool bIsValidPid = false;
        const DWORD PreviousProcessId = Argument.mid(QString::fromLatin1(RestartAfterPidPrefix).length()).toULong(&bIsValidPid);
        if (!bIsValidPid || PreviousProcessId == 0 || PreviousProcessId == GetCurrentProcessId())
        {
            return;
        }

        HANDLE PreviousProcess = OpenProcess(SYNCHRONIZE, FALSE, PreviousProcessId);
        if (PreviousProcess == nullptr)
        {
            return;
        }

        WaitForSingleObject(PreviousProcess, INFINITE);
        CloseHandle(PreviousProcess);
        return;
    }
}

bool ApplicationRestartService::Restart(QApplication& App)
{
    LastError.clear();
    if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), BuildRestartArguments()))
    {
        LastError = QStringLiteral("Failed to launch the restarted MaidWhisper process.");
        return false;
    }

    App.quit();
    return true;
}

QString ApplicationRestartService::GetLastError()
{
    return LastError;
}
}
