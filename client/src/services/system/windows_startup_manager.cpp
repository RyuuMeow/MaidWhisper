#include "services/system/windows_startup_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>

namespace MaidWhisper::Services
{
namespace
{
constexpr char RegistryPath[] = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr char RegistryValueName[] = "MaidWhisper";
}

bool WindowsStartupManager::Apply(bool bShouldStartWithWindows)
{
    LastError.clear();

    QSettings Registry(QString::fromLatin1(RegistryPath), QSettings::NativeFormat);
    if (bShouldStartWithWindows)
    {
        Registry.setValue(QString::fromLatin1(RegistryValueName), BuildStartupCommand());
    }
    else
    {
        Registry.remove(QString::fromLatin1(RegistryValueName));
    }

    Registry.sync();
    if (Registry.status() != QSettings::NoError)
    {
        LastError = QStringLiteral("Failed to update Windows startup registration.");
        return false;
    }

    return true;
}

QString WindowsStartupManager::GetLastError() const
{
    return LastError;
}

QString WindowsStartupManager::BuildStartupCommand()
{
    return QStringLiteral("\"%1\"")
        .arg(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()));
}
}
