#pragma once

#include <QString>

namespace MaidWhisper::Core
{
class RuntimePaths final
{
public:
    // === Writable User Data ===
    static QString BuildUserDataRootPath();
    static QString BuildModelsRootPath();
    static QString BuildGeneratedAudioCachePath();
    static QString BuildGptSovitsProvisionFilePath();

    // === Packaged Runtime Assets ===
    static QString ResolveServerScriptPath();
    static QString ResolveBridgeScriptPath(const QString& ServerScriptPath);
    static QString ResolvePythonExecutable();

private:
    static QString FindFileUpwards(const QString& StartPath, const QString& RelativeFilePath);
};
}
