#pragma once

#include <QString>

namespace MaidWhisper::Services
{
class LlmCredentialRepository final
{
public:
    explicit LlmCredentialRepository(const QString& CredentialTargetName = BuildDefaultCredentialTargetName());

    QString LoadApiKey() const;
    bool SaveApiKey(const QString& ApiKey);

    QString GetLastError() const;

    static QString BuildDefaultCredentialTargetName();

private:
    QString         TargetName;
    mutable QString LastError;
};
}
