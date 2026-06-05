#pragma once

#include <QString>
#include <QStringList>

class QApplication;

namespace MaidWhisper::Services
{
class ApplicationRestartService final
{
public:
    static void WaitForPreviousInstanceExit(const QStringList& Arguments);
    static bool Restart(QApplication& App);

    static QString GetLastError();

private:
    static QString LastError;
};
}
