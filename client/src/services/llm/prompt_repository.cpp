#include "services/llm/prompt_repository.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <cstddef>

namespace MaidWhisper::Services
{
namespace
{
QString ReadString(const QJsonObject& Object, const QString& Key)
{
    const QJsonValue Value = Object.value(Key);
    return Value.isString() ? Value.toString() : QString();
}

QString DefaultManifestResourcePath()
{
    return QStringLiteral(":/prompts/prompt_manifest.json");
}
}

std::vector<PromptTemplate> PromptRepository::LoadPromptTemplates(const QString& ManifestResourcePath)
{
    std::vector<PromptTemplate> Templates;

    QFile ManifestFile(ManifestResourcePath.isEmpty() ? DefaultManifestResourcePath() : ManifestResourcePath);
    if (!ManifestFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return Templates;
    }

    const QJsonDocument Document = QJsonDocument::fromJson(ManifestFile.readAll());
    if (!Document.isObject())
    {
        return Templates;
    }

    const QJsonArray PromptArray = Document.object().value(QStringLiteral("prompts")).toArray();
    Templates.reserve(static_cast<std::size_t>(PromptArray.size()));
    for (const QJsonValue& PromptValue : PromptArray)
    {
        if (!PromptValue.isObject())
        {
            continue;
        }

        const QJsonObject Object = PromptValue.toObject();
        PromptTemplate Template;
        Template.Id                       = ReadString(Object, QStringLiteral("id"));
        Template.Title                    = ReadString(Object, QStringLiteral("title"));
        Template.Description              = ReadString(Object, QStringLiteral("description"));
        Template.Version                  = ReadString(Object, QStringLiteral("version"));
        Template.SystemPromptResourcePath = ReadString(Object, QStringLiteral("systemPrompt"));
        if (!Template.Id.isEmpty() && !Template.SystemPromptResourcePath.isEmpty())
        {
            Templates.push_back(Template);
        }
    }

    return Templates;
}

QString PromptRepository::LoadSystemPromptById(const QString& PromptId, const QString& ManifestResourcePath)
{
    for (const PromptTemplate& Template : LoadPromptTemplates(ManifestResourcePath))
    {
        if (Template.Id == PromptId)
        {
            return LoadSystemPrompt(Template);
        }
    }

    return QString();
}

QString PromptRepository::LoadSystemPrompt(const PromptTemplate& Template)
{
    QFile PromptFile(Template.SystemPromptResourcePath);
    if (!PromptFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return QString();
    }

    return QString::fromUtf8(PromptFile.readAll());
}
}
