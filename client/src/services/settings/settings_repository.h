#pragma once

#include "domain/settings/settings_data.h"
#include "services/settings/llm_credential_repository.h"

#include <QString>

namespace MaidWhisper::Services
{
class SettingsRepository final
{
public:
    // === Lifecycle ===
    explicit SettingsRepository(
        const QString& SettingsFilePath = BuildDefaultSettingsFilePath(),
        const QString& CredentialTargetName = LlmCredentialRepository::BuildDefaultCredentialTargetName(),
        const QString& GptSovitsProvisionFilePath = QString());

    // === Persistence ===
    Domain::SettingsData LoadOrDefault(const Domain::SettingsData& DefaultData) const;
    bool Save(const Domain::SettingsData& Data);
    bool TryApplyPendingGptSovitsProvision(Domain::SettingsData& Data);
    bool MarkGptSovitsProvisionApplied();

    // === State ===
    QString GetFilePath() const;
    QString GetLastError() const;

    // === Paths ===
    static QString BuildDefaultSettingsFilePath();
    static Domain::SettingsData LoadProductDefaults(const QString& ResourcePath = QString());

private:
    // === Serialization ===
    static Domain::SettingsData DeserializeSettings(const QByteArray& JsonBytes, const Domain::SettingsData& DefaultData, bool* bWasValid);
    static QByteArray SerializeSettings(const Domain::SettingsData& Data);

    // === State ===
    QString                 FilePath;
    QString                 GptSovitsProvisionFilePath;
    mutable QString         LastError;
    LlmCredentialRepository CredentialRepository;
};
}
