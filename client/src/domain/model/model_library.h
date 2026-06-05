#pragma once

#include <QMap>
#include <QString>

#include <vector>

namespace MaidWhisper::Domain
{
struct ModelToneMetadata
{
    QString ToneId;
    QString DisplayName;
    QString AudioFile;
    QString SubtitleText;
};

struct LanguageModelMetadata
{
    QString                        PthModelFile;
    QString                        CkptModelFile;
    double                         SynthesisRate = 1.0;
    double                         VoiceRate     = 1.0;
    double                         Temperature   = 1.0;
    std::vector<ModelToneMetadata> Tones;
};

struct CharacterModelMetadata
{
    int                                  SchemaVersion = 1;
    QString                              CharacterId;
    QString                              DisplayName;
    QString                              Personality;
    QMap<QString, LanguageModelMetadata> Languages;
};

struct CharacterLibraryEntry
{
    QString                CharacterId;
    QString                DisplayName;
    QString                RootPath;
    CharacterModelMetadata Metadata;
};
}
