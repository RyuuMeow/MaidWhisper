#pragma once

#include <QString>

namespace MaidWhisper::Services
{
class WindowsStartupManager final
{
public:
    bool Apply(bool bShouldStartWithWindows);
    QString GetLastError() const;

    static QString BuildStartupCommand();

private:
    QString LastError;
};
}
