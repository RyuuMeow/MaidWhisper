#include "services/settings/llm_credential_repository.h"

#include <QByteArray>

#include <windows.h>
#include <wincred.h>

namespace MaidWhisper::Services
{
namespace
{
constexpr int MaximumCredentialBlobSize = 5120;

QString BuildWindowsCredentialError(const QString& Action, DWORD ErrorCode)
{
    return QStringLiteral("%1 failed with Windows error %2.").arg(Action).arg(ErrorCode);
}
}

LlmCredentialRepository::LlmCredentialRepository(const QString& CredentialTargetName)
    : TargetName(CredentialTargetName)
{
}

QString LlmCredentialRepository::LoadApiKey() const
{
    LastError.clear();

    PCREDENTIALW Credential = nullptr;
    if (!CredReadW(
        reinterpret_cast<LPCWSTR>(TargetName.utf16()),
        CRED_TYPE_GENERIC,
        0,
        &Credential))
    {
        const DWORD ErrorCode = ::GetLastError();
        if (ErrorCode != ERROR_NOT_FOUND)
        {
            LastError = BuildWindowsCredentialError(QStringLiteral("Reading LLM credential"), ErrorCode);
        }

        return QString();
    }

    const QByteArray ApiKeyBytes(
        reinterpret_cast<const char*>(Credential->CredentialBlob),
        static_cast<qsizetype>(Credential->CredentialBlobSize));
    CredFree(Credential);
    return QString::fromUtf8(ApiKeyBytes);
}

bool LlmCredentialRepository::SaveApiKey(const QString& ApiKey)
{
    LastError.clear();

    const QString NormalizedApiKey = ApiKey.trimmed();
    if (NormalizedApiKey.isEmpty())
    {
        if (CredDeleteW(
            reinterpret_cast<LPCWSTR>(TargetName.utf16()),
            CRED_TYPE_GENERIC,
            0))
        {
            return true;
        }

        const DWORD ErrorCode = ::GetLastError();
        if (ErrorCode == ERROR_NOT_FOUND)
        {
            return true;
        }

        LastError = BuildWindowsCredentialError(QStringLiteral("Deleting LLM credential"), ErrorCode);
        return false;
    }

    const QByteArray ApiKeyBytes = NormalizedApiKey.toUtf8();
    if (ApiKeyBytes.size() > MaximumCredentialBlobSize)
    {
        LastError = QStringLiteral("LLM credential exceeds the Windows Credential Manager size limit.");
        return false;
    }

    CREDENTIALW Credential{};
    Credential.Type              = CRED_TYPE_GENERIC;
    Credential.TargetName        = const_cast<LPWSTR>(reinterpret_cast<LPCWSTR>(TargetName.utf16()));
    Credential.CredentialBlobSize = static_cast<DWORD>(ApiKeyBytes.size());
    Credential.CredentialBlob    = reinterpret_cast<LPBYTE>(const_cast<char*>(ApiKeyBytes.constData()));
    Credential.Persist           = CRED_PERSIST_LOCAL_MACHINE;
    Credential.UserName          = const_cast<LPWSTR>(L"MaidWhisper");

    if (!CredWriteW(&Credential, 0))
    {
        LastError = BuildWindowsCredentialError(QStringLiteral("Saving LLM credential"), ::GetLastError());
        return false;
    }

    return true;
}

QString LlmCredentialRepository::GetLastError() const
{
    return LastError;
}

QString LlmCredentialRepository::BuildDefaultCredentialTargetName()
{
    return QStringLiteral("MaidWhisper/llm-api-key");
}
}
