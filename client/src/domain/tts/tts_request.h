#pragma once

#include "domain/reading/reading_session.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QString>

namespace MaidWhisper::Domain
{
struct TtsSynthesisOptions
{
    QString BackendApiUrl;
    QString CharacterId;
    QString CharacterDisplayName;
    QString LanguageCode = QStringLiteral("zh");
    QString ToneId;
    QString ToneDisplayName;
    QString PthModelPath;
    QString CkptModelPath;
    QString ReferenceAudioPath;
    QString ReferenceText;
    QString SplitMode = QStringLiteral("punctuation");
    double  PlaybackRate = 1.0;
    double  SynthesisRate = 1.0;
    double  VoiceRate     = 1.0;
    double  Temperature   = 1.0;
};

inline QString NormalizeTtsIdentityField(const QString& Value)
{
    QString NormalizedValue = Value.trimmed();
    NormalizedValue.replace(QLatin1Char('\\'), QLatin1Char('/'));
    return NormalizedValue;
}

inline QString BuildTtsSynthesisIdentity(const TtsSynthesisOptions& Options)
{
    QByteArray IdentityData;

    const auto AppendField = [&IdentityData](const QString& Field)
    {
        IdentityData.append(Field.toUtf8());
        IdentityData.append('\x1f');
    };

    AppendField(NormalizeTtsIdentityField(Options.BackendApiUrl));
    AppendField(NormalizeTtsIdentityField(Options.CharacterId));
    AppendField(NormalizeTtsIdentityField(Options.LanguageCode));
    AppendField(NormalizeTtsIdentityField(Options.ToneId));
    AppendField(NormalizeTtsIdentityField(Options.PthModelPath));
    AppendField(NormalizeTtsIdentityField(Options.CkptModelPath));
    AppendField(NormalizeTtsIdentityField(Options.ReferenceAudioPath));
    AppendField(NormalizeTtsIdentityField(Options.ReferenceText));
    AppendField(NormalizeTtsIdentityField(Options.SplitMode));
    AppendField(QString::number(Options.SynthesisRate, 'f', 2));
    AppendField(QString::number(Options.Temperature, 'f', 2));

    return QString::fromLatin1(QCryptographicHash::hash(IdentityData, QCryptographicHash::Sha256).toHex());
}

struct TtsSegmentRequest
{
    QString             RequestId;
    ReadingSegment      Segment;
    TtsSynthesisOptions Options;
    QString             SynthesisIdentity;
    QString             QueueToken;
};
}
