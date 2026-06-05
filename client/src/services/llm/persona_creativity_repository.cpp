#include "services/llm/persona_creativity_repository.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <algorithm>
#include <cstddef>

namespace MaidWhisper::Services
{
namespace
{
QString DefaultResourcePath()
{
    return QStringLiteral(":/llm/persona_creativity_levels.json");
}

QString ReadString(const QJsonObject& Object, const QString& Key)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isString() ? Value.toString() : QString();
}

PersonaCreativityLevel BuildFallbackLevel()
{
    PersonaCreativityLevel Level;
    Level.Value          = 1;
    Level.Id             = QStringLiteral("natural");
    Level.Label          = QStringLiteral("Natural");
    Level.Description    = QStringLiteral("Naturally adjusts wording, sentence endings, and rhythm while preserving the original meaning.");
    Level.SystemPromptId = QStringLiteral("reading_text_persona_creativity_natural");
    Level.Temperature    = 0.25;
    return Level;
}
}

std::vector<PersonaCreativityLevel> PersonaCreativityRepository::LoadLevels(const QString& ResourcePath)
{
    std::vector<PersonaCreativityLevel> Levels;

    QFile File(ResourcePath.isEmpty() ? DefaultResourcePath() : ResourcePath);
    if (!File.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return Levels;
    }

    const QJsonDocument Document = QJsonDocument::fromJson(File.readAll());
    if (!Document.isObject())
    {
        return Levels;
    }

    const QJsonArray LevelArray = Document.object().value(QStringLiteral("levels")).toArray();
    Levels.reserve(static_cast<std::size_t>(LevelArray.size()));
    for (const QJsonValue& LevelValue : LevelArray)
    {
        if (!LevelValue.isObject())
        {
            continue;
        }

        const QJsonObject Object = LevelValue.toObject();
        PersonaCreativityLevel Level;
        Level.Value          = Object.value(QStringLiteral("value")).toInt(-1);
        Level.Id             = ReadString(Object, QStringLiteral("id"));
        Level.Label          = ReadString(Object, QStringLiteral("label"));
        Level.Description    = ReadString(Object, QStringLiteral("description"));
        Level.SystemPromptId = ReadString(Object, QStringLiteral("systemPromptId"));
        Level.Temperature    = Object.value(QStringLiteral("temperature")).toDouble(0.2);
        if (Level.Value >= 0 && !Level.Id.isEmpty() && !Level.Label.isEmpty() && !Level.SystemPromptId.isEmpty())
        {
            Levels.push_back(Level);
        }
    }

    std::sort(Levels.begin(), Levels.end(), [](const PersonaCreativityLevel& Left, const PersonaCreativityLevel& Right)
    {
        return Left.Value < Right.Value;
    });
    return Levels;
}

PersonaCreativityLevel PersonaCreativityRepository::ResolveLevel(int Value, const QString& ResourcePath)
{
    const std::vector<PersonaCreativityLevel> Levels = LoadLevels(ResourcePath);
    const auto Match = std::find_if(Levels.begin(), Levels.end(), [Value](const PersonaCreativityLevel& Level)
    {
        return Level.Value == Value;
    });

    if (Match != Levels.end())
    {
        return *Match;
    }

    return BuildFallbackLevel();
}
}
