#include "services/model/model_library_repository.h"

#include "core/config/runtime_paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QUuid>

#include <algorithm>
#include <cstddef>

namespace MaidWhisper::Services
{
namespace
{
constexpr int CurrentMetadataSchemaVersion = 1;

QString ReadString(const QJsonObject& Object, const QString& Key, const QString& Fallback)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isString() ? Value.toString() : Fallback;
}

int ReadInt(const QJsonObject& Object, const QString& Key, int Fallback)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isDouble() ? Value.toInt(Fallback) : Fallback;
}

double ReadDouble(const QJsonObject& Object, const QString& Key, double Fallback)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isDouble() ? Value.toDouble(Fallback) : Fallback;
}

QString BuildMetadataFilePath(const QString& CharacterDirectoryPath)
{
    return QDir(CharacterDirectoryPath).filePath(QStringLiteral("metadata.json"));
}

QJsonObject SerializeTone(const Domain::ModelToneMetadata& Tone)
{
    QJsonObject Object;
    Object.insert(QStringLiteral("toneId"), Tone.ToneId);
    Object.insert(QStringLiteral("displayName"), Tone.DisplayName);
    Object.insert(QStringLiteral("audioFile"), Tone.AudioFile);
    Object.insert(QStringLiteral("subtitleText"), Tone.SubtitleText);
    return Object;
}

Domain::ModelToneMetadata DeserializeTone(const QJsonObject& Object, int ToneIndex)
{
    Domain::ModelToneMetadata Tone;
    Tone.ToneId       = ReadString(Object, QStringLiteral("toneId"), QStringLiteral("tone-%1").arg(ToneIndex + 1, 3, 10, QLatin1Char('0')));
    Tone.DisplayName  = ReadString(Object, QStringLiteral("displayName"), QString());
    Tone.AudioFile    = ReadString(Object, QStringLiteral("audioFile"), QString());
    Tone.SubtitleText = ReadString(Object, QStringLiteral("subtitleText"), QString());
    return Tone;
}

QJsonObject SerializeLanguage(const Domain::LanguageModelMetadata& Language)
{
    QJsonObject Object;
    Object.insert(QStringLiteral("pthModelFile"), Language.PthModelFile);
    Object.insert(QStringLiteral("ckptModelFile"), Language.CkptModelFile);
    Object.insert(QStringLiteral("synthesisRate"), std::clamp(Language.SynthesisRate, 0.6, 1.5));
    Object.insert(QStringLiteral("voiceRate"), std::clamp(Language.VoiceRate, 0.6, 1.5));
    Object.insert(QStringLiteral("temperature"), std::clamp(Language.Temperature, 0.3, 1.3));

    QJsonArray TonesArray;
    for (const Domain::ModelToneMetadata& Tone : Language.Tones)
    {
        TonesArray.append(SerializeTone(Tone));
    }

    Object.insert(QStringLiteral("tones"), TonesArray);
    Object.insert(QStringLiteral("toneCount"), static_cast<int>(Language.Tones.size()));
    return Object;
}

Domain::LanguageModelMetadata DeserializeLanguage(const QJsonObject& Object)
{
    Domain::LanguageModelMetadata Language;
    Language.PthModelFile  = ReadString(Object, QStringLiteral("pthModelFile"), QString());
    Language.CkptModelFile = ReadString(Object, QStringLiteral("ckptModelFile"), QString());
    Language.SynthesisRate = std::clamp(ReadDouble(Object, QStringLiteral("synthesisRate"), 1.0), 0.6, 1.5);
    Language.VoiceRate     = std::clamp(ReadDouble(Object, QStringLiteral("voiceRate"), 1.0), 0.6, 1.5);
    Language.Temperature   = std::clamp(ReadDouble(Object, QStringLiteral("temperature"), 1.0), 0.3, 1.3);

    const QJsonArray TonesArray = Object.value(QStringLiteral("tones")).toArray();
    Language.Tones.reserve(static_cast<std::size_t>(TonesArray.size()));

    int ToneIndex = 0;
    for (const QJsonValue& ToneValue : TonesArray)
    {
        if (ToneValue.isObject())
        {
            Language.Tones.push_back(DeserializeTone(ToneValue.toObject(), ToneIndex));
        }
        ++ToneIndex;
    }

    return Language;
}

QStringList ListFilesByExtensions(const QString& DirectoryPath, const QStringList& Extensions)
{
    QStringList NameFilters;
    for (const QString& Extension : Extensions)
    {
        NameFilters.push_back(QStringLiteral("*.%1").arg(Extension));
    }

    const QDir Directory(DirectoryPath);
    const QFileInfoList Files = Directory.entryInfoList(NameFilters, QDir::Files, QDir::Name);

    QStringList FileNames;
    FileNames.reserve(Files.size());
    for (const QFileInfo& FileInfo : Files)
    {
        FileNames.push_back(FileInfo.fileName());
    }

    return FileNames;
}

bool bRelativeFileExists(const QString& DirectoryPath, const QString& FileName)
{
    if (FileName.trimmed().isEmpty() || QFileInfo(FileName).isAbsolute())
    {
        return false;
    }

    const QFileInfo FileInfo(QDir(DirectoryPath).filePath(FileName));
    return FileInfo.exists() && FileInfo.isFile();
}

QString BuildToneId(int ToneIndex)
{
    return QStringLiteral("tone-%1").arg(ToneIndex + 1, 3, 10, QLatin1Char('0'));
}

QString BuildToneDisplayName(const QString& AudioFile)
{
    const QString BaseName = QFileInfo(AudioFile).completeBaseName().trimmed();
    return BaseName.isEmpty() ? QStringLiteral("Voice") : BaseName;
}
}

ModelLibraryRepository::ModelLibraryRepository(const QString& ModelsRootPath)
    : RootPath(QDir::fromNativeSeparators(ModelsRootPath))
{
}

bool ModelLibraryRepository::EnsureLibrary()
{
    LastError.clear();

    QDir RootDirectory(RootPath);
    if (RootDirectory.exists())
    {
        return true;
    }

    if (!RootDirectory.mkpath(QStringLiteral(".")))
    {
        LastError = QStringLiteral("Failed to create models directory: %1").arg(RootPath);
        return false;
    }

    return true;
}

std::vector<Domain::CharacterLibraryEntry> ModelLibraryRepository::ScanCharacters()
{
    std::vector<Domain::CharacterLibraryEntry> Entries;
    LastError.clear();

    if (!EnsureLibrary())
    {
        return Entries;
    }

    const QDir RootDirectory(RootPath);
    const QFileInfoList CharacterDirectories = RootDirectory.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    Entries.reserve(static_cast<std::size_t>(CharacterDirectories.size()));

    for (const QFileInfo& DirectoryInfo : CharacterDirectories)
    {
        const QString CharacterId = DirectoryInfo.fileName();
        const QString CharacterDirectoryPath = DirectoryInfo.absoluteFilePath();
        if (!EnsureCharacterDirectories(CharacterDirectoryPath))
        {
            continue;
        }

        Domain::CharacterModelMetadata Metadata = LoadOrCreateMetadata(CharacterDirectoryPath, CharacterId);
        const Domain::CharacterModelMetadata ReconciledMetadata = ReconcileMetadataWithFiles(CharacterDirectoryPath, Metadata);
        if (SerializeMetadata(Metadata) != SerializeMetadata(ReconciledMetadata))
        {
            WriteMetadataFile(CharacterDirectoryPath, ReconciledMetadata);
            Metadata = ReconciledMetadata;
        }

        Domain::CharacterLibraryEntry Entry;
        Entry.CharacterId = Metadata.CharacterId;
        Entry.DisplayName = Metadata.DisplayName;
        Entry.RootPath    = CharacterDirectoryPath;
        Entry.Metadata    = Metadata;
        Entries.push_back(Entry);
    }

    return Entries;
}

Domain::CharacterLibraryEntry ModelLibraryRepository::CreateCharacter(const QString& DisplayName)
{
    LastError.clear();

    Domain::CharacterLibraryEntry Entry;
    if (!EnsureLibrary())
    {
        return Entry;
    }

    const QString CharacterId = GenerateUniqueCharacterId();
    const QString CharacterDirectoryPath = GetCharacterDirectoryPath(CharacterId);

    QDir RootDirectory(RootPath);
    if (!RootDirectory.mkpath(CharacterId))
    {
        LastError = QStringLiteral("Failed to create character directory: %1").arg(CharacterDirectoryPath);
        return Entry;
    }

    if (!EnsureCharacterDirectories(CharacterDirectoryPath))
    {
        return Entry;
    }

    const QString EffectiveDisplayName = DisplayName.trimmed().isEmpty() ? QStringLiteral("NewCharacter") : DisplayName.trimmed();
    const Domain::CharacterModelMetadata Metadata = BuildDefaultMetadata(CharacterId, EffectiveDisplayName);
    if (!WriteMetadataFile(CharacterDirectoryPath, Metadata))
    {
        return Entry;
    }

    Entry.CharacterId = Metadata.CharacterId;
    Entry.DisplayName = Metadata.DisplayName;
    Entry.RootPath    = CharacterDirectoryPath;
    Entry.Metadata    = Metadata;
    return Entry;
}

bool ModelLibraryRepository::DeleteCharacter(const QString& CharacterId)
{
    LastError.clear();

    if (CharacterId.trimmed().isEmpty())
    {
        LastError = QStringLiteral("Cannot delete model character without characterId.");
        return false;
    }

    const QFileInfo RootInfo(RootPath);
    const QFileInfo CharacterInfo(GetCharacterDirectoryPath(CharacterId));
    const QString RootDirectoryPath = QDir::cleanPath(RootInfo.absoluteFilePath());
    const QString CharacterDirectoryPath = QDir::cleanPath(CharacterInfo.absoluteFilePath());

    if (!CharacterDirectoryPath.startsWith(RootDirectoryPath + QStringLiteral("/")))
    {
        LastError = QStringLiteral("Refusing to delete path outside model library: %1").arg(CharacterDirectoryPath);
        return false;
    }

    QDir CharacterDirectory(CharacterDirectoryPath);
    if (!CharacterDirectory.exists())
    {
        return true;
    }

    if (!CharacterDirectory.removeRecursively())
    {
        LastError = QStringLiteral("Failed to remove character directory: %1").arg(CharacterDirectoryPath);
        return false;
    }

    return true;
}

bool ModelLibraryRepository::SaveMetadata(const Domain::CharacterModelMetadata& Metadata)
{
    LastError.clear();

    if (Metadata.CharacterId.trimmed().isEmpty())
    {
        LastError = QStringLiteral("Cannot save model metadata without characterId.");
        return false;
    }

    const QString CharacterDirectoryPath = GetCharacterDirectoryPath(Metadata.CharacterId);
    if (!EnsureCharacterDirectories(CharacterDirectoryPath))
    {
        return false;
    }

    return WriteMetadataFile(CharacterDirectoryPath, Metadata);
}

bool ModelLibraryRepository::ImportModelFile(
    const QString& CharacterId,
    const QString& LanguageCode,
    const QString& SourceFilePath,
    Domain::CharacterModelMetadata* UpdatedMetadata)
{
    LastError.clear();

    const QString Suffix = QFileInfo(SourceFilePath).suffix().toLower();
    if (Suffix != QStringLiteral("pth") && Suffix != QStringLiteral("ckpt"))
    {
        LastError = QStringLiteral("Unsupported model file type: %1").arg(SourceFilePath);
        return false;
    }

    QString ImportedFileName;
    if (!CopyFileIntoLanguageDirectory(CharacterId, LanguageCode, SourceFilePath, &ImportedFileName))
    {
        return false;
    }

    const QString CharacterDirectoryPath = GetCharacterDirectoryPath(CharacterId);
    Domain::CharacterModelMetadata Metadata = LoadOrCreateMetadata(CharacterDirectoryPath, CharacterId);
    Domain::LanguageModelMetadata& Language = Metadata.Languages[LanguageCode];
    if (Suffix == QStringLiteral("pth"))
    {
        Language.PthModelFile = ImportedFileName;
    }
    else
    {
        Language.CkptModelFile = ImportedFileName;
    }

    if (!WriteMetadataFile(CharacterDirectoryPath, Metadata))
    {
        return false;
    }

    if (UpdatedMetadata != nullptr)
    {
        *UpdatedMetadata = Metadata;
    }

    return true;
}

bool ModelLibraryRepository::ImportVoiceFile(
    const QString& CharacterId,
    const QString& LanguageCode,
    const QString& SourceFilePath,
    Domain::CharacterModelMetadata* UpdatedMetadata)
{
    return ImportVoiceFileForTone(CharacterId, LanguageCode, -1, SourceFilePath, UpdatedMetadata);
}

bool ModelLibraryRepository::ImportVoiceFileForTone(
    const QString& CharacterId,
    const QString& LanguageCode,
    int ToneIndex,
    const QString& SourceFilePath,
    Domain::CharacterModelMetadata* UpdatedMetadata)
{
    LastError.clear();

    const QString Suffix = QFileInfo(SourceFilePath).suffix().toLower();
    if (Suffix != QStringLiteral("wav") && Suffix != QStringLiteral("mp3"))
    {
        LastError = QStringLiteral("Unsupported voice file type: %1").arg(SourceFilePath);
        return false;
    }

    QString ImportedFileName;
    if (!CopyFileIntoLanguageDirectory(CharacterId, LanguageCode, SourceFilePath, &ImportedFileName))
    {
        return false;
    }

    const QString CharacterDirectoryPath = GetCharacterDirectoryPath(CharacterId);
    Domain::CharacterModelMetadata Metadata = LoadOrCreateMetadata(CharacterDirectoryPath, CharacterId);
    Domain::LanguageModelMetadata& Language = Metadata.Languages[LanguageCode];

    if (ToneIndex >= 0 && ToneIndex < static_cast<int>(Language.Tones.size()))
    {
        Domain::ModelToneMetadata& Tone = Language.Tones[static_cast<std::size_t>(ToneIndex)];
        Tone.DisplayName = Tone.DisplayName.trimmed().isEmpty() ? QFileInfo(SourceFilePath).completeBaseName() : Tone.DisplayName;
        Tone.AudioFile   = ImportedFileName;
    }
    else
    {
        Domain::ModelToneMetadata Tone;
        Tone.ToneId      = QStringLiteral("tone-%1").arg(static_cast<int>(Language.Tones.size()) + 1, 3, 10, QLatin1Char('0'));
        Tone.DisplayName = QFileInfo(SourceFilePath).completeBaseName();
        Tone.AudioFile   = ImportedFileName;
        Language.Tones.push_back(Tone);
    }

    if (!WriteMetadataFile(CharacterDirectoryPath, Metadata))
    {
        return false;
    }

    if (UpdatedMetadata != nullptr)
    {
        *UpdatedMetadata = Metadata;
    }

    return true;
}

QString ModelLibraryRepository::GetModelsRootPath() const
{
    return RootPath;
}

QString ModelLibraryRepository::GetCharacterDirectoryPath(const QString& CharacterId) const
{
    return QDir(RootPath).filePath(CharacterId);
}

QString ModelLibraryRepository::GetLanguageDirectoryPath(const QString& CharacterId, const QString& LanguageCode) const
{
    return QDir(GetCharacterDirectoryPath(CharacterId)).filePath(LanguageCode);
}

QString ModelLibraryRepository::BuildDefaultModelsRootPath()
{
    return Core::RuntimePaths::BuildModelsRootPath();
}

QStringList ModelLibraryRepository::GetSupportedLanguageCodes()
{
    return { QStringLiteral("zh"), QStringLiteral("en"), QStringLiteral("ja") };
}

QString ModelLibraryRepository::GetLastError() const
{
    return LastError;
}

Domain::CharacterModelMetadata ModelLibraryRepository::LoadOrCreateMetadata(
    const QString& CharacterDirectoryPath,
    const QString& CharacterId)
{
    const QString MetadataFilePath = BuildMetadataFilePath(CharacterDirectoryPath);
    const Domain::CharacterModelMetadata DefaultMetadata = BuildDefaultMetadata(CharacterId, CharacterId);

    QFile File(MetadataFilePath);
    if (!File.exists())
    {
        WriteMetadataFile(CharacterDirectoryPath, DefaultMetadata);
        return DefaultMetadata;
    }

    if (!File.open(QIODevice::ReadOnly))
    {
        LastError = File.errorString();
        return DefaultMetadata;
    }

    bool bWasValid = false;
    Domain::CharacterModelMetadata Metadata = DeserializeMetadata(File.readAll(), DefaultMetadata, &bWasValid);
    if (!bWasValid)
    {
        WriteMetadataFile(CharacterDirectoryPath, DefaultMetadata);
        return DefaultMetadata;
    }

    bool bNeedsRewrite = false;
    if (Metadata.CharacterId.trimmed() != CharacterId)
    {
        Metadata.CharacterId = CharacterId;
        bNeedsRewrite        = true;
    }

    if (Metadata.DisplayName.trimmed().isEmpty())
    {
        Metadata.DisplayName = CharacterId;
        bNeedsRewrite        = true;
    }

    for (const QString& LanguageCode : GetSupportedLanguageCodes())
    {
        if (!Metadata.Languages.contains(LanguageCode))
        {
            Metadata.Languages.insert(LanguageCode, Domain::LanguageModelMetadata {});
            bNeedsRewrite = true;
        }
    }

    if (bNeedsRewrite)
    {
        WriteMetadataFile(CharacterDirectoryPath, Metadata);
    }

    return Metadata;
}

Domain::CharacterModelMetadata ModelLibraryRepository::ReconcileMetadataWithFiles(
    const QString& CharacterDirectoryPath,
    const Domain::CharacterModelMetadata& Metadata) const
{
    Domain::CharacterModelMetadata ReconciledMetadata = Metadata;

    for (const QString& LanguageCode : GetSupportedLanguageCodes())
    {
        const QString LanguageDirectoryPath = QDir(CharacterDirectoryPath).filePath(LanguageCode);
        Domain::LanguageModelMetadata& Language = ReconciledMetadata.Languages[LanguageCode];

        const QStringList PthFiles = ListFilesByExtensions(LanguageDirectoryPath, { QStringLiteral("pth") });
        if (!Language.PthModelFile.isEmpty() && !bRelativeFileExists(LanguageDirectoryPath, Language.PthModelFile))
        {
            Language.PthModelFile.clear();
        }
        if (Language.PthModelFile.isEmpty() && !PthFiles.isEmpty())
        {
            Language.PthModelFile = PthFiles.first();
        }

        const QStringList CkptFiles = ListFilesByExtensions(LanguageDirectoryPath, { QStringLiteral("ckpt") });
        if (!Language.CkptModelFile.isEmpty() && !bRelativeFileExists(LanguageDirectoryPath, Language.CkptModelFile))
        {
            Language.CkptModelFile.clear();
        }
        if (Language.CkptModelFile.isEmpty() && !CkptFiles.isEmpty())
        {
            Language.CkptModelFile = CkptFiles.first();
        }

        const QStringList AudioFiles = ListFilesByExtensions(LanguageDirectoryPath, { QStringLiteral("wav"), QStringLiteral("mp3") });
        QSet<QString> ReferencedAudioFiles;
        std::vector<Domain::ModelToneMetadata> ReconciledTones;
        ReconciledTones.reserve(Language.Tones.size() + static_cast<std::size_t>(AudioFiles.size()));

        for (int ToneIndex = 0; ToneIndex < static_cast<int>(Language.Tones.size()); ++ToneIndex)
        {
            Domain::ModelToneMetadata Tone = Language.Tones[static_cast<std::size_t>(ToneIndex)];
            if (Tone.ToneId.trimmed().isEmpty())
            {
                Tone.ToneId = BuildToneId(static_cast<int>(ReconciledTones.size()));
            }

            if (!Tone.AudioFile.isEmpty() && !bRelativeFileExists(LanguageDirectoryPath, Tone.AudioFile))
            {
                Tone.AudioFile.clear();
            }

            if (Tone.DisplayName.trimmed().isEmpty() && !Tone.AudioFile.isEmpty())
            {
                Tone.DisplayName = BuildToneDisplayName(Tone.AudioFile);
            }

            if (!Tone.AudioFile.isEmpty())
            {
                ReferencedAudioFiles.insert(Tone.AudioFile);
            }

            ReconciledTones.push_back(Tone);
        }

        for (const QString& AudioFile : AudioFiles)
        {
            if (ReferencedAudioFiles.contains(AudioFile))
            {
                continue;
            }

            Domain::ModelToneMetadata Tone;
            Tone.ToneId      = BuildToneId(static_cast<int>(ReconciledTones.size()));
            Tone.DisplayName = BuildToneDisplayName(AudioFile);
            Tone.AudioFile   = AudioFile;
            ReconciledTones.push_back(Tone);
        }

        Language.Tones = ReconciledTones;
    }

    return ReconciledMetadata;
}

bool ModelLibraryRepository::EnsureCharacterDirectories(const QString& CharacterDirectoryPath) const
{
    QDir CharacterDirectory(CharacterDirectoryPath);
    if (!CharacterDirectory.exists() && !CharacterDirectory.mkpath(QStringLiteral(".")))
    {
        LastError = QStringLiteral("Failed to create character directory: %1").arg(CharacterDirectoryPath);
        return false;
    }

    for (const QString& LanguageCode : GetSupportedLanguageCodes())
    {
        if (!CharacterDirectory.mkpath(LanguageCode))
        {
            LastError = QStringLiteral("Failed to create language directory: %1").arg(CharacterDirectory.filePath(LanguageCode));
            return false;
        }
    }

    return true;
}

bool ModelLibraryRepository::WriteMetadataFile(
    const QString& CharacterDirectoryPath,
    const Domain::CharacterModelMetadata& Metadata) const
{
    const QString MetadataFilePath = BuildMetadataFilePath(CharacterDirectoryPath);

    QSaveFile File(MetadataFilePath);
    if (!File.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        LastError = File.errorString();
        return false;
    }

    File.write(SerializeMetadata(Metadata));
    if (!File.commit())
    {
        LastError = File.errorString();
        return false;
    }

    return true;
}

bool ModelLibraryRepository::CopyFileIntoLanguageDirectory(
    const QString& CharacterId,
    const QString& LanguageCode,
    const QString& SourceFilePath,
    QString* ImportedFileName) const
{
    const QFileInfo SourceFileInfo(SourceFilePath);
    if (!SourceFileInfo.exists() || !SourceFileInfo.isFile())
    {
        LastError = QStringLiteral("Source file does not exist: %1").arg(SourceFilePath);
        return false;
    }

    if (!GetSupportedLanguageCodes().contains(LanguageCode))
    {
        LastError = QStringLiteral("Unsupported language code: %1").arg(LanguageCode);
        return false;
    }

    const QString CharacterDirectoryPath = GetCharacterDirectoryPath(CharacterId);
    if (!EnsureCharacterDirectories(CharacterDirectoryPath))
    {
        return false;
    }

    const QString TargetDirectoryPath = GetLanguageDirectoryPath(CharacterId, LanguageCode);
    const QString TargetFileName = BuildUniqueImportedFileName(TargetDirectoryPath, SourceFileInfo.fileName());
    const QString TargetFilePath = QDir(TargetDirectoryPath).filePath(TargetFileName);

    if (QFileInfo(SourceFileInfo.absoluteFilePath()).absoluteFilePath() != QFileInfo(TargetFilePath).absoluteFilePath())
    {
        if (!QFile::copy(SourceFileInfo.absoluteFilePath(), TargetFilePath))
        {
            LastError = QStringLiteral("Failed to copy file to model library: %1").arg(TargetFilePath);
            return false;
        }
    }

    if (ImportedFileName != nullptr)
    {
        *ImportedFileName = TargetFileName;
    }

    return true;
}

Domain::CharacterModelMetadata ModelLibraryRepository::BuildDefaultMetadata(
    const QString& CharacterId,
    const QString& DisplayName)
{
    Domain::CharacterModelMetadata Metadata;
    Metadata.SchemaVersion = CurrentMetadataSchemaVersion;
    Metadata.CharacterId   = CharacterId;
    Metadata.DisplayName   = DisplayName;
    Metadata.Personality   = QString();

    for (const QString& LanguageCode : GetSupportedLanguageCodes())
    {
        Metadata.Languages.insert(LanguageCode, Domain::LanguageModelMetadata {});
    }

    return Metadata;
}

Domain::CharacterModelMetadata ModelLibraryRepository::DeserializeMetadata(
    const QByteArray& JsonBytes,
    const Domain::CharacterModelMetadata& DefaultMetadata,
    bool* bWasValid)
{
    QJsonParseError ParseError;
    const QJsonDocument Document = QJsonDocument::fromJson(JsonBytes, &ParseError);
    if (ParseError.error != QJsonParseError::NoError || !Document.isObject())
    {
        if (bWasValid != nullptr)
        {
            *bWasValid = false;
        }
        return DefaultMetadata;
    }

    const QJsonObject Root = Document.object();

    Domain::CharacterModelMetadata Metadata;
    Metadata.SchemaVersion = ReadInt(Root, QStringLiteral("schemaVersion"), CurrentMetadataSchemaVersion);
    Metadata.CharacterId   = ReadString(Root, QStringLiteral("characterId"), DefaultMetadata.CharacterId);
    Metadata.DisplayName   = ReadString(Root, QStringLiteral("displayName"), DefaultMetadata.DisplayName);
    Metadata.Personality   = ReadString(Root, QStringLiteral("personality"), DefaultMetadata.Personality);

    const QJsonObject LanguagesObject = Root.value(QStringLiteral("languages")).toObject();
    for (const QString& LanguageCode : LanguagesObject.keys())
    {
        const QJsonValue LanguageValue = LanguagesObject.value(LanguageCode);
        if (LanguageValue.isObject())
        {
            Metadata.Languages.insert(LanguageCode, DeserializeLanguage(LanguageValue.toObject()));
        }
    }

    for (const QString& LanguageCode : GetSupportedLanguageCodes())
    {
        if (!Metadata.Languages.contains(LanguageCode))
        {
            Metadata.Languages.insert(LanguageCode, Domain::LanguageModelMetadata {});
        }
    }

    if (bWasValid != nullptr)
    {
        *bWasValid = true;
    }

    return Metadata;
}

QByteArray ModelLibraryRepository::SerializeMetadata(const Domain::CharacterModelMetadata& Metadata)
{
    QJsonObject Root;
    Root.insert(QStringLiteral("schemaVersion"), Metadata.SchemaVersion);
    Root.insert(QStringLiteral("characterId"), Metadata.CharacterId);
    Root.insert(QStringLiteral("displayName"), Metadata.DisplayName);
    Root.insert(QStringLiteral("personality"), Metadata.Personality);

    QJsonObject LanguagesObject;
    for (const QString& LanguageCode : Metadata.Languages.keys())
    {
        LanguagesObject.insert(LanguageCode, SerializeLanguage(Metadata.Languages.value(LanguageCode)));
    }

    Root.insert(QStringLiteral("languages"), LanguagesObject);

    const QJsonDocument Document(Root);
    return Document.toJson(QJsonDocument::Indented);
}

QString ModelLibraryRepository::GenerateUniqueCharacterId() const
{
    QString CharacterId;
    do
    {
        const QString Uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
        CharacterId = QStringLiteral("character-%1").arg(Uuid.left(8));
    }
    while (QDir(GetCharacterDirectoryPath(CharacterId)).exists());

    return CharacterId;
}

QString ModelLibraryRepository::BuildUniqueImportedFileName(
    const QString& TargetDirectoryPath,
    const QString& SourceFileName) const
{
    const QFileInfo SourceFileInfo(SourceFileName);
    const QString BaseName = SourceFileInfo.completeBaseName().isEmpty() ? QStringLiteral("imported") : SourceFileInfo.completeBaseName();
    const QString Suffix = SourceFileInfo.suffix();

    QString Candidate = SourceFileInfo.fileName();
    int CandidateIndex = 1;
    while (QFileInfo(QDir(TargetDirectoryPath).filePath(Candidate)).exists())
    {
        const QString SuffixPart = Suffix.isEmpty() ? QString() : QStringLiteral(".%1").arg(Suffix);
        Candidate = QStringLiteral("%1_%2%3").arg(BaseName).arg(CandidateIndex).arg(SuffixPart);
        ++CandidateIndex;
    }

    return Candidate;
}
}
