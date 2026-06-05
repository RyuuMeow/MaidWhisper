#pragma once

#include "domain/model/model_library.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <vector>

namespace MaidWhisper::Services
{
class ModelLibraryRepository final
{
public:
    // === Lifecycle ===
    explicit ModelLibraryRepository(const QString& ModelsRootPath = BuildDefaultModelsRootPath());

    // === Library ===
    bool EnsureLibrary();
    std::vector<Domain::CharacterLibraryEntry> ScanCharacters();
    Domain::CharacterLibraryEntry CreateCharacter(const QString& DisplayName);
    bool DeleteCharacter(const QString& CharacterId);
    bool SaveMetadata(const Domain::CharacterModelMetadata& Metadata);
    bool ImportModelFile(const QString& CharacterId, const QString& LanguageCode, const QString& SourceFilePath, Domain::CharacterModelMetadata* UpdatedMetadata);
    bool ImportVoiceFile(const QString& CharacterId, const QString& LanguageCode, const QString& SourceFilePath, Domain::CharacterModelMetadata* UpdatedMetadata);
    bool ImportVoiceFileForTone(const QString& CharacterId, const QString& LanguageCode, int ToneIndex, const QString& SourceFilePath, Domain::CharacterModelMetadata* UpdatedMetadata);

    // === Paths ===
    QString GetModelsRootPath() const;
    QString GetCharacterDirectoryPath(const QString& CharacterId) const;
    QString GetLanguageDirectoryPath(const QString& CharacterId, const QString& LanguageCode) const;
    static QString BuildDefaultModelsRootPath();
    static QStringList GetSupportedLanguageCodes();

    // === State ===
    QString GetLastError() const;

private:
    // === Metadata ===
    Domain::CharacterModelMetadata LoadOrCreateMetadata(const QString& CharacterDirectoryPath, const QString& CharacterId);
    Domain::CharacterModelMetadata ReconcileMetadataWithFiles(const QString& CharacterDirectoryPath, const Domain::CharacterModelMetadata& Metadata) const;
    bool EnsureCharacterDirectories(const QString& CharacterDirectoryPath) const;
    bool WriteMetadataFile(const QString& CharacterDirectoryPath, const Domain::CharacterModelMetadata& Metadata) const;
    bool CopyFileIntoLanguageDirectory(const QString& CharacterId, const QString& LanguageCode, const QString& SourceFilePath, QString* ImportedFileName) const;

    // === Serialization ===
    static Domain::CharacterModelMetadata BuildDefaultMetadata(const QString& CharacterId, const QString& DisplayName);
    static Domain::CharacterModelMetadata DeserializeMetadata(const QByteArray& JsonBytes, const Domain::CharacterModelMetadata& DefaultMetadata, bool* bWasValid);
    static QByteArray SerializeMetadata(const Domain::CharacterModelMetadata& Metadata);

    // === Ids ===
    QString GenerateUniqueCharacterId() const;
    QString BuildUniqueImportedFileName(const QString& TargetDirectoryPath, const QString& SourceFileName) const;

    // === State ===
    QString         RootPath;
    mutable QString LastError;
};
}
